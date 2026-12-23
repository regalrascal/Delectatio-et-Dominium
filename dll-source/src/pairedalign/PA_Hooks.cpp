// Paired Align hooks - by Hedgeborn (Shin), merged into the Baka DLL in S507 (see PA_Solver.h and PairedAlign.h).
//
// His 0.3.1 design (shared per-pair solve + time-based easing of shift and joint corrections):
//  - NotifyAnimationGraph hook: learns which DeD/Baka clip each actor plays; DeD size fix (see Guard).
//  - Post-animation hook (Actor's IPostAnimationChannelUpdateFunctor, the callback OStim Anchor Align uses): each
//    actor in a known pair snapshots its animated pose, solves the pair with its partner's latest snapshot, and
//    poses its own skeleton: a shift on the "NPC" node, joint rotations (legs / spine / neck / arms). Only the
//    skeleton is touched, never the actor's position, so DeD's placement and pin are not fought.
// S507 changes: the SNBaka_Debug.ini switch and the CSPairedAlign.dll stand-down; a lock-free early out for actors
// outside a scene; the size fix applied on the main thread (it ran on the thread that sent the event); state cleared
// on game load; [PA] log prefix; the contact kind's per-hand state (target pick, smoothing, strike) and its targets.
#include "PairedAlign.h"
#include "AlignmentProbe.h"

#include "PA_Config.h"
#include "PA_Pairs.h"
#include "PA_Solver.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <format>
#include <fstream>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace logs = SKSE::log;

namespace PA::Hooks
{
    namespace
    {
        using clock = std::chrono::steady_clock;
        using namespace std::chrono_literals;

        struct ActorState
        {
            std::string       clip;
            RE::ActorHandle   handle;
            clock::time_point since;
        };

        struct Snapshot
        {
            S::Pose           pose;
            clock::time_point t;
        };

        struct Applied
        {
            RE::NiPoint3      npcBase{};
            bool              haveBase{};
            RE::NiAVObject*   npcNode{};    // the node npcBase belongs to (a reloaded 3D gets a new one)
            S::V3             shift{};      // smoothed, world
            float             weight{};     // 0..1 fade
            clock::time_point pairSince{};
            clock::time_point lastSolve{};
            clock::time_point lastApply{};
            clock::time_point lastGuard{};  // S524
            int               sizeFixes = 0;   // S534
            int               held = 0;        // S534
            std::vector<S::JointRot> rots;  // last applied (smoothed) solution, parent-first (also for the fade-out)
            std::map<int, S::M3>     rotS;  // smoothed joint corrections (0.3.1)
        };

        // 0.3.1: one solve per pair per frame, shared by both actors, so both apply the same answer.
        struct PairSolve
        {
            S::Result         res;
            clock::time_point t{};
            bool              valid{};
        };

        // S507: per contact pair, per contact (x2 sides): the hand pick and the smoothed correction.
        struct RunState
        {
            S::V3 corr{};
            S::V3 strike{};
            float best{ 1e9f };
            bool  init{};
        };
        struct ContactState
        {
            const PairDef*        pair{};
            std::vector<int>      pick;        // per contact: -1 undecided, 0 L, 1 R
            std::vector<float>    minL, minR;  // per contact: nearest approach while picking
            std::vector<RunState> rs;          // per contact x 2
        };

        std::unordered_map<std::uint64_t, PairSolve>    g_pairs;
        std::unordered_map<std::uint64_t, ContactState> g_contact;

        // Ease ap.rotS toward the targets (identity for joints the target no longer lists); returns parent-first.
        std::vector<S::JointRot> SmoothRots(Applied& ap, const std::vector<S::JointRot>* a_target, float a_k)
        {
            std::map<int, S::M3> tgt;
            if (a_target)
                for (const auto& r : *a_target) tgt[r.idx] = r.c;
            for (const auto& [j, c] : tgt)
                if (!ap.rotS.contains(j))
                    ap.rotS[j] = S::M3::I();
            std::vector<S::JointRot> out;
            for (auto it = ap.rotS.begin(); it != ap.rotS.end();) {
                const auto f = tgt.find(it->first);
                const S::M3 T = f != tgt.end() ? f->second : S::M3::I();
                const S::M3 delta = T * it->second.T();
                it->second = (a_k >= 0.999f ? delta : S::Scaled(delta, a_k)) * it->second;
                if (f == tgt.end() && S::Angle(it->second) < 0.001f) {
                    it = ap.rotS.erase(it);
                    continue;
                }
                out.push_back({ it->first, it->second });  // std::map: ascending joint index = parent-first
                ++it;
            }
            return out;
        }

        std::mutex                                           g_lock;
        std::unordered_map<RE::FormID, ActorState>           g_states;
        std::unordered_map<RE::FormID, Snapshot>             g_snaps;
        std::unordered_map<RE::FormID, Applied>              g_applied;
        std::unordered_set<RE::FormID>                       g_guard;
        std::unordered_map<std::uint64_t, clock::time_point> g_lastLog;
        std::atomic<int>                                     g_live{ 0 };  // S507: states + applied (lock-free early out)

