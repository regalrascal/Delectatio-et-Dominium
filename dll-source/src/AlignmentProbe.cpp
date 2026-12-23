#include "AlignmentProbe.h"

#include <cctype>
#include <chrono>
#include <fstream>
#include <initializer_list>
#include <memory>
#include <unordered_map>
#include <string>
#include <cmath>
#include <mutex>
#include <thread>
#include <vector>
#include <xmmintrin.h>

// S449 Pair alignment Phase 0 - read-only. See AlignmentProbe.h.
//
// Per scene it writes:
//   [Align] pair <id>: A=... B=... (once, when the second actor's collision goes off)
//   [Align] snap <id> t=<label> actor ...   (one line per actor: position, heading, scale chain,
//                                          the "NPC" node offset where RaceMenu heels live, bones)
//   [Align] snap <id> t=<label> pair ...    (distance, Z gap, foot-to-foot and pelvis gaps, headings)
//   [Align] ctrl <id> ...                   (controller layer / shapes, once per actor at t=setup)
// Snapshots: setup (immediately), 0.5 s, 2 s, 6 s, 12 s after the pair forms, and end (when the first of the
// two restores collision). Every read runs on the game thread through the SKSE task queue.

namespace {
    using Clock = std::chrono::steady_clock;

    struct Active {
        std::uint32_t id;
        RE::FormID    a;
        RE::FormID    b;
        bool          ended;
    };

    std::mutex          g_lock;
    RE::FormID          g_pendingActor = 0;
    Clock::time_point   g_pendingAt{};
    std::vector<RE::FormID> g_inScene;     // actors whose collision is currently off (dedupe repeat calls)
    std::vector<Active> g_active;
    std::uint32_t       g_nextId = 1;
    bool                g_filterLogged = false;

    constexpr auto kPairWindow = std::chrono::milliseconds(3000);

    const char* const kBones[] = {
        "NPC Pelvis [Pelv]", "NPC Spine2 [Spn2]", "NPC Head [Head]",
        "NPC L Foot [Lft ]", "NPC R Foot [Rft ]", "NPC L Hand [LHnd]", "NPC R Hand [RHnd]",
        // S512 DEFEAT-ALIGN-1: the struggle / chokedown contact bones (appended: indices 0-6 keep their meaning)
        "NPC Neck [Neck]", "NPC L Forearm [LLar]", "NPC R Forearm [RLar]", "NPC L UpperArm [LUar]", "NPC R UpperArm [RUar]",
        // S524: the legs (knee bend, tiptoe)
        "NPC L Thigh [LThg]", "NPC R Thigh [RThg]", "NPC L Calf [LClf]", "NPC R Calf [RClf]", "NPC L Toe0 [LToe]", "NPC R Toe0 [RToe]",
    };
    const char* const kBoneTags[] = { "pelv", "spn2", "head", "lfoot", "rfoot", "lhand", "rhand",
                                      "neck", "lfarm", "rfarm", "luarm", "ruarm",
                                      "lthigh", "rthigh", "lcalf", "rcalf", "ltoe", "rtoe" };
    enum BoneIdx : std::size_t { kPelv = 0, kSpn2 = 1, kLHand = 5, kRHand = 6, kNeck = 7, kLFarm = 8, kRFarm = 9, kLUarm = 10, kRUarm = 11 };
    constexpr std::size_t kBoneCount = sizeof(kBones) / sizeof(kBones[0]);

    struct Snap {
        bool         ok = false;
        std::string  name;
        RE::NiPoint3 pos{};
        float        angZ = 0.f;
        float        refScale = 1.f;      // GetScale (what Papyrus sees)
        float        raceHeight = 1.f;
        float        rootWorldScale = 1.f;
        bool         hasNpc = false;
        RE::NiPoint3 npcLocal{};          // RaceMenu heels: NiOverride position on the "NPC" node
        float        npcLocalScale = 1.f; // RaceMenu height slider: scale on the "NPC" node
        float        npcWorldScale = 1.f;
        bool         hasBone[kBoneCount]{};
        RE::NiPoint3 bone[kBoneCount]{};
    };

