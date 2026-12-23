// Paired Align solver - by Hedgeborn (Shin), merged into the Baka DLL in S507 (see PA_Solver.h). S507 additions:
// the contact targets, ContactMiss, HandReach and the Kind::Contact branch of Solve.
#include "PA_Solver.h"

#include <algorithm>
#include <cstdio>

namespace PA::S
{
    const char* const kTargetNames[kTargets] = { "breastL", "breastR", "groin", "buttL", "buttR", "belly" };

    const char* const kNodeNames[kJoints] = {
        "NPC Pelvis [Pelv]", "NPC Spine [Spn0]", "NPC Spine1 [Spn1]", "NPC Spine2 [Spn2]", "NPC Neck [Neck]",
        "NPC Head [Head]", "NPC L UpperArm [LUar]", "NPC L Forearm [LLar]", "NPC L Hand [LHnd]", "NPC L Finger20 [LF20]",
        "NPC R UpperArm [RUar]", "NPC R Forearm [RLar]", "NPC R Hand [RHnd]", "NPC R Finger20 [RF20]",
        "NPC L Thigh [LThg]", "NPC L Calf [LClf]", "NPC L Foot [Lft ]", "NPC R Thigh [RThg]", "NPC R Calf [RClf]",
        "NPC R Foot [Rft ]", "NPC L Toe0 [LToe]", "NPC R Toe0 [RToe]"
    };
    // Skyrim: Spine -> Spine1 -> Spine2 -> {Neck -> Head, Clavicles -> UpperArms ...}; Pelvis -> Thighs. Spine is not
    // under Pelvis (both hang off COM), so rotating Spine never moves the legs and the other way round.
    const int kParent[kJoints] = {
        -1, -1, Spine, Spine1, Spine2, Neck,
        Spine2, LUpper, LFore, LHand,
        Spine2, RUpper, RFore, RHand,
        Pelvis, LThigh, LCalf, Pelvis, RThigh, RCalf, LFoot, RFoot
    };

    namespace
    {
        constexpr float kPi = 3.14159265f;
        constexpr float Deg(float d) { return d * kPi / 180.0f; }

        bool IsDesc(int a_j, int a_anc)
        {
            for (int p = kParent[a_j]; p != -1; p = kParent[p])
                if (p == a_anc)
                    return true;
            return false;
        }
        int Depth(int a_j)
        {
            int d = 0;
            for (int p = kParent[a_j]; p != -1; p = kParent[p])
                ++d;
            return d;
        }
        float Lerp(const float* a_arr, float a_l)
        {
            a_l = std::clamp(a_l, 0.0f, static_cast<float>(kLevels - 1));
            const int   i = std::min(kLevels - 2, static_cast<int>(a_l));
            const float t = a_l - static_cast<float>(i);
            return a_arr[i] * (1.0f - t) + a_arr[i + 1] * t;
        }

        struct W
        {
            Pose                     pose;
            std::array<M3, kJoints>  c{};    // cumulative world rotation since the animated pose
            std::array<M3, kJoints>  own{};  // this joint's own rotations only (for limits / output)
            std::array<bool, kJoints> out{};
            V3                       shift{};
            const Body*              body{};
            ActorOut*                res{};
        };

        void Shift(W& a_w, const V3& a_s)
        {
            for (auto& p : a_w.pose.p) p += a_s;
            a_w.pose.mouth += a_s;
            a_w.pose.root += a_s;
            a_w.shift += a_s;
        }

        void Rotate(W& a_w, int a_k, const M3& a_d)
        {
            if (!a_w.pose.has[a_k])
                return;
            const V3 piv = a_w.pose.p[a_k];
            for (int j = 0; j < kJoints; ++j) {
                if (j == a_k || IsDesc(j, a_k)) {
                    a_w.pose.p[j] = piv + a_d * (a_w.pose.p[j] - piv);
                    a_w.c[j] = a_d * a_w.c[j];
                }
            }
            if (a_k == Head || IsDesc(Head, a_k))
                a_w.pose.mouth = piv + a_d * (a_w.pose.mouth - piv);
            a_w.own[a_k] = a_d * a_w.own[a_k];
            a_w.out[a_k] = true;
        }

        // Two-bone IK: a (root joint), b (middle), c (end) so that c reaches a_target. The bend plane is the
        // animated one. a_keepEnd: the end keeps its animated world orientation (feet flat, hands as posed).
        bool TwoBone(W& a_w, int a_a, int a_b, int a_c, V3 a_target, const V3& a_pole, bool a_keepEnd)
        {
            auto& P = a_w.pose.p;
            if (!a_w.pose.has[a_a] || !a_w.pose.has[a_b] || !a_w.pose.has[a_c])
                return false;
            const V3    A = P[a_a], B = P[a_b], C = P[a_c];
            const float la = (B - A).Len(), lb = (C - B).Len();
            if (la < 1e-3f || lb < 1e-3f)
                return false;
            const float d = std::clamp((a_target - A).Len(), std::fabs(la - lb) + 1e-3f, la + lb - 1e-3f);
            const float cos0 = std::clamp((A - B).Dot(C - B) / (la * lb), -1.0f, 1.0f);
            const float cos1 = std::clamp((la * la + lb * lb - d * d) / (2.0f * la * lb), -1.0f, 1.0f);
            V3          n = (C - B).Cross(A - B);
            if (n.Len() < 1e-4f * la * lb)  // straight limb: bend toward the pole
                n = (C - A).Cross(a_pole);
            n = n.Norm();
            if (n.Len() > 0.5f)
                Rotate(a_w, a_b, AxisAngle(n, std::acos(cos0) - std::acos(cos1)));
            Rotate(a_w, a_a, Arc(P[a_c] - P[a_a], a_target - P[a_a]));
            if (a_keepEnd)
                Rotate(a_w, a_c, a_w.c[a_c].T());
            return true;
        }

        // CCD over a chain so a_w.pose.mouth reaches a_target; per-joint angle caps.
        float MouthCCD(W& a_w, const V3& a_target, float a_scale)
        {
            const int   chain[] = { Head, Neck, Spine2, Spine1 };
            const float cap[] = { Deg(36), Deg(30), Deg(18), Deg(12) };
            const float share[] = { 0.55f, 0.55f, 0.5f, 0.5f };
            for (int it = 0; it < 6; ++it) {
                for (int i = 0; i < 4; ++i) {
                    const int j = chain[i];
                    if (!a_w.pose.has[j])
                        continue;
                    const V3 v1 = a_w.pose.mouth - a_w.pose.p[j], v2 = a_target - a_w.pose.p[j];
                    if (v1.Len() < 1e-3f || v2.Len() < 1e-3f)
                        continue;
                    M3          d = Scaled(Arc(v1, v2), share[i]);
                    const float have = Angle(a_w.own[j]);
                    const float add = Angle(d);
                    if (have + add > cap[i]) {
                        const float room = std::max(0.0f, cap[i] - have);
                        if (room < 1e-4f)
                            continue;
                        d = Scaled(d, room / add);
                    }
                    Rotate(a_w, j, d);
                }
                if ((a_w.pose.mouth - a_target).Len() < 0.05f * a_scale)
                    break;
            }
            return (a_w.pose.mouth - a_target).Len();
        }

        // Point on the actor's torso axis at height a_z: returns false above the shoulders / below the hips.
        bool AxisAt(const Pose& a_p, float a_z, V3& a_out, float& a_level)
        {
            const int pts[] = { Pelvis, Spine, Spine1, Spine2, Neck, Head };
            for (int i = 0; i < 5; ++i) {
                const int j0 = pts[i], j1 = pts[i + 1];
                if (!a_p.has[j0] || !a_p.has[j1])
                    continue;
                const float z0 = a_p.p[j0].z, z1 = a_p.p[j1].z;
                const bool  first = i == 0 && a_z < z0 && a_z > z0 - 16.0f * a_p.scale;  // hips / upper thighs below the pelvis bone
                if ((a_z >= std::min(z0, z1) && a_z <= std::max(z0, z1)) || first) {
                    const float t = first ? 0.0f : (std::fabs(z1 - z0) < 1e-3f ? 0.0f : (a_z - z0) / (z1 - z0));
                    a_out = a_p.p[j0] + (a_p.p[j1] - a_p.p[j0]) * t;
                    a_level = static_cast<float>(i) + t;
                    return true;
                }
            }
            return false;
        }