        // S536 (the user: "NPC mesh juddering and flashing" in the first test): SetVehicle draws an actor at size 1.0 again. The
        // S534 correction acted only while a clip played, so the body was small from its placing until the clip began (0.5 -
        // 0.9 s in the log). Held from the moment DeD takes the pair (SetNoCollision) until 3 s after it lets go.
        struct Hold
        {
            clock::time_point until{};
            int               fixes = 0;
        };
        std::unordered_map<RE::FormID, Hold> g_hold;
        // S536: one scene graph update per frame with the final pose (weapons and armour hang on these nodes). Before, the
        // skeleton was updated with the unshifted pose, again with the shift and once more per joint, so everything that reads
        // the nodes saw two places per frame. Off = the old way (SNBaka_Debug.ini bOneMove=0, or the test kit).
        std::atomic<bool> g_oneMove{ true };
        std::atomic<bool> g_paLive{ true };   // S537: the kit can pause all of Paired Align's work for an A/B round
        // S537b: which of its per-frame writes run: 1 the size hold, 2 the body shift, 4 the joint turns (7 = all, as shipped)
        std::atomic<int>  g_paParts{ 7 };

        void Recount() { g_live.store(static_cast<int>(g_states.size() + g_applied.size() + g_hold.size()), std::memory_order_release); }

        RE::NiAVObject* Find(RE::NiAVObject* a_root, std::string_view a_name)
        {
            return a_root ? a_root->GetObjectByName(RE::BSFixedString(a_name)) : nullptr;
        }

        S::V3 V(const RE::NiPoint3& p) { return { p.x, p.y, p.z }; }
        RE::NiPoint3 N(const S::V3& v) { return { v.x, v.y, v.z }; }
        RE::NiMatrix3 N(const S::M3& m)
        {
            RE::NiMatrix3 r;
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j)
                    r.entry[i][j] = m.m[i][j];
            return r;
        }

        void UpdateNode(RE::NiAVObject* a_node)
        {
            RE::NiUpdateData ud{};
            a_node->Update(ud);
        }

        // S536: where a node is, worked out from the parents' locals down from the NPC node, without touching the scene graph.
        struct Worlds
        {
            bool           chain{ false };
            RE::NiAVObject* npc{};
            RE::NiTransform npcW{};

            RE::NiTransform Of(RE::NiAVObject* o) const
            {
                if (!chain)
                    return o->world;
                std::array<RE::NiAVObject*, 64> path;
                std::size_t n = 0;
                for (auto* p = o; p && p != npc; p = p->parent) {
                    if (n == path.size())
                        return o->world;
                    path[n++] = p;
                    if (!p->parent)
                        return o->world;  // not below the NPC node
                }
                RE::NiTransform w = npcW;
                while (n) w = w * path[--n]->local;
                return w;
            }
        };
        Worlds MakeWorlds(RE::NiAVObject* a_npc, const RE::NiPoint3& a_translate)
        {
            Worlds w;
            if (!a_npc->parent)
                return w;
            w.chain = true;
            w.npc = a_npc;
            RE::NiTransform l = a_npc->local;
            l.translate = a_translate;
            w.npcW = a_npc->parent->world * l;
            return w;
        }

        bool IsFemale(RE::Actor* a)
        {
            auto base = a->GetActorBase();
            return base && base->GetSex() == RE::SEX::kFemale;
        }

        // ---- DeD size fix (his 0.2.0): an actor in a DeD scene is drawn at its real height ----
        // Something in DeD's scene setup resets the 3D root's scale to 1.0 while GetScale() stays at the NPC's height
        // (NPC Height Variation; DeD's own alignment log saw it, S449). On every animation event of an actor that has
        // played a DeD clip, the root is put back to GetScale(). S507: queued to the main thread.
        void Guard(RE::Actor* a, const std::string& a_when)
        {
            auto root = a ? a->Get3D(false) : nullptr;
            if (!root)
                return;
            const float want = a->GetScale();
            if (want > 0.05f && std::fabs(root->local.scale - want) > 0.005f) {
                logs::info("[PA] SCALE FIX [{:08X}] {} ({}): root3D {:.4f} -> {:.4f}", a->GetFormID(), a->GetDisplayFullName(), a_when, root->local.scale, want);
                root->local.scale = want;
            }
        }

        void OnEvent(RE::Actor* a_actor, const RE::BSFixedString& a_event)
        {
            if (!a_actor || a_event.empty())
                return;
            const auto ev = Lower(a_event.c_str());
            const auto id = a_actor->GetFormID();
            bool guard = false;
            {
                std::lock_guard lk(g_lock);
                if (IsKnownClip(ev)) {
                    auto& st = g_states[id];
                    if (st.clip != ev)
                        logs::info("[PA] [{:08X}] {} plays {}", id, a_actor->GetDisplayFullName(), ev);
                    const bool fresh = st.clip.empty();
                    st.clip = ev;
                    st.handle = a_actor->GetHandle();
                    if (fresh)
                        st.since = clock::now();
                    g_guard.insert(id);
                } else if (g_states.contains(id) && ev.starts_with("idle")) {
                    logs::info("[PA] [{:08X}] {} ends {} ({})", id, a_actor->GetDisplayFullName(), g_states[id].clip, ev);
                    g_states.erase(id);
                }
                Recount();
                guard = g_guard.contains(id);
            }
            if (guard) {
                if (auto tasks = SKSE::GetTaskInterface()) {
                    tasks->AddTask([h = a_actor->GetHandle(), when = std::string("event '") + a_event.c_str() + "'"]() {
                        if (auto a = h.get())
                            Guard(a.get(), when);
                    });
                }
            }
        }