    float Deg(float rad) { return rad * 57.2957795f; }

    RE::Actor* Lookup(RE::FormID id) {
        auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
        return (a && a->Is3DLoaded() && !a->IsDisabled() && !a->IsDeleted()) ? a : nullptr;
    }

    Snap Take(RE::Actor* a) {
        Snap s;
        if (!a) return s;
        s.name = a->GetDisplayFullName() ? a->GetDisplayFullName() : "?";
        s.pos = a->GetPosition();
        s.angZ = a->GetAngleZ();
        s.refScale = a->GetScale();
        if (auto* race = a->GetRace(); race) {
            auto* base = a->GetActorBase();
            const auto sex = base ? base->GetSex() : RE::SEX::kMale;
            const auto idx = (sex == RE::SEX::kFemale) ? 1 : 0;
            s.raceHeight = race->data.height[idx];
        }
        auto* root = a->Get3D(false);
        if (!root) return s;
        s.rootWorldScale = root->world.scale;
        if (auto* npc = root->GetObjectByName("NPC"sv)) {
            s.hasNpc = true;
            s.npcLocal = npc->local.translate;
            s.npcLocalScale = npc->local.scale;
            s.npcWorldScale = npc->world.scale;
        }
        for (std::size_t i = 0; i < kBoneCount; ++i) {
            if (auto* b = root->GetObjectByName(RE::BSFixedString(kBones[i]))) {
                s.hasBone[i] = true;
                s.bone[i] = b->world.translate;
            }
        }
        s.ok = true;
        return s;
    }

    std::string P(const RE::NiPoint3& p) { return std::format("({:.1f},{:.1f},{:.1f})", p.x, p.y, p.z); }

    void LogActor(std::uint32_t id, const char* label, const char* role, const Snap& s) {
        if (!s.ok) {
            SKSE::log::info("[Align] snap {} t={} {} unavailable (unloaded or no 3D)", id, label, role);
            return;
        }
        std::string bones;
        for (std::size_t i = 0; i < kBoneCount; ++i) {
            if (s.hasBone[i]) bones += std::format(" {}={}", kBoneTags[i], P(s.bone[i]));
        }
        float footMin = 0.f; bool haveFoot = false;
        for (std::size_t i : { std::size_t{3}, std::size_t{4} }) {
            if (s.hasBone[i]) { footMin = haveFoot ? (std::min)(footMin, s.bone[i].z) : s.bone[i].z; haveFoot = true; }
        }
        SKSE::log::info("[Align] snap {} t={} {} '{}' pos={} rot={:.1f} scale={:.3f} race={:.3f} root3d={:.3f} "
                        "npcNode={} npcPos={} npcScale={:.3f} npcWorld={:.3f} footLift={} headAboveFeet={}{}",
            id, label, role, s.name, P(s.pos), Deg(s.angZ), s.refScale, s.raceHeight, s.rootWorldScale,
            s.hasNpc ? "yes" : "NO", P(s.npcLocal), s.npcLocalScale, s.npcWorldScale,
            haveFoot ? std::format("{:.1f}", footMin - s.pos.z) : "?",
            (haveFoot && s.hasBone[2]) ? std::format("{:.1f}", s.bone[2].z - footMin) : "?",
            bones);
    }