        float FrontEff(const Body& a_b, float a_lvl, float a_compress)
        {
            const float f = Lerp(a_b.front, a_lvl), pk = Lerp(a_b.frontPeak, a_lvl);
            return pk - a_compress * (pk - f);
        }

        // Ellipse radius of the torso at a level toward a horizontal direction given in the actor's frame.
        float TorsoR(const Body& a_b, float a_lvl, float a_f, float a_s, float a_compress)
        {
            const float rf = a_f >= 0 ? FrontEff(a_b, a_lvl, a_compress) : Lerp(a_b.back, a_lvl);
            const float rs = Lerp(a_b.side, a_lvl);
            const float h = std::sqrt(a_f * a_f + a_s * a_s);
            if (h < 1e-4f)
                return rf;
            const float cf = a_f / h, cs = a_s / h;
            return 1.0f / std::sqrt(cf * cf / (rf * rf) + cs * cs / (rs * rs));
        }

        V3 RightOf(const V3& a_fwd) { return a_fwd.Cross({ 0, 0, 1 }).Norm(); }

        // Closest points of two segments; returns the distance, a_dir = from the first to the second.
        float SegDist(const V3& p0, const V3& p1, const V3& q0, const V3& q1, V3& a_dir)
        {
            const V3    d1 = p1 - p0, d2 = q1 - q0, r = p0 - q0;
            const float a = d1.Dot(d1), e = d2.Dot(d2), f = d2.Dot(r);
            float       s = 0.0f, t = 0.0f;
            if (a < 1e-6f && e < 1e-6f) {
            } else if (a < 1e-6f) {
                t = std::clamp(f / e, 0.0f, 1.0f);
            } else {
                const float c = d1.Dot(r);
                if (e < 1e-6f) {
                    s = std::clamp(-c / a, 0.0f, 1.0f);
                } else {
                    const float b = d1.Dot(d2), den = a * e - b * b;
                    s = den > 1e-6f ? std::clamp((b * f - c * e) / den, 0.0f, 1.0f) : 0.0f;
                    t = (b * s + f) / e;
                    if (t < 0.0f) {
                        t = 0.0f;
                        s = std::clamp(-c / a, 0.0f, 1.0f);
                    } else if (t > 1.0f) {
                        t = 1.0f;
                        s = std::clamp((b - c) / a, 0.0f, 1.0f);
                    }
                }
            }
            a_dir = (q0 + d2 * t) - (p0 + d1 * s);
            return a_dir.Len();
        }

        // Smallest surface gap between the two actors' legs (thighs, calves); a_dir = direction it is measured in.
        float LegGap(const Pose& a_a, const Body& a_ba, const Pose& a_b, const Body& a_bb, V3& a_dir)
        {
            struct L
            {
                int   j0, j1;
                bool  thigh;
            };
            const L legs[] = { { LThigh, LCalf, true }, { LCalf, LFoot, false }, { RThigh, RCalf, true }, { RCalf, RFoot, false } };
            float   best = 1e9f;
            for (const auto& la : legs) {
                if (!a_a.has[la.j0] || !a_a.has[la.j1])
                    continue;
                for (const auto& lb : legs) {
                    if (!a_b.has[lb.j0] || !a_b.has[lb.j1])
                        continue;
                    V3          d;
                    const float dist = SegDist(a_a.p[la.j0], a_a.p[la.j1], a_b.p[lb.j0], a_b.p[lb.j1], d);
                    const float g = dist - (la.thigh ? a_ba.thighR : a_ba.calfR) * a_a.scale - (lb.thigh ? a_bb.thighR : a_bb.calfR) * a_b.scale;
                    if (g < best) {
                        best = g;
                        a_dir = d;
                    }
                }
            }
            return best;
        }

        struct Seg
        {
            int   j0, j1;
            int   kind;  // 0 torso (level = index offset), 1 limb
            float lvl0;
        };
        const Seg kSegs[] = {
            { Pelvis, Spine, 0, 0.0f }, { Spine, Spine1, 0, 1.0f }, { Spine1, Spine2, 0, 2.0f },
            { Spine2, Neck, 0, 3.0f }, { Neck, Head, 0, 4.0f },
            { LUpper, LFore, 1, 1 }, { LFore, LHand, 1, 2 }, { RUpper, RFore, 1, 1 }, { RFore, RHand, 1, 2 }
        };
        float LimbR(const Body& a_b, const Seg& a_s)
        {
            return a_s.lvl0 == 1 ? a_b.upperArmR : a_b.foreArmR;
        }

        struct Contact
        {
            bool  ok{};
            int   seg{};
            float t{}, f{}, r{}, z{}, w{}, surf{};
            float dist{}, distH{};  // palm to the axis point at reference height (3D, horizontal)
        };

        // Where a hand touches the partner in the animated pose, measured as if both had height 1.0.
        Contact FindContact(const Pose& a_x, const V3& a_palm, const Pose& a_y, const Body& a_by, const Settings& a_set)
        {
            Contact    best;
            best.surf = 1e9f;
            const V3   palmRef = a_x.root + (a_palm - a_x.root) * (1.0f / a_x.scale);
            const V3   right = RightOf(a_y.fwd);
            const auto ref = [&](int j) { return a_y.root + (a_y.p[j] - a_y.root) * (1.0f / a_y.scale); };
            for (int i = 0; i < static_cast<int>(std::size(kSegs)); ++i) {
                const Seg& s = kSegs[i];
                if (!a_y.has[s.j0] || !a_y.has[s.j1])
                    continue;
                const V3    p0 = ref(s.j0), p1 = ref(s.j1);
                const V3    ax = p1 - p0;
                const float L2 = ax.Dot(ax);
                if (L2 < 1e-4f)
                    continue;
                const float t = std::clamp((palmRef - p0).Dot(ax) / L2, 0.0f, 1.0f);
                const V3    q = p0 + ax * t;
                V3          dir = palmRef - q;
                float       r;
                if (s.kind == 0) {
                    const V3 h = dir.Flat();
                    r = TorsoR(a_by, s.lvl0 + t, h.Dot(a_y.fwd), h.Dot(right), 0.0f);
                } else {
                    r = LimbR(a_by, s);
                }
                const float surf = dir.Len() - r;
                if (surf < best.surf) {
                    const V3 dn = dir.Norm();
                    best = { true, i, t, dn.Dot(a_y.fwd), dn.Dot(right), dn.z, 0.0f, surf, dir.Len(), dir.Flat().Len() };
                }
            }
            if (best.surf > a_set.contactDist)
                best.ok = false;
            const float cd = a_set.contactDist;
            best.w = best.surf < 0.6f * cd ? 1.0f : std::clamp((cd - best.surf) / (0.4f * cd), 0.0f, 1.0f);
            return best;
        }

        // How deep a capsule sphere (centre a_p, radius a_r) sits inside the partner's torso, 0 if outside.
        float TorsoPen(const Pose& a_y, const Body& a_by, const V3& a_p, float a_r)
        {
            V3    ax;
            float lvl;
            if (!AxisAt(a_y, a_p.z, ax, lvl))
                return 0.0f;
            const V3    h = (a_p - ax).Flat();
            const float dl = h.Len();
            const V3    hn = dl > 1e-3f ? h * (1.0f / dl) : a_y.fwd;
            const float r = TorsoR(a_by, lvl, hn.Dot(a_y.fwd), hn.Dot(RightOf(a_y.fwd)), 0.0f) * a_y.scale;
            return std::max(0.0f, r + a_r - dl);
        }

        float ArmPen(const V3& a_sh, const V3& a_el, const V3& a_wr, float a_r, const Pose& a_y, const Body& a_by)
        {
            float tot = 0.0f;
            for (int i = 1; i <= 5; ++i) {
                const float t = static_cast<float>(i) / 5.0f;
                tot += TorsoPen(a_y, a_by, a_sh + (a_el - a_sh) * t, a_r);
                tot += TorsoPen(a_y, a_by, a_el + (a_wr - a_el) * t, a_r * 0.8f);
            }
            return tot;
        }