        // ---- alignment ----
        struct Nodes
        {
            RE::NiAVObject*                           root{};
            RE::NiAVObject*                           npc{};
            std::array<RE::NiAVObject*, S::kJoints>   j{};
        };

        bool GetNodes(RE::Actor* a, Nodes& n)
        {
            n.root = a->Get3D(false);
            if (!n.root)
                return false;
            n.npc = Find(n.root, "NPC");
            for (int i = 0; i < S::kJoints; ++i)
                n.j[i] = Find(n.root, S::kNodeNames[i]);
            return n.npc && n.j[S::Pelvis] && n.j[S::Spine2];
        }

        // S507: the contact targets from the real skeleton (XPMSSE / 3BA bones), else the body model.
        void ReadTargets(const Nodes& n, const Worlds& a_w, S::Pose& p, const S::Body& a_body)
        {
            static const char* const kBones[S::kTargets][2] = {
                { "NPC L Breast", nullptr }, { "NPC R Breast", nullptr }, { "Clitoral1", "VaginaB1" },
                { "NPC L Butt", nullptr }, { "NPC R Butt", nullptr }, { "NPC Belly", nullptr }
            };
            for (int t = 0; t < S::kTargets; ++t) {
                for (const char* name : kBones[t]) {
                    if (!name)
                        continue;
                    if (auto o = Find(n.root, name)) {
                        p.t[t] = V(a_w.Of(o).translate);
                        p.hasT[t] = true;
                        p.tBone[t] = true;
                        break;
                    }
                }
            }
            S::FallbackTargets(p, a_body);
        }

        S::Pose MakePose(RE::Actor* a, const Nodes& n, const Worlds& a_w, std::string_view a_clip, std::array<RE::NiMatrix3, S::kJoints>& a_r0, bool a_targets)
        {
            S::Pose p;
            for (int i = 0; i < S::kJoints; ++i) {
                if (auto o = n.j[i]) {
                    const auto w = a_w.Of(o);
                    p.p[i] = V(w.translate);
                    p.has[i] = true;
                    a_r0[i] = w.rotate;
                }
            }
            const auto& bodies = Config::Bodies();
            if (auto h = n.j[S::Head]) {
                const S::V3 mo = IsFemale(a) ? bodies.mouthFemale : bodies.mouthMale;
                const auto  w = a_w.Of(h);
                p.mouth = V(w.translate + w.rotate * (RE::NiPoint3{ mo.x, mo.y, mo.z } * w.scale));
                p.hasMouth = true;
            }
            p.root = V(n.root->world.translate);
            p.scale = n.root->world.scale;
            p.size = a_w.Of(n.npc).scale;  // S524: read only by kind shared
            p.lift = n.npc->local.translate.z * n.root->world.scale;
            const float az = a->GetAngleZ();
            p.fwd = { std::sin(az), std::cos(az), 0.0f };
            p.canMove = !a->IsPlayerRef() || Config::Get().movePlayer;
            if (auto c = Config::CalibFor(a_clip)) {
                p.calTorso = c->torso, p.hasCalTorso = c->hasTorso, p.calPalm = c->palm, p.hasCalPalm = c->hasPalm;
            }
            if (a_targets)
                ReadTargets(n, a_w, p, IsFemale(a) ? bodies.female : bodies.male);
            return p;
        }

        void Apply(const Nodes& n, Applied& ap, const std::array<RE::NiMatrix3, S::kJoints>& a_r0, const std::vector<S::JointRot>& a_rots, float a_w)
        {
            const int parts = g_paParts.load(std::memory_order_relaxed);   // S537b
            // NPC node: base + shift (in its parent's space)
            if (!(parts & 2)) {
                n.npc->local.translate = ap.npcBase;
            } else if (auto par = n.npc->parent) {
                const RE::NiPoint3 sh = N(ap.shift * a_w);
                n.npc->local.translate = ap.npcBase + par->world.rotate.Transpose() * (sh / (std::max)(0.01f, par->world.scale));
            }
            const bool   one = g_oneMove.load(std::memory_order_relaxed) && n.npc->parent;
            const Worlds w = one ? MakeWorlds(n.npc, n.npc->local.translate) : Worlds{};
            if (!one)
                UpdateNode(n.npc);
            for (const auto& r : a_rots) {
                if (!(parts & 4))
                    break;
                auto o = n.j[r.idx];
                if (!o || !o->parent)
                    continue;
                const RE::NiMatrix3 c = N(a_w >= 0.999f ? r.c : S::Scaled(r.c, a_w));
                const RE::NiMatrix3 world = c * a_r0[r.idx];
                o->local.rotate = w.Of(o->parent).rotate.Transpose() * world;
                if (!one)
                    UpdateNode(o);
            }
            if (one)
                UpdateNode(n.npc);
        }