    void LogPair(std::uint32_t id, const char* label, const Snap& a, const Snap& b) {
        if (!a.ok || !b.ok) return;
        const float dx = b.pos.x - a.pos.x, dy = b.pos.y - a.pos.y;
        const float flat = std::sqrt(dx * dx + dy * dy);
        // Heading difference, wrapped to [-180, 180]; 180 = facing each other's way exactly opposite.
        float dh = Deg(b.angZ - a.angZ);
        while (dh > 180.f) dh -= 360.f;
        while (dh < -180.f) dh += 360.f;
        // B's position in A's frame: +y = in front of A, +x = to A's right (Skyrim angle 0 = +Y, clockwise).
        const float sn = std::sin(a.angZ), cs = std::cos(a.angZ);
        const float fwd = dx * sn + dy * cs;
        const float right = dx * cs - dy * sn;
        std::string pelv = "?";
        if (a.hasBone[0] && b.hasBone[0]) {
            const auto d = b.bone[0] - a.bone[0];
            pelv = std::format("{:.1f} (dz {:.1f})", std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z), d.z);
        }
        auto feetZ = [](const Snap& s) -> std::optional<float> {
            if (s.hasBone[3] && s.hasBone[4]) return (std::min)(s.bone[3].z, s.bone[4].z);
            if (s.hasBone[3]) return s.bone[3].z;
            if (s.hasBone[4]) return s.bone[4].z;
            return std::nullopt;
        };
        const auto fa = feetZ(a), fb = feetZ(b);
        SKSE::log::info("[Align] snap {} t={} pair flat={:.1f} B_in_A_frame fwd={:.1f} right={:.1f} refDz={:.1f} "
                        "feetDz={} pelvis={} heading={:.1f}",
            id, label, flat, fwd, right, b.pos.z - a.pos.z,
            (fa && fb) ? std::format("{:.1f}", *fb - *fa) : "?", pelv, dh);
    }

    // S512 DEFEAT-ALIGN-1: contact distances for the struggle / chokedown (A = the attacker, B = the victim, as
    // _SetupPair disables collision attacker first). Each hand's distance to every candidate bone on the partner,
    // and each actor's pelvis height above its own reference Z.
    void LogContacts(std::uint32_t id, const char* label, const Snap& a, const Snap& b) {
        if (!a.ok || !b.ok) return;
        auto dist = [](const Snap& s1, std::size_t i, const Snap& s2, std::size_t j) -> std::string {
            if (!s1.hasBone[i] || !s2.hasBone[j]) return "?";
            const auto d = s1.bone[i] - s2.bone[j];
            return std::format("{:.1f}", std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z));
        };
        auto hand = [&](const Snap& h, std::size_t hi, const Snap& o, std::initializer_list<std::size_t> targets) {
            std::string out;
            for (const auto t : targets) out += std::format(" {}={}", kBoneTags[t], dist(h, hi, o, t));
            return out;
        };
        const std::initializer_list<std::size_t> onB = { kNeck, kLFarm, kRFarm, kLUarm, kRUarm, kSpn2 };
        const std::initializer_list<std::size_t> onA = { kLFarm, kRFarm, kNeck };
        auto lift = [](const Snap& s) { return s.hasBone[kPelv] ? std::format("{:.1f}", s.bone[kPelv].z - s.pos.z) : std::string("?"); };
        SKSE::log::info("[Align] contact {} t={} A.lhand:{} | A.rhand:{} | B.lhand:{} | B.rhand:{} | pelvLift A={} B={} -- S512 DEFEAT-ALIGN-1",
            id, label, hand(a, kLHand, b, onB), hand(a, kRHand, b, onB), hand(b, kLHand, a, onA), hand(b, kRHand, a, onA),
            lift(a), lift(b));
    }

    // ---- controller / collision (what SetNoCollision leaves colliding) ----
    std::string ShapeTree(const RE::hkpShape* sh, int depth, int& budget) {
        if (!sh || budget <= 0 || depth > 5) return {};
        --budget;
        std::string mat = "-";
        if (sh->userData) {
            const auto m = static_cast<std::uint32_t>(sh->userData->materialID);
            mat = (sh->userData->materialID == RE::MATERIAL_ID::kCharacterBumper) ? "BUMPER" : std::format("{:08X}", m);
        }
        std::string out = std::format("{{t{} m={}", static_cast<int>(sh->type), mat);
        if (sh->type == RE::hkpShapeType::kCapsule) {
            auto* cap = static_cast<const RE::hkpCapsuleShape*>(sh);
            alignas(16) float va[4], vb[4];
            _mm_store_ps(va, cap->vertexA.quad);
            _mm_store_ps(vb, cap->vertexB.quad);
            out += std::format(" capsule r={:.3f} az={:.3f} bz={:.3f}", cap->radius, va[2], vb[2]);
        }
        if (sh->type == RE::hkpShapeType::kList) {
            auto* list = static_cast<const RE::hkpListShape*>(sh);
            for (auto& child : list->childInfo) out += " " + ShapeTree(child.shape, depth + 1, budget);
        } else if (const auto* c = sh->GetContainer()) {
            for (auto key = c->GetFirstKey(); key != RE::HK_INVALID_SHAPE_KEY && budget > 0; key = c->GetNextKey(key)) {
                RE::hkpShapeBuffer buf{};
                out += " " + ShapeTree(c->GetChildShape(key, buf), depth + 1, budget);
            }
        }
        return out + "}";
    }

    const RE::hkpShape* ControllerShape(RE::bhkCharacterController* ctrl) {
        if (auto* proxy = skyrim_cast<RE::bhkCharProxyController*>(ctrl)) {
            auto* cp = proxy->GetCharacterProxy();
            return (cp && cp->shapePhantom) ? cp->shapePhantom->collidable.shape : nullptr;
        }
        if (auto* rb = skyrim_cast<RE::bhkCharRigidBodyController*>(ctrl)) {
            auto* body = rb->GetRigidBody();
            return (body && body->GetCollidable()) ? body->GetCollidable()->GetShape() : nullptr;
        }
        return nullptr;
    }

    void LogController(std::uint32_t id, const char* role, RE::Actor* a) {
        auto* ctrl = a ? a->GetCharController() : nullptr;
        if (!ctrl) {
            SKSE::log::info("[Align] ctrl {} {} no character controller", id, role);
            return;
        }
        RE::CFilter cf{};
        ctrl->GetCollisionFilterInfo(cf);
        const char* kind = skyrim_cast<RE::bhkCharProxyController*>(ctrl) ? "proxy"
                         : skyrim_cast<RE::bhkCharRigidBodyController*>(ctrl) ? "rigid" : "other";
        int budget = 24;
        SKSE::log::info("[Align] ctrl {} {} kind={} layer={} sysGroup={} noColl={} radius={:.2f} height={:.2f} "
                        "actorHeight={:.2f} ctrlScale={:.3f} shapes={}",
            id, role, kind, static_cast<int>(cf.GetCollisionLayer()), cf.GetSystemGroup(), cf.QNoCollision(),
            ctrl->radius, ctrl->height, ctrl->actorHeight, ctrl->scale, ShapeTree(ControllerShape(ctrl), 0, budget));
        if (!g_filterLogged) {
            g_filterLogged = true;
            if (auto* f = RE::bhkCollisionFilter::GetSingleton()) {
                const auto row = f->layerBitfields[static_cast<int>(RE::COL_LAYER::kCharController)];
                SKSE::log::info("[Align] filter CharController row={:016X} vsCharController={} vsBiped={}",
                    row, (row >> static_cast<int>(RE::COL_LAYER::kCharController)) & 1,
                    (row >> static_cast<int>(RE::COL_LAYER::kBiped)) & 1);
            }
        }
    }

    void SnapPair(std::uint32_t id, RE::FormID aId, RE::FormID bId, std::string label, bool withCtrl, bool withContacts = false) {
        SKSE::GetTaskInterface()->AddTask([id, aId, bId, label = std::move(label), withCtrl, withContacts]() {
            auto* a = Lookup(aId);
            auto* b = Lookup(bId);
            const auto sa = Take(a);
            const auto sb = Take(b);
            LogActor(id, label.c_str(), "A", sa);
            LogActor(id, label.c_str(), "B", sb);
            LogPair(id, label.c_str(), sa, sb);
            if (withContacts) LogContacts(id, label.c_str(), sa, sb);
            if (withCtrl) {
                LogController(id, "A", a);
                LogController(id, "B", b);
            }
        });
    }

    bool PairEnded(std::uint32_t id) {
        std::lock_guard lk(g_lock);
        auto it = std::find_if(g_active.begin(), g_active.end(), [id](const Active& x) { return x.id == id; });
        return it == g_active.end() || it->ended;
    }

    // S512 DEFEAT-ALIGN-1 (spec Phase A item 5): every placement step of the first 8 s, frame by frame. Logs each
    // position jump (> 1 unit), heading change (> 2 deg) and 3D root scale change of either actor with its time since
    // the pair formed, so the step that resets root3D (MoveTo / SetPosition / SetVehicle / the pin) can be named
    // against the Papyrus log's step lines. Reads run on the game thread; at most 60 lines per pair.
    struct StepState {
        bool         have[2]{};
        RE::NiPoint3 pos[2]{};
        float        ang[2]{};
        float        scale[2]{};
        int          lines = 0;
    };

    void ScheduleSteps(std::uint32_t id, RE::FormID aId, RE::FormID bId) {
        auto st = std::make_shared<StepState>();
        const auto t0 = Clock::now();
        std::thread([id, aId, bId, st, t0]() {
            while (Clock::now() - t0 < std::chrono::seconds(8)) {
                std::this_thread::sleep_for(std::chrono::milliseconds(33));
                if (PairEnded(id)) return;
                SKSE::GetTaskInterface()->AddTask([id, aId, bId, st, t0]() {
                    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - t0).count();
                    const RE::FormID ids[2] = { aId, bId };
                    for (int k = 0; k < 2; ++k) {
                        auto* act = Lookup(ids[k]);
                        if (!act || st->lines >= 60) continue;
                        auto* root = act->Get3D(false);
                        const auto p = act->GetPosition();
                        const float ang = act->GetAngleZ();
                        const float sc = root ? root->local.scale : -1.f;
                        if (st->have[k]) {
                            const auto d = p - st->pos[k];
                            const float jump = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
                            float dh = Deg(ang - st->ang[k]);
                            while (dh > 180.f) dh -= 360.f;
                            while (dh < -180.f) dh += 360.f;
                            const bool scaleChanged = std::fabs(sc - st->scale[k]) > 0.002f;
                            if (jump > 1.f || std::fabs(dh) > 2.f || scaleChanged) {
                                ++st->lines;
                                SKSE::log::info("[Align] step {} +{}ms {} '{}' pos jump {:.1f} to {} heading {:+.1f} root3d {:.3f}{} -- S512 DEFEAT-ALIGN-1",
                                    id, ms, k == 0 ? "A" : "B", act->GetDisplayFullName() ? act->GetDisplayFullName() : "?",
                                    jump, P(p), dh, sc, scaleChanged ? std::format(" (was {:.3f})", st->scale[k]) : std::string());
                            }
                        }
                        st->have[k] = true;
                        st->pos[k] = p;
                        st->ang[k] = ang;
                        st->scale[k] = sc;
                    }
                });
            }
        }).detach();
    }

    // S512 DEFEAT-ALIGN-1: snapshots on a pair clip's first event (the chokedown included): +0, +0.25 s, +1 s, +3 s,
    // with the contact distances. One timeline per pair at a time (the partner's event 0.5 s later shares it).
    std::unordered_map<RE::FormID, std::string> g_lastClip;      // actor -> last struggle / chokedown clip seen
    std::unordered_map<std::uint32_t, Clock::time_point> g_clipTimelineAt;   // pair -> when its last clip timeline began
    const auto g_probeT0 = Clock::now();

    void ScheduleClipTimeline(std::uint32_t id, RE::FormID aId, RE::FormID bId, const std::string& clip) {
        SnapPair(id, aId, bId, clip + "+0", false, true);
        std::thread([id, aId, bId, clip]() {
            const std::pair<int, const char*> steps[] = { { 250, "+0.25s" }, { 750, "+1s" }, { 2000, "+3s" } };
            for (const auto& [waitMs, label] : steps) {
                std::this_thread::sleep_for(std::chrono::milliseconds(waitMs));
                if (PairEnded(id)) return;
                SnapPair(id, aId, bId, clip + label, false, true);
            }
        }).detach();
    }

    void ScheduleTimeline(std::uint32_t id, RE::FormID aId, RE::FormID bId) {
        SnapPair(id, aId, bId, "setup", true);
        ScheduleSteps(id, aId, bId);
        std::thread([id, aId, bId]() {
            const std::pair<int, const char*> steps[] = { { 500, "0.5s" }, { 1500, "2s" }, { 4000, "6s" }, { 6000, "12s" } };
            for (const auto& [waitMs, label] : steps) {
                std::this_thread::sleep_for(std::chrono::milliseconds(waitMs));
                {
                    std::lock_guard lk(g_lock);
                    auto it = std::find_if(g_active.begin(), g_active.end(), [id](const Active& x) { return x.id == id; });
                    if (it == g_active.end() || it->ended) return;   // scene already over
                }
                SnapPair(id, aId, bId, label, false);
            }
        }).detach();
    }
}