        // Where TwoBone would put the elbow and end for a target, without applying it (same math).
        void IkPreview(const V3& A, const V3& B, const V3& C, const V3& T, V3& a_el, V3& a_end)
        {
            const float la = (B - A).Len(), lb = (C - B).Len();
            a_el = B, a_end = C;
            if (la < 1e-3f || lb < 1e-3f)
                return;
            const float d = std::clamp((T - A).Len(), std::fabs(la - lb) + 1e-3f, la + lb - 1e-3f);
            const float cos0 = std::clamp((A - B).Dot(C - B) / (la * lb), -1.0f, 1.0f);
            const float cos1 = std::clamp((la * la + lb * lb - d * d) / (2.0f * la * lb), -1.0f, 1.0f);
            V3          n = (C - B).Cross(A - B);
            if (n.Len() < 1e-4f * la * lb)
                return;
            n = n.Norm();
            const M3 rb = AxisAngle(n, std::acos(cos0) - std::acos(cos1));
            const V3 c1 = B + rb * (C - B);
            const M3 ra = Arc(c1 - A, T - A);
            a_el = A + ra * (B - A);
            a_end = A + ra * (c1 - A);
        }

        // Swing the elbow around the shoulder-wrist line (hand stays put) so the arm goes around the partner's body
        // instead of through it. Returns the angle used, degrees.
        float ElbowClear(W& a_x, int a_up, int a_fo, int a_ha, const W& a_y)
        {
            const V3    sh = a_x.pose.p[a_up], el = a_x.pose.p[a_fo], wr = a_x.pose.p[a_ha];
            const float r = a_x.body->upperArmR * a_x.pose.scale;
            const V3    axis = (wr - sh).Norm();
            if (axis.Len() < 0.5f)
                return 0.0f;
            const float base = ArmPen(sh, el, wr, r, a_y.pose, *a_y.body);
            if (base < 0.3f * a_x.pose.scale)
                return 0.0f;
            float best = base, bestA = 0.0f;
            for (float deg : { 15.f, -15.f, 30.f, -30.f, 45.f, -45.f, 60.f, -60.f, 80.f, -80.f, 100.f, -100.f }) {
                const M3    R = AxisAngle(axis, Deg(deg));
                const V3    el2 = sh + R * (el - sh);
                const float pen = ArmPen(sh, el2, wr, r, a_y.pose, *a_y.body);
                if (pen + 0.05f * std::fabs(deg) * a_x.pose.scale / 15.0f < best) {
                    best = pen + 0.05f * std::fabs(deg) * a_x.pose.scale / 15.0f;
                    bestA = deg;
                }
            }
            if (bestA != 0.0f) {
                Rotate(a_x, a_up, AxisAngle(axis, Deg(bestA)));
                Rotate(a_x, a_ha, a_x.c[a_ha].T());  // the hand keeps its animated orientation
            }
            return bestA;
        }

        void Hands(W& a_x, const Pose& a_x0, W& a_y, const Pose& a_y0, const Settings& a_set)
        {
            const int sides[2][4] = { { LUpper, LFore, LHand, LFinger }, { RUpper, RFore, RHand, RFinger } };
            for (int sd = 0; sd < 2; ++sd) {
                const int up = sides[sd][0], fo = sides[sd][1], ha = sides[sd][2], fi = sides[sd][3];
                if (!a_x0.has[ha] || !a_x0.has[up] || !a_x0.has[fo])
                    continue;
                const auto palmOf = [&](const Pose& p) { return p.has[fi] ? (p.p[ha] + p.p[fi]) * 0.5f : p.p[ha]; };
                Contact     c = FindContact(a_x0, palmOf(a_x0), a_y0, *a_y.body, a_set);
                const bool  cal = a_x0.hasCalPalm[sd];
                const float g = cal ? a_x0.calPalm[sd] : 0.0f;  // palm to skin as animated, real bodies, equal heights
                if (cal) {
                    const float cd = a_set.contactDist;
                    c.ok = c.surf < 1e8f && g < cd;  // a segment was found and the palm touches as animated
                    c.w = g < 0.6f * cd ? 1.0f : std::clamp((cd - g) / (0.4f * cd), 0.0f, 1.0f);
                }
                if (!c.ok || c.w <= 0.0f)
                    continue;
                const Seg&  s = kSegs[c.seg];
                const Pose& Y = a_y.pose;
                const V3    q = Y.p[s.j0] + (Y.p[s.j1] - Y.p[s.j0]) * c.t;
                const V3    right = RightOf(Y.fwd);
                V3          dir = Y.fwd * c.f + right * c.r + V3{ 0, 0, c.z };
                float       r;
                if (s.kind == 0) {
                    const V3 h = dir.Flat();
                    r = TorsoR(*a_y.body, s.lvl0 + c.t, h.Dot(Y.fwd), h.Dot(right), a_set.compress) * Y.scale;
                    dir = h.Len() > 1e-3f ? h.Norm() : Y.fwd;
                } else {
                    const V3 ax = (Y.p[s.j1] - Y.p[s.j0]).Norm();
                    dir = (dir - ax * dir.Dot(ax)).Norm();
                    r = LimbR(*a_y.body, s) * Y.scale;
                }
                // calibrated: the skin is (reference distance - animated gap) from the axis, scaled to the partner
                if (cal && g < 8.0f)
                    r = ((s.kind == 0 ? c.distH : c.dist) - g) * Y.scale;
                const V3 palmT = q + dir * (r + a_set.palmGap * a_x.pose.scale);
                const V3 palmNow = palmOf(a_x.pose);
                V3       wristT = palmT - (palmNow - a_x.pose.p[ha]);
                const V3 move = wristT - a_x.pose.p[ha];
                if (move.Len() > a_set.maxHandMove * a_x.pose.scale) {
                    char b[160];
                    std::snprintf(b, sizeof(b), "%c hand: correction %.1f too big, left as animated", sd ? 'R' : 'L', move.Len());
                    a_x.res->notes.emplace_back(b);
                    continue;
                }
                // never cut deeper into the partner than the animation did: pick the largest share of the correction
                // whose arm (after IK) stays within the animated arm's penetration (or a small tolerance)
                const float armR = a_x.body->upperArmR * a_x.pose.scale;
                const float pen0 = ArmPen(a_x.pose.p[up], a_x.pose.p[fo], a_x.pose.p[ha], armR, a_y.pose, *a_y.body);
                const float tol = (std::max)(pen0, 1.5f * a_x.pose.scale);
                float       share = 0.0f;
                for (float s : { 1.0f, 0.8f, 0.6f, 0.4f, 0.2f }) {
                    V3 el, wr;
                    IkPreview(a_x.pose.p[up], a_x.pose.p[fo], a_x.pose.p[ha], a_x.pose.p[ha] + move * (c.w * s), el, wr);
                    if (ArmPen(a_x.pose.p[up], el, wr, armR, a_y.pose, *a_y.body) <= tol) {
                        share = s;
                        break;
                    }
                }
                if (share <= 0.0f) {
                    char b[160];
                    std::snprintf(b, sizeof(b), "%c hand: any correction would push the arm into the partner, left as animated", sd ? 'R' : 'L');
                    a_x.res->notes.emplace_back(b);
                    continue;
                }
                wristT = a_x.pose.p[ha] + move * (c.w * share);
                TwoBone(a_x, up, fo, ha, wristT, a_x.pose.fwd * -1.0f, true);
                const float sw = ElbowClear(a_x, up, fo, ha, a_y);
                char        b[220];
                std::snprintf(b, sizeof(b), "%c hand -> partner seg %d t=%.2f (ref surf %.1f, w %.2f) moved %.1f, elbow swing %.0f",
                    sd ? 'R' : 'L', c.seg, c.t, c.surf, c.w, (move * c.w).Len(), sw);
                a_x.res->notes.emplace_back(b);
            }
        }