        void Restore(const Nodes& n, Applied& ap)
        {
            if (ap.haveBase && n.npc) {
                n.npc->local.translate = ap.npcBase;
                UpdateNode(n.npc);
            }
        }

        // S507: build this frame's contact runs (once per pair solve). a_A / a_B = the animated poses of the "a" and
        // "b" clip actors; a_elapsed = seconds since the pair started; a_dt = seconds since the last solve.
        std::vector<S::ContactRun> ContactRuns(std::uint64_t a_key, const PairDef& a_pair, const S::Pose& a_A, const S::Pose& a_B,
            float a_elapsed, float a_dt)
        {
            auto& cs = g_contact[a_key];
            const std::size_t nc = a_pair.contacts.size();
            if (cs.pair != &a_pair || cs.pick.size() != nc) {
                cs = {};
                cs.pair = &a_pair;
                cs.pick.assign(nc, -1);
                cs.minL.assign(nc, 1e9f);
                cs.minR.assign(nc, 1e9f);
                cs.rs.assign(nc * 2, {});
            }
            std::vector<S::ContactRun> runs;
            for (std::size_t i = 0; i < nc; ++i) {
                const auto& d = a_pair.contacts[i];
                const S::Pose& X = d.who == 0 ? a_A : a_B;
                const S::Pose& Y = d.who == 0 ? a_B : a_A;
                const bool active = a_elapsed >= d.from && (d.to <= 0.0f || a_elapsed <= d.to);
                int sides[2] = { -1, -1 };
                if (d.hand == 0 || d.hand == 1)
                    sides[0] = d.hand;
                else if (d.hand == 2)
                    sides[0] = 0, sides[1] = 1;
                else {  // auto: watch both hands for half a second, then keep the one that came nearer
                    if (cs.pick[i] < 0) {
                        S::V3 m;
                        int   rt;
                        if (S::ContactMiss(X, 0, Y, d.target, d.group, d.offset, m, rt))
                            cs.minL[i] = (std::min)(cs.minL[i], m.Len());
                        if (S::ContactMiss(X, 1, Y, d.target, d.group, d.offset, m, rt))
                            cs.minR[i] = (std::min)(cs.minR[i], m.Len());
                        if (a_elapsed >= d.from + 0.5f && (cs.minL[i] < 1e8f || cs.minR[i] < 1e8f)) {
                            cs.pick[i] = cs.minR[i] <= cs.minL[i] ? 1 : 0;
                            logs::info("[PA] S507 contact '{}' ({} / {}): auto hand = {} (nearest L {:.1f}, R {:.1f})", d.label, a_pair.a, a_pair.b,
                                cs.pick[i] ? "R" : "L", cs.minL[i], cs.minR[i]);
                        }
                    }
                    sides[0] = cs.pick[i];
                }
                for (int side : sides) {
                    if (side < 0)
                        continue;
                    S::V3 miss;
                    int   resolved = d.target;
                    if (!S::ContactMiss(X, side, Y, d.target, d.group, d.offset, miss, resolved))
                        continue;
                    auto& s = cs.rs[i * 2 + side];
                    S::V3 want{};
                    if (active) {
                        if (d.mode == 1) {  // strike: the closest approach (the remembered best fades so it can update)
                            s.best += 30.0f * a_dt;
                            if (miss.Len() <= s.best) {
                                s.best = miss.Len();
                                s.strike = miss;
                            }
                            want = s.strike;
                        } else {
                            want = miss;  // hold: the low pass below turns the stroke into its centre
                        }
                    }
                    const float tau = d.mode == 1 ? 0.3f : 0.6f;
                    if (!s.init && active) {
                        s.corr = want;
                        s.init = true;
                    } else {
                        const float k = 1.0f - std::exp(-a_dt / tau);
                        s.corr = s.corr + (want - s.corr) * k;
                    }
                    S::ContactRun r;
                    r.who = d.who;
                    r.side = side;
                    r.target = resolved;
                    r.corr = s.corr;
                    r.maxMove = d.maxMove;
                    r.on = active || s.corr.Len() > 0.5f;
                    runs.push_back(r);
                }
            }
            return runs;
        }