// S472: the log runs only when Data/SKSE/Plugins/SNBaka_Debug.ini says bAlignmentLog=1. Test dists ship that ini;
// release dists do not, so the probe stays inert there. Read once per game start.
bool AlignmentProbe::Enabled() noexcept {
    static const bool on = [] {
        bool v = false;
        try {
            std::ifstream f("Data/SKSE/Plugins/SNBaka_Debug.ini");
            std::string line;
            while (f && std::getline(f, line)) {
                std::string t;
                for (const char c : line) if (c != ' ' && c != '\t' && c != '\r') t += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (t.rfind("balignmentlog=", 0) == 0) v = t.size() > 14 && t[14] == '1';
            }
        } catch (...) { v = false; }
        SKSE::log::info("[Align] S472 alignment log switch: {} (SNBaka_Debug.ini bAlignmentLog)", v ? "ON" : "off");
        return v;
    }();
    return on;
}

void AlignmentProbe::OnCollisionToggle(RE::Actor* a_actor, bool a_disable) noexcept {
    if (!a_actor || !Enabled()) return;
    const auto id = a_actor->GetFormID();
    try {
        std::lock_guard lk(g_lock);
        const auto inIt = std::find(g_inScene.begin(), g_inScene.end(), id);
        if (a_disable) {
            if (inIt != g_inScene.end()) return;   // repeat disable from an overlapping call site
            g_inScene.push_back(id);
            const auto now = Clock::now();
            if (g_pendingActor && g_pendingActor != id && now - g_pendingAt <= kPairWindow) {
                const Active act{ g_nextId++, g_pendingActor, id, false };
                g_active.push_back(act);
                g_pendingActor = 0;
                auto* other = RE::TESForm::LookupByID<RE::Actor>(act.a);
                SKSE::log::info("[Align] pair {}: A='{}' ({:08X}) B='{}' ({:08X}) - S449 Phase 0 alignment log",
                    act.id, other && other->GetDisplayFullName() ? other->GetDisplayFullName() : "?", act.a,
                    a_actor->GetDisplayFullName() ? a_actor->GetDisplayFullName() : "?", act.b);
                ScheduleTimeline(act.id, act.a, act.b);
            } else {
                g_pendingActor = id;
                g_pendingAt = now;
            }
            return;
        }
        if (inIt == g_inScene.end()) return;
        g_inScene.erase(inIt);
        if (g_pendingActor == id) g_pendingActor = 0;
        for (auto it = g_active.begin(); it != g_active.end();) {
            if (it->a == id || it->b == id) {
                if (!it->ended) {
                    it->ended = true;
                    SnapPair(it->id, it->a, it->b, "end", false);
                }
                const bool bothOut = std::find(g_inScene.begin(), g_inScene.end(), it->a) == g_inScene.end() &&
                                     std::find(g_inScene.begin(), g_inScene.end(), it->b) == g_inScene.end();
                if (bothOut) { it = g_active.erase(it); continue; }
            }
            ++it;
        }
    } catch (...) {
        // Diagnostics must never take the game down.
    }
}