        // S507: lean Spine2 / Spine1 (capped) so the shoulder comes close enough for the arm to reach a_palmT.
        float HandReach(W& a_x, int a_side, const V3& a_palmT)
        {
            auto&     P = a_x.pose.p;
            const int up = a_side ? RUpper : LUpper, fo = a_side ? RFore : LFore, ha = a_side ? RHand : LHand;
            if (!a_x.pose.has[up] || !a_x.pose.has[fo] || !a_x.pose.has[ha])
                return 0.0f;
            const float reach = 0.95f * ((P[fo] - P[up]).Len() + (P[ha] - P[fo]).Len());
            const int   chain[] = { Spine2, Spine1 };
            const float cap[] = { Deg(14), Deg(10) };
            float       used = 0.0f;
            for (int it = 0; it < 4; ++it) {
                const V3    wristT = a_palmT - (PalmOf(a_x.pose, a_side) - P[ha]);
                const V3    d = wristT - P[up];
                const float over = d.Len() - reach;
                if (over <= 0.5f * a_x.pose.scale)
                    break;
                const V3 shT = P[up] + d.Norm() * over;  // where the shoulder would need to be
                for (int i = 0; i < 2; ++i) {
                    const int j = chain[i];
                    if (!a_x.pose.has[j])
                        continue;
                    const V3 v1 = P[up] - P[j], v2 = shT - P[j];
                    if (v1.Len() < 1e-3f || v2.Len() < 1e-3f)
                        continue;
                    M3          dr = Scaled(Arc(v1, v2), 0.5f);
                    const float have = Angle(a_x.own[j]), add = Angle(dr);
                    if (have + add > cap[i]) {
                        const float room = std::max(0.0f, cap[i] - have);
                        if (room < 1e-4f)
                            continue;
                        dr = Scaled(dr, room / add);
                    }
                    Rotate(a_x, j, dr);
                    used += Angle(dr);
                }
            }
            return used * 180.0f / kPi;
        }

        // S507: one hand onto its target: the run's smoothed correction (minus what the body slide already did),
        // spine lean if out of reach, then his two-bone arm IK, his "never deeper into the partner" share and elbow swing.
        void ContactHand(W& a_x, W& a_y, const ContactRun& a_run, const V3& a_residual, const Settings& a_set)
        {
            const int sd = a_run.side;
            const int up = sd ? RUpper : LUpper, fo = sd ? RFore : LFore, ha = sd ? RHand : LHand;
            char      b[260];
            const V3  yr = RightOf(a_y.pose.fwd);
            if (!a_x.pose.has[up] || !a_x.pose.has[fo] || !a_x.pose.has[ha]) {
                std::snprintf(b, sizeof(b), "S507 contact %c -> %s: arm bones missing", sd ? 'R' : 'L', kTargetNames[a_run.target]);
                a_x.res->notes.emplace_back(b);
                return;
            }
            if (a_residual.Len() > a_run.maxMove * a_x.pose.scale) {
                std::snprintf(b, sizeof(b), "S507 contact %c -> %s: miss %.1f over the cap %.0f, left as animated", sd ? 'R' : 'L',
                    kTargetNames[a_run.target], a_residual.Len(), a_run.maxMove);
                a_x.res->notes.emplace_back(b);
                return;
            }
            const V3    palmT = PalmOf(a_x.pose, sd) + a_residual;
            const float lean = HandReach(a_x, sd, palmT);
            const V3    wristT0 = palmT - (PalmOf(a_x.pose, sd) - a_x.pose.p[ha]);
            const V3    move = wristT0 - a_x.pose.p[ha];
            const float armR = a_x.body->upperArmR * a_x.pose.scale;
            const float pen0 = ArmPen(a_x.pose.p[up], a_x.pose.p[fo], a_x.pose.p[ha], armR, a_y.pose, *a_y.body);
            const float tol = (std::max)(pen0, 1.5f * a_x.pose.scale);
            float       share = 0.0f;
            for (float s : { 1.0f, 0.8f, 0.6f, 0.4f, 0.2f }) {
                V3 el, wr;
                IkPreview(a_x.pose.p[up], a_x.pose.p[fo], a_x.pose.p[ha], a_x.pose.p[ha] + move * s, el, wr);
                if (ArmPen(a_x.pose.p[up], el, wr, armR, a_y.pose, *a_y.body) <= tol) {
                    share = s;
                    break;
                }
            }
            if (share <= 0.0f) {
                std::snprintf(b, sizeof(b), "S507 contact %c -> %s: any correction pushes the arm into the partner, left as animated",
                    sd ? 'R' : 'L', kTargetNames[a_run.target]);
                a_x.res->notes.emplace_back(b);
                return;
            }
            TwoBone(a_x, up, fo, ha, a_x.pose.p[ha] + move * share, a_x.pose.fwd * -1.0f, true);
            const float sw = ElbowClear(a_x, up, fo, ha, a_y);
            const V3    left = palmT - PalmOf(a_x.pose, sd);
            std::snprintf(b, sizeof(b),
                "S507 contact %c -> %s: corr %.1f (fwd %.1f side %.1f up %.1f in partner frame), after slide %.1f, share %.1f, "
                "lean %.0f deg, elbow %.0f, palm off target %.1f",
                sd ? 'R' : 'L', kTargetNames[a_run.target], a_run.corr.Len(), a_run.corr.Dot(a_y.pose.fwd), a_run.corr.Dot(yr), a_run.corr.z,
                a_residual.Len(), share, lean, sw, left.Len());
            a_x.res->notes.emplace_back(b);
        }

        // ---- S524: kind "shared" ----
        // Most Baka pairs are authored with both actors on ONE spot (read from the clips 2026-12-18): the clip itself
        // holds the spacing, and the hand-to-body contacts are exact when both play at the same place and height. So
        // the wanted contact is never guessed: every frame both animated poses are put back into the authored frame at
        // height 1.0, the touching points are read there, and the real bodies (their real heights, wherever they ended
        // up) are posed until the same points touch again.
        struct Shared
        {
            Pose a, b;  // the authored frame: a at the origin facing +y, both at height 1.0
        };

        V3 ToLocal(const Pose& p, const V3& v)
        {
            const V3 d = (v - p.root - V3{ 0, 0, p.lift }) * (1.0f / std::max(0.05f, p.scale));
            return { d.Dot(RightOf(p.fwd)), d.Dot(p.fwd), d.z };
        }

        Pose ToAuthored(const Pose& p, const V3& a_at, float a_rotDeg)
        {
            Pose        o = p;
            const float th = Deg(a_rotDeg);
            const V3    f{ std::sin(th), std::cos(th), 0.0f };
            const V3    r = RightOf(f);
            const auto  put = [&](const V3& v) {
                const V3 l = ToLocal(p, v);
                return a_at + r * l.x + f * l.y + V3{ 0, 0, l.z };
            };
            for (int j = 0; j < kJoints; ++j)
                if (p.has[j])
                    o.p[j] = put(p.p[j]);
            if (p.hasMouth)
                o.mouth = put(p.mouth);
            o.root = a_at;
            o.fwd = f;
            o.scale = 1.0f;
            return o;
        }

        // The partner pieces a hand can rest on. kind 0 torso (radius by level), 1 arm, 2 thigh, 3 calf, 4 hand, 5 head.
        struct TSeg
        {
            int   j0, j1, kind;
            float lvl0;
        };
        const TSeg kTouch[] = {
            { Pelvis, Spine, 0, 0.0f }, { Spine, Spine1, 0, 1.0f }, { Spine1, Spine2, 0, 2.0f }, { Spine2, Neck, 0, 3.0f },
            { Neck, Head, 5, 0 }, { Head, Head, 5, 1 },
            { LUpper, LFore, 1, 1 }, { LFore, LHand, 1, 2 }, { LHand, LFinger, 4, 0 },
            { RUpper, RFore, 1, 1 }, { RFore, RHand, 1, 2 }, { RHand, RFinger, 4, 0 },
            { LThigh, LCalf, 2, 0 }, { LCalf, LFoot, 3, 0 }, { RThigh, RCalf, 2, 0 }, { RCalf, RFoot, 3, 0 }
        };

        struct Touch
        {
            int   seg{ -1 };
            float t{}, surf{ 1e9f }, w{};
            V3    off{};  // authored: touched point -> palm, in the partner's frame at height 1.0 (right, ahead, up)
            float z{};    // authored height of the palm
        };