        void HoldSizeNow(RE::Actor* a_actor)
        {
            const auto id = a_actor->GetFormID();
            std::lock_guard lk(g_lock);
            const auto it = g_hold.find(id);
            if (it == g_hold.end())
                return;
            if (clock::now() > it->second.until) {
                logs::info("[PA] SIZE HOLD ends [{:08X}] {}: put right {} time(s) -- S536", id, a_actor->GetDisplayFullName(), it->second.fixes);
                g_hold.erase(it);
                Recount();
                return;
            }
            if (!(g_paParts.load(std::memory_order_relaxed) & 1))   // S537b
                return;
            auto*       root = a_actor->Get3D(false);
            const float want = a_actor->GetScale();
            if (!root || want <= 0.05f || std::fabs(root->local.scale - want) <= 0.005f)
                return;
            if (++it->second.fixes <= 3)
                logs::info("[PA] SIZE HOLD [{:08X}] {}: drawn {:.3f} -> {:.3f} in the same frame -- S536", id, a_actor->GetDisplayFullName(), root->local.scale, want);
            root->local.scale = want;
            UpdateNode(root);
        }

        void OnPostAnim(RE::Actor* a_actor)
        {
            if (g_live.load(std::memory_order_acquire) == 0)
                return;  // S507: nobody is in a known scene - no lock for the common case
            HoldSizeNow(a_actor);   // S536
            if (!a_actor || !a_actor->Is3DLoaded())
                return;
            const auto id = a_actor->GetFormID();
            std::string myClip;
            RE::ActorHandle partnerH;
            std::string partnerClip;
            const PairDef* pair = nullptr;
            bool meIsA = false;
            clock::time_point since{};
            bool hadApplied = false;
            {
                std::lock_guard lk(g_lock);
                hadApplied = g_applied.contains(id);
                auto it = g_states.find(id);
                if (it != g_states.end()) {
                    if (clock::now() - it->second.since > 180s) {
                        g_states.erase(it);
                        Recount();
                    } else {
                        myClip = it->second.clip;
                        since = it->second.since;
                        for (auto& [oid, st] : g_states) {
                            if (oid == id)
                                continue;
                            bool firstIsA = false;
                            if (auto p = PA::Find(myClip, st.clip, firstIsA)) {
                                auto other = st.handle.get();
                                if (other && other->Is3DLoaded() && other->GetPosition().GetDistance(a_actor->GetPosition()) < 300.0f) {
                                    pair = p, meIsA = firstIsA, partnerH = st.handle, partnerClip = st.clip;
                                    since = (std::max)(since, st.since);
                                    break;
                                }
                            }
                        }
                    }
                }
            }
            if (myClip.empty() && !hadApplied)
                return;  // not in a DeD scene

            Nodes n;
            if (!GetNodes(a_actor, n))
                return;
            const auto& cfg = Config::Get();
            const bool firstPerson = a_actor->IsPlayerRef() && RE::PlayerCamera::GetSingleton() && RE::PlayerCamera::GetSingleton()->IsInFirstPerson();
            const S::Kind kind = pair ? S::KindFromString(pair->kind) : S::Kind::None;
            const bool active = cfg.enabled && pair && kind != S::Kind::None && !firstPerson;

            std::lock_guard lk(g_lock);
            auto& ap = g_applied[id];
            Recount();
            if (!ap.haveBase || ap.npcNode != n.npc) {
                ap.npcBase = n.npc->local.translate;
                ap.npcNode = n.npc;
                ap.haveBase = true;
            }
            // S534 ("the actors forms flashed slightly while held in the animations"): the game draws the body at size 1.0
            // again and again; the correction was a queued task at most every 250 ms, so the body was drawn small for a few
            // frames and then full size. It is put right here, in the same frame, before anything is measured.
            const float setSize = a_actor->GetScale();
            if (active && (g_paParts.load(std::memory_order_relaxed) & 1) && setSize > 0.05f && std::fabs(n.root->local.scale - setSize) > 0.005f) {
                const float was = n.root->local.scale;
                n.root->local.scale = setSize;
                UpdateNode(n.root);
                ++ap.sizeFixes;
                if (clock::now() - ap.lastGuard >= 5s) {
                    ap.lastGuard = clock::now();
                    logs::info("[PA] SCALE HELD [{:08X}] {}: drawn {:.3f} -> {:.3f} in the same frame ({} time(s) so far) -- S534", id,
                        a_actor->GetDisplayFullName(), was, setSize, ap.sizeFixes);
                }
            }
            // measure the animated pose without last frame's shift (the NPC node is not animated, it keeps it)
            const bool   one = g_oneMove.load(std::memory_order_relaxed) && n.npc->parent;
            const Worlds where = one ? MakeWorlds(n.npc, ap.npcBase) : Worlds{};
            if (!one) {
                n.npc->local.translate = ap.npcBase;
                UpdateNode(n.npc);
            }
            std::array<RE::NiMatrix3, S::kJoints> r0{};
            S::Pose me = MakePose(a_actor, n, where, myClip, r0, kind == S::Kind::Contact);
            const auto now = clock::now();
            // frame-rate independent easing (0.3.1): k = share of the remaining gap closed this frame
            const float dt = ap.lastApply == clock::time_point{} ? (1.0f / 60.0f)
                                                                 : std::clamp(std::chrono::duration<float>(now - ap.lastApply).count(), 0.001f, 0.1f);
            ap.lastApply = now;
            const float k = cfg.smoothTime <= 0.0f ? 1.0f : 1.0f - std::exp(-dt / cfg.smoothTime);

            if (!active) {  // fade out, then let go
                ap.weight = (std::max)(0.0f, ap.weight - dt / (std::max)(0.05f, cfg.fadeOut));
                if (ap.weight <= 0.0f) {
                    Restore(n, ap);
                    g_applied.erase(id);
                    g_snaps.erase(id);
                    Recount();
                    return;
                }
                Apply(n, ap, r0, ap.rots, ap.weight);
                return;
            }
            g_snaps[id] = { me, now };
            auto partner = partnerH.get();
            auto ps = partner ? g_snaps.find(partner->GetFormID()) : g_snaps.end();
            if (ps == g_snaps.end() || now - ps->second.t > 250ms) {
                // the partner's pose comes next frame. S534: keep what was applied - dropping it for one frame showed as a jump
                if (ap.weight > 0.0f) {
                    if (++ap.held == 1 || ap.held % 60 == 0)
                        logs::info("[PA] SHIFT HELD [{:08X}] {}: the partner's pose is late, {} frame(s) so far -- S534", id, a_actor->GetDisplayFullName(), ap.held);
                    Apply(n, ap, r0, ap.rots, ap.weight);
                }
                return;
            }

            // one solve per pair per frame: the second actor of the frame reuses the first one's answer
            const RE::FormID pid = partner->GetFormID();
            const std::uint64_t pkey = id < pid ? ((static_cast<std::uint64_t>(id) << 32) | pid) : ((static_cast<std::uint64_t>(pid) << 32) | id);
            auto& pc = g_pairs[pkey];
            if (!pc.valid || now - pc.t > 6ms) {
                const auto& bodies = Config::Bodies();
                const S::Body& myBody = IsFemale(a_actor) ? bodies.female : bodies.male;
                const S::Body& paBody = IsFemale(partner.get()) ? bodies.female : bodies.male;
                const S::Pose& A = meIsA ? me : ps->second.pose;
                const S::Pose& B = meIsA ? ps->second.pose : me;
                const S::Body& bodyA = meIsA ? myBody : paBody;
                const S::Body& bodyB = meIsA ? paBody : myBody;
                if (kind == S::Kind::Contact) {
                    const float dts = pc.valid ? std::clamp(std::chrono::duration<float>(now - pc.t).count(), 0.001f, 0.1f) : (1.0f / 60.0f);
                    const float elapsed = std::chrono::duration<float>(now - since).count();
                    const auto  runs = ContactRuns(pkey, *pair, A, B, elapsed, dts);
                    pc.res = S::Solve(A, B, bodyA, bodyB, kind, Config::Solver(), &pair->gate, &runs);
                } else if (kind == S::Kind::Shared) {  // S524
                    pc.res = S::Solve(A, B, bodyA, bodyB, kind, Config::Solver(), &pair->gate);
                } else {
                    pc.res = S::Solve(A, B, bodyA, bodyB, kind, Config::Solver());
                }
                pc.t = now;
                pc.valid = true;
            }
            const S::Result&   res = pc.res;
            const S::ActorOut& out = meIsA ? res.a : res.b;

            // blend in and out every frame (also when the sanity gate switches the scene on or off mid-clip)
            const bool gated = res.summary.rfind("not aligned", 0) == 0;
            ap.lastSolve = now;
            if (gated) {
                ap.weight = (std::max)(0.0f, ap.weight - dt / (std::max)(0.05f, cfg.fadeOut));
                ap.shift = ap.shift * (1.0f - k);
                ap.rots = SmoothRots(ap, nullptr, k);
            } else {
                ap.weight = (std::min)(1.0f, ap.weight + dt / (std::max)(0.05f, cfg.fadeIn));
                ap.shift = ap.shift + (out.shift - ap.shift) * k;
                ap.rots = SmoothRots(ap, &out.rots, k);
            }
            Apply(n, ap, r0, ap.rots, ap.weight);

            // once a second per actor: what was done
            const std::uint64_t key = (static_cast<std::uint64_t>(id) << 32) | partner->GetFormID();
            auto& last = g_lastLog[key];
            if (now - last >= 1s) {
                last = now;
                std::string notes;
                for (auto& s : out.notes) notes += "\n      " + s;
                if (kind == S::Kind::Contact) {  // S507: where the targets came from (bone or body model)
                    const S::Pose& tp = meIsA ? ps->second.pose : me;
                    std::string src;
                    for (int t = 0; t < S::kTargets; ++t)
                        src += std::format(" {}={}", S::kTargetNames[t], tp.hasT[t] ? (tp.tBone[t] ? "bone" : "model") : "-");
                    notes += "\n      S507 partner targets:" + src;
                }
                if (kind == S::Kind::Shared)
                    notes += std::format("\n      S524 size: drawn {:.3f}, set {:.3f}, height slider {:.3f} (the solver changes none of them)", n.root->local.scale, setSize, n.npc->local.scale);
                logs::info("[PA] ALIGN {} [{:08X}] {} ({}, {}) w {:.2f} | {} | shift ({:.1f},{:.1f},{:.1f}) | {} joints{}", a_actor->GetDisplayFullName(), id,
                    myClip, pair->kind, meIsA ? "A" : "B", ap.weight, res.summary, ap.shift.x, ap.shift.y, ap.shift.z, out.rots.size(), notes);
            }
        }