// S512 DEFEAT-ALIGN-1 (spec Phase A items 1-2): called from the Paired Align NotifyAnimationGraph hook for every
// animation event. For the defeat sequence's clips (Babo_Struggle_*, Babo_DefeatResist_*) it logs whether the graph
// accepted the event and whether the actor's graph was still in bleedout, with a millisecond clock, so the start lag
// between the two actors can be read; on a clip the actor had not played yet it starts a clip timeline for its pair.
void AlignmentProbe::OnAnimEvent(RE::Actor* a_actor, const char* a_event, bool a_accepted) noexcept {
    if (!a_actor || !a_event || !Enabled()) return;
    try {
        std::string ev;
        for (const char* c = a_event; *c; ++c) ev += static_cast<char>(std::tolower(static_cast<unsigned char>(*c)));
        // S524: every Investigate / Inspect stage too
        if (ev.rfind("babo_struggle_", 0) != 0 && ev.rfind("babo_defeatresist_", 0) != 0 &&
            ev.rfind("babo_investigation_", 0) != 0 && ev.rfind("babo_captured", 0) != 0) return;
        const auto id = a_actor->GetFormID();
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - g_probeT0).count();
        std::uint32_t pairId = 0;
        RE::FormID pa = 0, pb = 0;
        const char* role = "-";
        bool fresh = false, timeline = false;
        {
            std::lock_guard lk(g_lock);
            auto& last = g_lastClip[id];
            fresh = last != ev;
            last = ev;
            for (const auto& act : g_active) {
                if (act.ended || (act.a != id && act.b != id)) continue;
                pairId = act.id;
                pa = act.a;
                pb = act.b;
                role = act.a == id ? "A" : "B";
                break;
            }
            if (fresh && pairId) {
                auto& at = g_clipTimelineAt[pairId];
                const auto now = Clock::now();
                if (at == Clock::time_point{} || now - at > std::chrono::milliseconds(500)) {
                    at = now;
                    timeline = true;
                }
            }
        }
        if (!fresh && a_accepted) return;   // the 2 s re-sends of a clip that is already playing
        SKSE::GetTaskInterface()->AddTask([h = a_actor->GetHandle(), ev, a_accepted, ms, pairId, role, fresh]() {
            auto ap = h.get();
            auto* act = ap.get();
            if (!act) return;
            bool bleed = false;
            const bool hasVar = act->GetGraphVariableBool("IsBleedingOut", bleed);
            SKSE::log::info("[Align] event {} {} '{}' {} accepted={} graphBleedout={} t={}ms{} -- S512 DEFEAT-ALIGN-1",
                pairId ? std::to_string(pairId) : std::string("-"), role,
                act->GetDisplayFullName() ? act->GetDisplayFullName() : "?", ev, a_accepted ? "yes" : "NO",
                hasVar ? (bleed ? "yes" : "no") : "n/a", ms, fresh ? "" : " (repeat)");
        });
        if (timeline) ScheduleClipTimeline(pairId, pa, pb, ev);
    } catch (...) {
        // Diagnostics must never take the game down.
    }
}