        Touch FindTouch(const Pose& a_x, int a_side, const Pose& a_y, const Body& a_by, float a_dist)
        {
            Touch    best;
            const int ha = a_side ? RHand : LHand;
            if (!a_x.has[ha])
                return best;
            const V3 palm = PalmOf(a_x, a_side);
            const V3 right = RightOf(a_y.fwd);
            for (int i = 0; i < static_cast<int>(std::size(kTouch)); ++i) {
                const TSeg& s = kTouch[i];
                if (!a_y.has[s.j0] || !a_y.has[s.j1])
                    continue;
                const V3    p0 = a_y.p[s.j0], ax = a_y.p[s.j1] - p0;
                const float L2 = ax.Dot(ax);
                const float t = L2 < 1e-4f ? 0.0f : std::clamp((palm - p0).Dot(ax) / L2, 0.0f, 1.0f);
                const V3    d = palm - (p0 + ax * t);
                float       r = 0.0f;
                switch (s.kind) {
                case 0: {
                    const V3 h = d.Flat();
                    r = TorsoR(a_by, s.lvl0 + t, h.Dot(a_y.fwd), h.Dot(right), 0.0f);
                    break;
                }
                case 1: r = s.lvl0 == 1 ? a_by.upperArmR : a_by.foreArmR; break;
                case 2: r = a_by.thighR; break;
                case 3: r = a_by.calfR; break;
                case 4: r = 1.5f; break;
                default: r = s.lvl0 == 1 ? a_by.headR + 3.0f : a_by.neckR; break;
                }
                const float surf = d.Len() - r;
                if (surf < best.surf)
                    best = { i, t, surf, 0.0f, { d.Dot(right), d.Dot(a_y.fwd), d.z }, palm.z };
            }
            if (best.seg < 0 || best.surf >= a_dist)
                best.w = 0.0f;
            else
                best.w = best.surf < 0.6f * a_dist ? 1.0f : std::clamp((a_dist - best.surf) / (0.4f * a_dist), 0.0f, 1.0f);
            return best;
        }

        // Where the palm belongs on the partner as posed right now.
        V3 TouchPoint(const Touch& a_t, const W& a_y)
        {
            const TSeg& s = kTouch[a_t.seg];
            const Pose& Y = a_y.pose;
            const V3    q = Y.p[s.j0] + (Y.p[s.j1] - Y.p[s.j0]) * a_t.t;
            const V3    o = RightOf(Y.fwd) * a_t.off.x + Y.fwd * a_t.off.y + V3{ 0, 0, a_t.off.z };
            return q + a_y.c[s.j0] * (o * Y.scale);
        }

        bool Standing(const Pose& a_ref) { return a_ref.has[Pelvis] && a_ref.p[Pelvis].z > 58.0f; }
        bool Planted(const Pose& a_ref, int a_foot) { return a_ref.has[a_foot] && a_ref.p[a_foot].z < 9.0f; }

        // His kiss knee bend, for any standing scene: the body sinks, the feet keep their animated place.
        float BendKnees(W& a_w, float a_down)
        {
            if (a_down < 0.2f)
                return 0.0f;
            const V3 fl = a_w.pose.p[LFoot], fr = a_w.pose.p[RFoot];
            Shift(a_w, { 0, 0, -a_down });
            TwoBone(a_w, LThigh, LCalf, LFoot, fl, a_w.pose.fwd, true);
            TwoBone(a_w, RThigh, RCalf, RFoot, fr, a_w.pose.fwd, true);
            return a_down;
        }

        // Tiptoe: the body rises, each foot pitches about its toes, which stay flat on the ground where they were.
        float Tiptoe(W& a_w, float a_up)
        {
            auto& P = a_w.pose.p;
            if (a_up < 0.2f || !a_w.pose.has[LToe] || !a_w.pose.has[RToe])
                return 0.0f;
            struct F
            {
                int th, ca, fo, to;
                V3  ankle;
                M3  pitch;
                V3  toe;
            };
            F f[2] = { { LThigh, LCalf, LFoot, LToe, {}, {}, {} }, { RThigh, RCalf, RFoot, RToe, {}, {}, {} } };
            for (auto& k : f) {
                const V3    v = P[k.fo] - P[k.to];
                const V3    u = v.Flat().Norm();
                const float R = v.Len();
                if (R < 1.0f || u.Len() < 0.5f)
                    return 0.0f;
                const float a0 = std::asin(std::clamp(v.z / R, -1.0f, 1.0f));
                const float a1 = std::asin(std::clamp((v.z + a_up) / R, -1.0f, 0.95f));
                k.pitch = AxisAngle(u.Cross({ 0, 0, 1 }), std::max(0.0f, a1 - a0));
                k.toe = P[k.to];
                k.ankle = k.toe + k.pitch * v;
            }
            Shift(a_w, { 0, 0, a_up });
            for (auto& k : f) {
                TwoBone(a_w, k.th, k.ca, k.fo, k.ankle, a_w.pose.fwd, true);
                Rotate(a_w, k.fo, k.pitch);
                Rotate(a_w, k.to, a_w.c[k.to].T());  // the toes stay flat
            }
            return a_up;
        }

        // If the clip has this actor looking at the partner, keep the eyes on the partner's real face.
        float AimHead(W& a_x, const Pose& a_rx, const W& a_y, const Pose& a_ry, float a_maxDeg)
        {
            if (!a_rx.has[Head] || !a_ry.has[Head] || !a_rx.hasMouth)
                return 0.0f;
            const V3 look = (a_rx.mouth - a_rx.p[Head]).Norm();
            const V3 to = (a_ry.p[Head] - a_rx.p[Head]).Norm();
            if (look.Dot(to) < 0.5f)
                return 0.0f;  // not looking at the partner's face: leave the head as animated
            const float lx = to.Dot(RightOf(a_rx.fwd)), ly = to.Dot(a_rx.fwd);
            const V3    was = RightOf(a_x.pose.fwd) * lx + a_x.pose.fwd * ly + V3{ 0, 0, to.z };
            const V3    now = (a_y.pose.p[Head] - a_x.pose.p[Head]).Norm();
            M3          d = Arc(was, now);
            float       ang = Angle(d);
            if (ang < Deg(1.5f))
                return 0.0f;
            if (ang > Deg(a_maxDeg)) {
                d = Scaled(d, Deg(a_maxDeg) / ang);
                ang = Deg(a_maxDeg);
            }
            if (a_x.pose.has[Neck]) {
                Rotate(a_x, Neck, Scaled(d, 0.4f));
                Rotate(a_x, Head, Scaled(d, 0.6f));
            } else {
                Rotate(a_x, Head, d);
            }
            return ang * 180.0f / kPi;
        }

        struct HandDone
        {
            float before{ -1.0f }, after{ -1.0f }, share{}, lean{};
            bool  capped{};
        };

        void PlaceHand(W& a_x, const Pose& a_rx, int a_side, const Touch& a_t, W& a_y, const Pose& a_ry, const Settings& a_set, bool a_last, HandDone& a_out)
        {
            if (a_t.w <= 0.0f)
                return;
            const int up = a_side ? RUpper : LUpper, fo = a_side ? RFore : LFore, ha = a_side ? RHand : LHand;
            auto&     P = a_x.pose.p;
            if (!a_x.pose.has[up] || !a_x.pose.has[fo] || !a_x.pose.has[ha])
                return;
            const V3 goal = TouchPoint(a_t, a_y);
            V3       miss = goal - PalmOf(a_x.pose, a_side);
            if (a_out.before < 0.0f)
                a_out.before = miss.Len();
            if (miss.Len() > a_set.maxHandMove * a_x.pose.scale) {
                a_out.capped = true;
                a_out.after = miss.Len();
                return;
            }
            const V3 want = PalmOf(a_x.pose, a_side) + miss * a_t.w;
            a_out.lean = std::max(a_out.lean, HandReach(a_x, a_side, want));
            const V3    move = want - PalmOf(a_x.pose, a_side);
            const float armR = a_x.body->upperArmR * a_x.pose.scale;
            // the arm may lie against the partner as deep as the animation itself has it, never deeper
            const float ref = ArmPen(a_rx.p[up], a_rx.p[fo], a_rx.p[ha], a_x.body->upperArmR, a_ry, *a_y.body) * a_y.pose.scale;
            const float pen0 = ArmPen(P[up], P[fo], P[ha], armR, a_y.pose, *a_y.body);
            const float tol = std::max({ pen0, ref, 1.5f * a_x.pose.scale }) * 1.25f + 2.0f;  // the contact is authored: be lenient
            float       share = 0.0f;
            for (float s : { 1.0f, 0.8f, 0.6f, 0.4f, 0.2f }) {
                V3 el, wr;
                IkPreview(P[up], P[fo], P[ha], P[ha] + move * s, el, wr);
                if (ArmPen(P[up], el, wr, armR, a_y.pose, *a_y.body) <= tol) {
                    share = s;
                    break;
                }
            }
            if (share > 0.0f)
                TwoBone(a_x, up, fo, ha, P[ha] + move * share, a_x.pose.fwd * -1.0f, true);
            a_out.share = share;
            if (a_last)
                a_out.after = (TouchPoint(a_t, a_y) - PalmOf(a_x.pose, a_side)).Len();
        }