        // IAnimationGraphManagerHolder::NotifyAnimationGraph (vfunc 0x01): what Debug.SendAnimationEvent reaches.
        template <std::size_t VTBL>
        struct NotifyHook
        {
            static bool thunk(RE::IAnimationGraphManagerHolder* a_this, const RE::BSFixedString& a_event)
            {
                const bool result = func(a_this, a_event);
                auto ref = static_cast<RE::TESObjectREFR*>(a_this);
                if (auto actor = ref ? ref->As<RE::Actor>() : nullptr) {
                    AlignmentProbe::OnAnimEvent(actor, a_event.c_str(), result);   // S512 DEFEAT-ALIGN-1 (DeD, log only)
                    if (g_paLive.load(std::memory_order_relaxed)) OnEvent(actor, a_event);   // S537
                }
                return result;
            }
            static inline REL::Relocation<decltype(thunk)> func;
        };
        struct CharNotify : NotifyHook<0>
        {};
        struct PlayerNotify : NotifyHook<1>
        {};

        // IPostAnimationChannelUpdateFunctor::Unk_01 on Actor: runs after the actor's animation pose is built.
        std::ptrdiff_t g_functorOffset = 0;
        template <std::size_t VTBL>
        struct PostAnimHook
        {
            static void thunk(RE::IPostAnimationChannelUpdateFunctor* a_this)
            {
                func(a_this);
                auto actor = reinterpret_cast<RE::Actor*>(reinterpret_cast<std::uintptr_t>(a_this) - g_functorOffset);
                if (actor->AsIPostAnimationChannelUpdateFunctor() != a_this)
                    return;  // not an actor laid out the way we expect: leave it alone
                static std::once_flag once[2];
                std::call_once(once[actor->IsPlayerRef() ? 1 : 0], [&] {
                    logs::info("[PA] post-animation hook live ({}: {})", actor->IsPlayerRef() ? "player" : "NPC", actor->GetDisplayFullName());
                });
                if (g_paLive.load(std::memory_order_relaxed)) OnPostAnim(actor);   // S537
            }
            static inline REL::Relocation<decltype(thunk)> func;
        };
        struct CharPost : PostAnimHook<0>
        {};
        struct PlayerPost : PostAnimHook<1>
        {};
    }

    void Install()
    {
        REL::Relocation<std::uintptr_t> charHolder{ RE::VTABLE_Character[3] };
        CharNotify::func = charHolder.write_vfunc(0x01, CharNotify::thunk);
        REL::Relocation<std::uintptr_t> playerHolder{ RE::VTABLE_PlayerCharacter[3] };
        PlayerNotify::func = playerHolder.write_vfunc(0x01, PlayerNotify::thunk);

        // Actor's IPostAnimationChannelUpdateFunctor sub-object: 0xD8 before 1.6.629, 0xE0 after (CommonLib's cast).
        g_functorOffset = REL::Module::get().version() >= SKSE::RUNTIME_SSE_1_6_629 ? 0xE0 : 0xD8;
        REL::Relocation<std::uintptr_t> charPost{ RE::VTABLE_Character[9] };
        REL::Relocation<std::uintptr_t> playerPost{ RE::VTABLE_PlayerCharacter[9] };
        const auto cSlot = *reinterpret_cast<std::uintptr_t*>(charPost.address() + 8);
        const auto pSlot = *reinterpret_cast<std::uintptr_t*>(playerPost.address() + 8);
        const auto base = REL::Module::get().base();
        CharPost::func = charPost.write_vfunc(0x01, CharPost::thunk);
        if (pSlot == cSlot) {  // same Actor override in both: [9] is the same interface on the player
            PlayerPost::func = playerPost.write_vfunc(0x01, PlayerPost::thunk);
            logs::info("[PA] hooks installed: NotifyAnimationGraph x2, post-animation x2 (Actor::PostAnimationChannelUpdate +0x{:X}, functor at +0x{:X})",
                cSlot - base, g_functorOffset);
        } else {
            logs::warn("[PA] player vtable [9] slot 1 differs (+0x{:X} vs +0x{:X}): player not hooked, NPCs only", pSlot - base, cSlot - base);
        }
    }

    void SetLive(bool a_on)
    {
        g_paLive = a_on;
        if (!a_on) {   // nothing held or half-done is left behind for the next scene
            std::lock_guard lk(g_lock);
            g_hold.clear();
            g_states.clear();
            g_applied.clear();
            g_pairs.clear();
            g_contact.clear();
            Recount();
        }
        logs::info("[PA] Paired Align work: {} -- S537 PA-LIVE", a_on ? "ON" : "paused (the kit's A/B round)");
    }

    void SetParts(int a_mask)   // S537b
    {
        g_paParts = a_mask & 7;
        logs::info("[PA] Paired Align parts: size hold {}, body shift {}, joint turns {} -- S537b PA-PARTS", (a_mask & 1) ? "on" : "off",
            (a_mask & 2) ? "on" : "off", (a_mask & 4) ? "on" : "off");
    }

    void SetOneMove(bool a_on)
    {
        g_oneMove = a_on;
        logs::info("[PA] one move per frame: {} -- S536 ONE-MOVE", a_on ? "ON" : "off (the old way)");
    }

    void HoldSize(RE::Actor* a_actor, bool a_on)
    {
        if (!a_actor)
            return;
        std::lock_guard lk(g_lock);
        const auto id = a_actor->GetFormID();
        if (!a_on) {
            if (const auto it = g_hold.find(id); it != g_hold.end())
                it->second.until = clock::now() + 3s;
            return;
        }
        // only an actor drawn at its own size now: then any other size later is the reset, not somebody's wish
        auto* root = a_actor->Get3D(false);
        if (!root || (!g_hold.contains(id) && std::fabs(root->local.scale - a_actor->GetScale()) > 0.005f)) {
            logs::info("[PA] SIZE HOLD not taken [{:08X}] {}: drawn {:.3f}, own {:.3f} -- S536", id, a_actor->GetDisplayFullName(), root ? root->local.scale : 0.0f, a_actor->GetScale());
            return;
        }
        g_hold[id].until = clock::now() + 600s;
        Recount();
    }

    void Clear()
    {
        std::lock_guard lk(g_lock);
        g_hold.clear();
        g_states.clear();
        g_snaps.clear();
        g_applied.clear();
        g_pairs.clear();
        g_contact.clear();
        g_lastLog.clear();
        Recount();
        Config::LoadSettings();  // S524: nobody is in a scene here, so the switches can change
    }
}