        void SolveShared(W& wa, W& wb, const ContactGate& a_gate, const Settings& a_set, Result& r)
        {
            char        buf[420];
            if (wa.pose.size > 0.05f)
                wa.pose.scale = wa.pose.size;
            if (wb.pose.size > 0.05f)
                wb.pose.scale = wb.pose.size;
            const Pose  refA = ToAuthored(wa.pose, {}, 0.0f);
            const Pose  refB = ToAuthored(wb.pose, a_gate.rel, a_gate.relRot);
            const float avgS = 0.5f * (wa.pose.scale + wb.pose.scale);

            // 1) place: where b should stand for this clip pair, from a's real place and facing
            const V3    ra = RightOf(wa.pose.fwd);
            const V3    at = wa.pose.root + (ra * a_gate.rel.x + wa.pose.fwd * a_gate.rel.y) * avgS;
            const V3    err = (at - wb.pose.root).Flat();
            const float th = Deg(a_gate.relRot);
            const V3    wantF = wa.pose.fwd * std::cos(th) + ra * std::sin(th);
            const float turn = std::acos(std::clamp(wantF.Dot(wb.pose.fwd), -1.0f, 1.0f)) * 180.0f / kPi;
            if (err.Len() > a_gate.maxErr * avgS || turn > 35.0f) {
                std::snprintf(buf, sizeof(buf), "not aligned: S524 placement off by %.1f units, %.0f deg", err.Len(), turn);
                r.summary = buf;
                return;
            }
            const char* who = "off";
            if (a_set.poseSlide) {
                who = "nobody";
                if (wb.pose.canMove) {
                    Shift(wb, err);
                    who = "B";
                } else if (wa.pose.canMove) {
                    Shift(wa, err * -1.0f);
                    who = "A";
                }
            }

            // 2) the authored touches, and the height they happen at
            Touch tA[2], tB[2];
            float zs = 0.0f, zw = 0.0f;
            for (int s = 0; s < 2; ++s) {
                tA[s] = FindTouch(refA, s, refB, *wb.body, a_set.poseContactDist);
                tB[s] = FindTouch(refB, s, refA, *wa.body, a_set.poseContactDist);
                zs += tA[s].z * tA[s].w + tB[s].z * tB[s].w;
                zw += tA[s].w + tB[s].w;
            }
            const float zc = zw > 0.1f ? zs / zw : 100.0f;

            // 3) legs: at that height the taller body (or the one in heels) is this much too high; knees and toes each take
            // a share. No touch in the clip right now = nothing to reach, the legs stay as animated.
            const float touch = std::min(1.0f, zw);
            const float gap = ((wa.pose.scale - wb.pose.scale) * zc + wa.pose.lift - wb.pose.lift) * touch;
            W&          T = gap > 0.0f ? wa : wb;
            W&          L = gap > 0.0f ? wb : wa;
            const Pose& rT = gap > 0.0f ? refA : refB;
            const Pose& rL = gap > 0.0f ? refB : refA;
            const float g = std::fabs(gap);
            float       knee = 0.0f, toe = 0.0f;
            if (a_set.poseKnees && Standing(rT) && T.pose.has[LFoot] && T.pose.has[RFoot])
                knee = BendKnees(T, std::min(a_set.poseKneeShare * g, a_set.kneeMax * T.pose.scale));
            if (a_set.poseTiptoe && Standing(rL) && Planted(rL, LFoot) && Planted(rL, RFoot))
                toe = Tiptoe(L, std::min(a_set.poseTiptoeShare * g, a_set.poseTiptoeMax * L.pose.scale));

            // 4) heads, 5) arms (two passes: a hand can rest on an arm that moves too)
            float hA = 0.0f, hB = 0.0f;
            if (a_set.poseHead) {
                hA = AimHead(wa, refA, wb, refB, a_set.poseHeadMax);
                hB = AimHead(wb, refB, wa, refA, a_set.poseHeadMax);
            }
            HandDone dA[2], dB[2];
            if (a_set.poseArms) {
                for (int pass = 0; pass < 2; ++pass) {
                    for (int s = 0; s < 2; ++s) PlaceHand(wb, refB, s, tB[s], wa, refA, a_set, pass == 1, dB[s]);
                    for (int s = 0; s < 2; ++s) PlaceHand(wa, refA, s, tA[s], wb, refB, a_set, pass == 1, dA[s]);
                }
            }

            std::snprintf(buf, sizeof(buf),
                "S524 shared: place off %.1f (slide %s), %.0f deg; heights %.3f / %.3f, heels %.1f / %.1f, touch %.2f, gap %.1f at z %.0f: knees %s %.1f, tiptoe %s %.1f; head A %.0f B %.0f deg",
                err.Len(), who, turn, wa.pose.scale, wb.pose.scale, wa.pose.lift, wb.pose.lift, touch, g, zc, gap > 0.0f ? "A" : "B", knee, gap > 0.0f ? "B" : "A", toe, hA, hB);
            r.summary = buf;
            const auto note = [&](W& w, const char* tag, int s, const Touch& t, const HandDone& d) {
                if (t.seg < 0)
                    return;
                const char* j0 = kNodeNames[kTouch[t.seg].j0] + 4;
                std::snprintf(buf, sizeof(buf), "S524 %s %c palm on %s (authored gap %.1f, w %.2f): off %.1f -> %.1f, share %.1f, lean %.0f%s", tag,
                    s ? 'R' : 'L', j0, t.surf, t.w, d.before, d.after, d.share, d.lean, d.capped ? ", too far, left as animated" : "");
                w.res->notes.emplace_back(buf);
            };
            for (int s = 0; s < 2; ++s) {
                note(wa, "A", s, tA[s], dA[s]);
                note(wb, "B", s, tB[s], dB[s]);
            }
        }

        void Emit(W& a_w)
        {
            std::vector<int> js;
            for (int j = 0; j < kJoints; ++j)
                if (a_w.out[j])
                    js.push_back(j);
            std::stable_sort(js.begin(), js.end(), [](int a, int b) { return Depth(a) < Depth(b); });
            a_w.res->shift = a_w.shift;
            for (int j : js)
                a_w.res->rots.push_back({ j, a_w.c[j] });
        }
    }

    M3 AxisAngle(V3 a_axis, float a_rad)
    {
        a_axis = a_axis.Norm();
        const float c = std::cos(a_rad), s = std::sin(a_rad), t = 1.0f - c;
        const float x = a_axis.x, y = a_axis.y, z = a_axis.z;
        M3          r;
        r.m[0][0] = t * x * x + c, r.m[0][1] = t * x * y - s * z, r.m[0][2] = t * x * z + s * y;
        r.m[1][0] = t * x * y + s * z, r.m[1][1] = t * y * y + c, r.m[1][2] = t * y * z - s * x;
        r.m[2][0] = t * x * z - s * y, r.m[2][1] = t * y * z + s * x, r.m[2][2] = t * z * z + c;
        return r;
    }

    M3 Arc(V3 a_from, V3 a_to)
    {
        a_from = a_from.Norm(), a_to = a_to.Norm();
        const float d = std::clamp(a_from.Dot(a_to), -1.0f, 1.0f);
        if (d > 0.999999f)
            return M3::I();
        V3 ax = a_from.Cross(a_to);
        if (ax.Len() < 1e-6f) {
            ax = a_from.Cross({ 1, 0, 0 });
            if (ax.Len() < 1e-3f)
                ax = a_from.Cross({ 0, 1, 0 });
        }
        return AxisAngle(ax, std::acos(d));
    }

    float Angle(const M3& a_r)
    {
        const float tr = a_r.m[0][0] + a_r.m[1][1] + a_r.m[2][2];
        return std::acos(std::clamp((tr - 1.0f) * 0.5f, -1.0f, 1.0f));
    }