namespace PairedAlign {
    namespace {
        bool g_installed = false;

        bool ReadSwitch(std::string_view key, bool a_default) {
            bool v = a_default;
            try {
                std::ifstream f("Data/SKSE/Plugins/SNBaka_Debug.ini");
                std::string   line;
                while (f && std::getline(f, line)) {
                    std::string t;
                    for (const char c : line) {
                        if (c != ' ' && c != '\t' && c != '\r') t += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                    }
                    if (t.rfind(key, 0) == 0) v = t.size() > key.size() && t[key.size()] == '1';
                }
            } catch (...) {
                v = false;
            }
            return v;
        }
    }

    void Install() noexcept {
        try {
            const bool on = ReadSwitch("bpairedalign=", false);
            logs::info("[PA] S507 Paired Align (by Hedgeborn, merged into the Baka DLL) switch: {}", on ? "ON" : "off");
            if (!on || g_installed) return;
            if (REX::W32::GetModuleHandleW(L"CSPairedAlign.dll")) {
                logs::warn("[PA] S507 CSPairedAlign.dll is loaded: the merged copy stays off (one owner per clip)");
                return;
            }
            PA::Config::Load();
            if (!PA::Load()) {
                logs::warn("[PA] S507 pairs.json missing or unreadable: Paired Align stays off");
                return;
            }
            PA::Hooks::Install();
            PA::Hooks::SetOneMove(ReadSwitch("bonemove=", true));
            g_installed = true;
            logs::info("[PA] S507 Paired Align installed");
        } catch (const std::exception& e) {
            logs::error("[PA] S507 install failed: {}", e.what());
        }
    }