    M3 Scaled(const M3& a_r, float a_t)
    {
        const float th = Angle(a_r);
        if (th < 1e-6f)
            return M3::I();
        const V3 ax{ a_r.m[2][1] - a_r.m[1][2], a_r.m[0][2] - a_r.m[2][0], a_r.m[1][0] - a_r.m[0][1] };
        if (ax.Len() < 1e-6f)
            return a_t >= 0.5f ? a_r : M3::I();
        return AxisAngle(ax, th * a_t);
    }

    Kind KindFromString(const std::string& a_s)
    {
        if (a_s == "kiss") return Kind::Kiss;
        if (a_s == "fronthug") return Kind::FrontHug;
        if (a_s == "backhug") return Kind::BackHug;
        if (a_s == "hold") return Kind::Hold;
        if (a_s == "contact") return Kind::Contact;
        if (a_s == "shared") return Kind::Shared;
        return Kind::None;
    }

    // ---- S507: contact targets ----
    void FallbackTargets(Pose& a_p, const Body& a_b)
    {
        const V3    f = a_p.fwd, r = RightOf(a_p.fwd), up{ 0, 0, 1 };
        const float s = a_p.scale;
        auto put = [&](int t, const V3& v) {
            if (!a_p.hasT[t]) {
                a_p.t[t] = v;
                a_p.hasT[t] = true;
                a_p.tBone[t] = false;
            }
        };
        if (a_p.has[Spine2]) {
            // breast centres: in front of Spine2 a little inside the skin, a hand's width off the midline
            const V3 c = a_p.p[Spine2] + f * ((a_b.frontPeak[3] - 4.0f) * s) + up * (-3.0f * s);
            put(BreastL, c + r * (-5.5f * s));
            put(BreastR, c + r * (5.5f * s));
        }
        if (a_p.has[Pelvis]) {
            put(Groin, a_p.p[Pelvis] + f * (a_b.front[0] * s) + up * (-8.0f * s));
            const V3 b = a_p.p[Pelvis] + f * (-a_b.back[0] * s) + up * (-4.0f * s);
            put(ButtL, b + r * (-5.0f * s));
            put(ButtR, b + r * (5.0f * s));
        }
        if (a_p.has[Spine] && a_p.has[Spine1])
            put(Belly, (a_p.p[Spine] + a_p.p[Spine1]) * 0.5f + f * (Lerp(a_b.front, 1.5f) * s));
    }

    V3 PalmOf(const Pose& a_p, int a_side)
    {
        const int ha = a_side ? RHand : LHand, fi = a_side ? RFinger : LFinger;
        return a_p.has[fi] ? (a_p.p[ha] + a_p.p[fi]) * 0.5f : a_p.p[ha];
    }

    bool ContactMiss(const Pose& a_x, int a_side, const Pose& a_y, int a_target, int a_group, const V3& a_offset, V3& a_miss, int& a_resolved)
    {
        const int ha = a_side ? RHand : LHand, up = a_side ? RUpper : LUpper;
        if (!a_x.has[ha])
            return false;
        int t = a_target;
        if (a_group == 1 || a_group == 2) {  // breasts / butt: the side nearer this hand's shoulder
            const int tl = a_group == 1 ? BreastL : ButtL, tr = a_group == 1 ? BreastR : ButtR;
            if (!a_y.hasT[tl] && !a_y.hasT[tr])
                return false;
            if (!a_y.hasT[tl])
                t = tr;
            else if (!a_y.hasT[tr])
                t = tl;
            else {
                const V3 sh = a_x.has[up] ? a_x.p[up] : a_x.p[ha];
                t = (a_y.t[tl] - sh).Flat().Len() <= (a_y.t[tr] - sh).Flat().Len() ? tl : tr;
            }
        }
        if (t < 0 || t >= kTargets || !a_y.hasT[t])
            return false;
        // offset in the partner's frame: fwd, side (outward for a left/right target, else the partner's right), up
        const V3    r = RightOf(a_y.fwd);
        const float outward = (t == BreastL || t == ButtL) ? -1.0f : 1.0f;
        const V3    off = a_y.fwd * a_offset.x + r * (a_offset.y * outward) + V3{ 0, 0, a_offset.z };
        a_miss = a_y.t[t] + off * a_y.scale - PalmOf(a_x, a_side);
        a_resolved = t;
        return true;
    }