    void HoldSize(RE::Actor* a_actor, bool a_on) noexcept {
        if (!g_installed) return;
        try {
            PA::Hooks::HoldSize(a_actor, a_on);
        } catch (...) {
        }
    }

    void SetOneMove(bool a_on) noexcept {
        if (g_installed) PA::Hooks::SetOneMove(a_on);
    }

    void SetParts(int a_mask) noexcept {   // S537b
        if (g_installed) PA::Hooks::SetParts(a_mask);
        else logs::info("[PA] Paired Align parts {} asked, but it is not installed -- S537b PA-PARTS", a_mask);
    }

    void SetLive(bool a_on) noexcept {   // S537
        if (g_installed) PA::Hooks::SetLive(a_on);
        else logs::info("[PA] Paired Align work: {} asked, but it is not installed -- S537 PA-LIVE", a_on ? "ON" : "paused");
    }

    void Clear() noexcept {
        if (!g_installed) return;
        try {
            PA::Hooks::Clear();
            logs::info("[PA] S507 state cleared (game load)");
        } catch (...) {
        }
    }
}

// S536: the test kit compares the new way with the old one in one session
extern "C" __declspec(dllexport) void SNBaka_SetOneMove(bool a_on) { PairedAlign::SetOneMove(a_on); }
// S537: the kit pauses Paired Align, or the pair collision filter, for one kiss each
extern "C" __declspec(dllexport) void SNBaka_SetPairedAlign(bool a_on) { PairedAlign::SetLive(a_on); }
// S537b: the kit switches Paired Align's three parts one at a time (1 size hold, 2 body shift, 4 joint turns)
extern "C" __declspec(dllexport) void SNBaka_SetPairedAlignParts(int a_mask) { PairedAlign::SetParts(a_mask); }