    Result Solve(const Pose& a_a, const Pose& a_b, const Body& a_bodyA, const Body& a_bodyB, Kind a_kind, const Settings& a_set,
        const ContactGate* a_gate, const std::vector<ContactRun>* a_runs)
    {
        static const ContactGate kDefaultGate{};
        const ContactGate& gate = a_gate ? *a_gate : kDefaultGate;
        Result r;
        W      wa, wb;
        wa.pose = a_a, wb.pose = a_b;
        wa.body = &a_bodyA, wb.body = &a_bodyB;
        wa.res = &r.a, wb.res = &r.b;
        if (a_kind == Kind::None)
            return r;
        if (a_kind == Kind::Shared) {  // S524: its own gate, its own pieces
            SolveShared(wa, wb, gate, a_set, r);
            Emit(wa);
            Emit(wb);
            return r;
        }
        char        buf[256];
        const float avgS = 0.5f * (a_a.scale + a_b.scale);
        Settings    set = a_set;
        if (a_kind == Kind::Hold)
            set.contactDist = a_set.holdContactDist;
        if (a_kind == Kind::BackHug)
            set.maxPull = a_set.maxPullBackHug;

        // Sanity gate: only align a placement that really is this kind of scene. DeD sets it up; if the placement
        // failed (collision, AI, a console-staged clip), posing toward a partner who is behind or far away would
        // bend bodies into nonsense, so leave the animation alone.
        {
            const float facing = a_a.fwd.Dot(a_b.fwd);  // -1 face to face, +1 same way
            const V3    d = (a_b.has[Pelvis] && a_a.has[Pelvis] ? a_b.p[Pelvis] - a_a.p[Pelvis] : a_b.root - a_a.root).Flat();
            const float ahead = d.Dot(a_a.fwd);
            const float dist = d.Len();
            const char* why = nullptr;
            if (a_kind == Kind::Contact) {  // S507: the pair's own gate (gropes stand further apart than hugs)
                if (gate.facing == 1 && facing > -0.5f)
                    why = "not facing each other";
                else if (gate.facing == 2 && facing < 0.5f)
                    why = "not facing the same way";
                else if (dist > gate.maxDist * avgS)
                    why = "too far apart";
            } else if ((a_kind == Kind::Kiss || a_kind == Kind::FrontHug) && facing > -0.5f)
                why = "not facing each other";
            else if (a_kind == Kind::BackHug && facing < 0.5f)
                why = "not facing the same way";
            else if (a_kind != Kind::Hold && ahead < -6.0f * avgS)
                why = "partner is behind";
            else if (dist > 45.0f * avgS)
                why = "too far apart";
            else if (a_kind == Kind::Kiss && a_a.hasMouth && a_b.hasMouth && (a_a.mouth - a_b.mouth).Len() > 60.0f * avgS)
                why = "mouths too far apart";
            if (why) {
                std::snprintf(buf, sizeof(buf), "not aligned: %s (facing %.2f, ahead %.1f, dist %.1f)", why, facing, ahead, dist);
                r.summary = buf;
                return r;
            }
        }

        // torso spacing on the CURRENT working poses: the closest pair of body levels (pelvis .. head, so a short
        // partner's head against a tall one's chest counts) touches (hugs, kiss) or at least does not overlap (hold);
        // legs never overlap
        auto Spacing = [&](const char* a_tag) {
            const Pose& A = wa.pose;
            const Pose& B = wb.pose;
            if (!set.spacing || !A.has[Pelvis] || !B.has[Pelvis])
                return;
            // kisses and hugs: B is in front of A, so spacing moves only along A's facing (no sideways sliding when
            // the hips sway); the arm hold stands side by side: hip to hip
            V3 u = (B.p[Pelvis] - A.p[Pelvis]).Flat();
            if (u.Len() < 1e-3f)
                u = (B.root - A.root).Flat();
            u = u.Norm();
            if (a_kind != Kind::Hold && a_kind != Kind::Contact)  // S507: contact spacing runs along the pelvis line, like the hold
                u = A.fwd.Dot(u) >= 0.0f ? A.fwd : A.fwd * -1.0f;
            const float comp = set.compress;
            float       minGap = 1e9f;
            int         nLv = 0, worstP = -1;
            // radius toward the partner at a (fractional) level: the calibrated posed value where both neighbouring
            // levels have one, else the body model's ellipse
            auto radiusAt = [&](const Pose& P, const Body& PB, float lvl, const V3& dir) {
                const int q0 = std::min(kLevels - 1, static_cast<int>(lvl)), q1 = std::min(kLevels - 1, q0 + 1);
                if (P.hasCalTorso[q0] && P.hasCalTorso[q1]) {
                    const float t = std::clamp(lvl - static_cast<float>(q0), 0.0f, 1.0f);
                    return (P.calTorso[q0] * (1.0f - t) + P.calTorso[q1] * t) * P.scale;
                }
                return TorsoR(PB, lvl, dir.Dot(P.fwd), dir.Dot(RightOf(P.fwd)), comp) * P.scale;
            };
            // P's body axis sampled every third of a segment (pelvis .. head) against Q's axis at the same height
            auto probe = [&](const Pose& P, const Body& PB, const Pose& Q, const Body& QB, float sign, int tag) {
                const int lv[] = { Pelvis, Spine, Spine1, Spine2, Neck, Head };
                const V3  dirP = u * -sign, dirQ = u * sign;
                for (int i = 0; i < kLevels; ++i) {
                    for (int k = 0; k < (i < kLevels - 1 ? 3 : 1); ++k) {
                        if (!P.has[lv[i]] || (k && !P.has[lv[i + 1]]))
                            continue;
                        const float t = static_cast<float>(k) / 3.0f;
                        const V3    pp = k ? P.p[lv[i]] + (P.p[lv[i + 1]] - P.p[lv[i]]) * t : P.p[lv[i]];
                        V3          ax;
                        float       ql;
                        if (!AxisAt(Q, pp.z, ax, ql))
                            continue;
                        const float rp = radiusAt(P, PB, static_cast<float>(i) + t, dirP);
                        const float rq = radiusAt(Q, QB, ql, dirQ);
                        const float d = (pp - ax).Dot(u) * sign;
                        if (d - rp - rq < minGap) {
                            minGap = d - rp - rq;
                            worstP = tag * 10 + i;
                        }
                        ++nLv;
                    }
                }
            };
            probe(B, a_bodyB, A, a_bodyA, 1.0f, 2);
            probe(A, a_bodyA, B, a_bodyB, -1.0f, 1);
            if (!nLv)
                return;
            const bool touch = a_kind != Kind::Hold && a_kind != Kind::Contact;  // S507: contact = never overlap, never pull
            float      corr = touch ? (set.touchClearance * avgS - minGap) : std::max(0.0f, -minGap);
            V3          ld;
            const float lg = LegGap(A, a_bodyA, B, a_bodyB, ld);
            float       k = 0.0f;
            if (lg < 1e8f) {
                k = u.Dot(ld.Flat().Norm());
                if (lg + corr * k < 0.0f && k > 0.25f)
                    corr = -lg / k;
            }
            const float cap = set.maxShift * avgS;
            corr = std::clamp(corr, -std::min(cap, set.maxPull * avgS), cap);
            W* mover = B.canMove ? &wb : (A.canMove ? &wa : nullptr);
            if (mover && std::fabs(corr) > 0.05f)
                Shift(*mover, (mover == &wb ? u : u * -1.0f) * corr);
            static const char* kLv[] = { "pelvis", "spine", "spine1", "spine2", "neck", "head" };
            std::snprintf(buf, sizeof(buf), "%s: body gap %.1f (%s %s), legs %.1f -> %s moves %.1f; ", a_tag, minGap,
                worstP / 10 == 1 ? "A" : "B", worstP >= 0 ? kLv[worstP % 10] : "-", lg < 1e8f ? lg : 99.0f,
                mover == &wb ? "B" : (mover ? "A" : "nobody"), corr);
            r.summary += buf;
        };

        if (a_kind == Kind::Kiss && set.kiss && a_a.hasMouth && a_b.hasMouth) {
            // kiss: taller bends the knees (feet stay planted), bodies spaced, both reach with neck/spine, lips meet;
            // the reach leans the bodies, so spacing and reach run twice
            const bool aTaller = wa.pose.mouth.z >= wb.pose.mouth.z;
            W&         T = aTaller ? wa : wb;
            W&         Sh = aTaller ? wb : wa;
            const float dz = T.pose.mouth.z - Sh.pose.mouth.z;
            if (set.legs && dz > 0.5f) {
                const float kd = std::min(set.kneeShare * dz, set.kneeMax * T.pose.scale);
                const V3    fl = T.pose.p[LFoot], fr = T.pose.p[RFoot];
                Shift(T, { 0, 0, -kd });
                const bool okL = TwoBone(T, LThigh, LCalf, LFoot, fl, T.pose.fwd, true);
                const bool okR = TwoBone(T, RThigh, RCalf, RFoot, fr, T.pose.fwd, true);
                const float eL = (T.pose.p[LFoot] - fl).Len(), eR = (T.pose.p[RFoot] - fr).Len();
                std::snprintf(buf, sizeof(buf), "kiss: height gap %.1f, taller bends knees %.1f (feet off %.1f/%.1f%s); ", dz, kd, eL, eR,
                    okL && okR ? "" : ", leg missing");
                r.summary += buf;
            }
            const float before = (T.pose.mouth - Sh.pose.mouth).Len();
            float       eT = 0, eS = 0;
            for (int pass = 0; pass < 2; ++pass) {
                Spacing(pass ? "re-spaced" : "spacing");
                const V3    mT = T.pose.mouth, mS = Sh.pose.mouth;
                const V3    M = mS + (mT - mS) * set.shorterShare;
                const V3    n = (mT - mS).Norm();
                const float half = 0.5f * set.lipGap * avgS;
                eT = MouthCCD(T, M + n * half, T.pose.scale);
                eS = MouthCCD(Sh, M - n * half, Sh.pose.scale);
            }
            std::snprintf(buf, sizeof(buf), "lips %.1f apart, now %.1f (residual %.1f/%.1f); ", before,
                (T.pose.mouth - Sh.pose.mouth).Len(), eT, eS);
            r.summary += buf;
        } else if (a_kind == Kind::Contact) {
            // S507: hands onto named targets. 1) optional no-overlap spacing; 2) slide one body (horizontal only,
            // capped) by a share of the misses; 3) each hand takes the rest with spine lean + arm IK.
            if (gate.noOverlap)
                Spacing("spacing");
            V3  rel{};  // how far a should move relative to b
            int nOn = 0;
            if (a_runs) {
                for (const auto& run : *a_runs) {
                    if (!run.on)
                        continue;
                    rel += run.corr.Flat() * (run.who == 0 ? gate.shiftShare : -gate.shiftShare);
                    ++nOn;
                }
            }
            if (nOn) {
                rel = rel * (1.0f / static_cast<float>(nOn));
                const float cap = set.maxShift * avgS;
                if (rel.Len() > cap)
                    rel = rel.Norm() * cap;
                const char* who = "nobody";
                if (wb.pose.canMove) {
                    Shift(wb, rel * -1.0f);
                    who = "B";
                } else if (wa.pose.canMove) {
                    Shift(wa, rel);
                    who = "A";
                } else {
                    rel = {};
                }
                std::snprintf(buf, sizeof(buf), "S507 contact: %d hand(s), body slide %.1f (%s); ", nOn, rel.Len(), who);
                r.summary += buf;
                for (const auto& run : *a_runs) {
                    if (!run.on)
                        continue;
                    W& X = run.who == 0 ? wa : wb;
                    W& Y = run.who == 0 ? wb : wa;
                    ContactHand(X, Y, run, run.who == 0 ? run.corr - rel : run.corr + rel, set);
                }
            } else {
                r.summary += "S507 contact: no hand active yet; ";
            }
        } else {
            Spacing("spacing");
        }

        // hands onto the partner's body where the animation put them (mapped for the real heights)
        if (set.hands && a_kind != Kind::Contact) {  // S507: contact scenes place their hands above
            Hands(wa, a_a, wb, a_b, set);
            Hands(wb, a_b, wa, a_a, set);
        }
        Emit(wa);
        Emit(wb);
        return r;
    }
}
