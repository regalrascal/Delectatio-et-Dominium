#pragma once
// Paired Align - merged into the Baka DLL (S507) from "CS - Paired Align 0.3.1" by Hedgeborn (Shin), who gave the
// source freely ("Feel free to use, change or merge any of this into DeD"). Original: User created add-ons/
// "Paired Align for DeD 0.3.1 - source.zip". The S507 additions are marked; everything else is his design.
//
// Solver: pure math, no game types, so the same code can run in the plugin and in an offline harness.
//
// Input: both actors' ANIMATED pose (joint world positions, + mouth point) for one frame, their scale, facing and
// body surface model. Output per actor: a world shift for the skeleton's "NPC" node and, per joint, a world-space
// rotation C so that the joint's new world rotation = C * (its animated world rotation). Joints are applied
// parent-first; a joint with C = identity but listed keeps its animated world orientation (feet, hands).
#include <array>
#include <cmath>
#include <string>
#include <vector>

namespace PA::S
{
    struct V3
    {
        float x{}, y{}, z{};
        V3 operator+(const V3& o) const { return { x + o.x, y + o.y, z + o.z }; }
        V3 operator-(const V3& o) const { return { x - o.x, y - o.y, z - o.z }; }
        V3 operator*(float s) const { return { x * s, y * s, z * s }; }
        V3& operator+=(const V3& o)
        {
            x += o.x, y += o.y, z += o.z;
            return *this;
        }
        float Dot(const V3& o) const { return x * o.x + y * o.y + z * o.z; }
        V3    Cross(const V3& o) const { return { y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x }; }
        float Len() const { return std::sqrt(Dot(*this)); }
        V3    Norm() const
        {
            const float l = Len();
            return l > 1e-6f ? *this * (1.0f / l) : V3{};
        }
        V3 Flat() const { return { x, y, 0.0f }; }
    };

    struct M3
    {
        float m[3][3]{ { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
        static M3 I() { return {}; }
        M3        operator*(const M3& o) const
        {
            M3 r;
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j)
                    r.m[i][j] = m[i][0] * o.m[0][j] + m[i][1] * o.m[1][j] + m[i][2] * o.m[2][j];
            return r;
        }
        V3 operator*(const V3& v) const
        {
            return { m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z, m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z,
                m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z };
        }
        M3 T() const
        {
            M3 r;
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j)
                    r.m[i][j] = m[j][i];
            return r;
        }
    };

    M3    AxisAngle(V3 a_axis, float a_rad);
    M3    Arc(V3 a_from, V3 a_to);  // shortest rotation taking direction a_from to a_to
    float Angle(const M3& a_r);     // rotation angle of a rotation matrix, radians
    M3    Scaled(const M3& a_r, float a_t);  // the same rotation with its angle times a_t (0..1)

    enum J : int
    {
        Pelvis,
        Spine,
        Spine1,
        Spine2,
        Neck,
        Head,
        LUpper,
        LFore,
        LHand,
        LFinger,
        RUpper,
        RFore,
        RHand,
        RFinger,
        LThigh,
        LCalf,
        LFoot,
        RThigh,
        RCalf,
        RFoot,
        LToe,  // S524: the tiptoe pivot (appended: the order above keeps its meaning, ascending = parent-first)
        RToe,
        kJoints
    };
    extern const char* const kNodeNames[kJoints];  // Skyrim skeleton node names
    extern const int         kParent[kJoints];     // nearest tracked ancestor, -1 = none (moves only with the shift)

    // S507: contact targets on the partner's body, read from the real skeleton bones where they exist
    // (XPMSSE / 3BA), else placed from the body model.
    enum T : int
    {
        BreastL,
        BreastR,
        Groin,
        ButtL,
        ButtR,
        Belly,
        kTargets
    };
    extern const char* const kTargetNames[kTargets];  // json names: breastL, breastR, groin, buttL, buttR, belly

    struct Pose
    {
        std::array<V3, kJoints>   p{};
        std::array<bool, kJoints> has{};
        V3                        mouth{};  // world
        bool                      hasMouth{};
        V3                        root{};   // 3D root world position
        float                     scale{ 1.0f };
        float                     size{ 0.0f };  // S524 (kind "shared"): drawn size incl. the RaceMenu height slider (NPC node); 0 = scale
        float                     lift{ 0.0f };  // S524 (kind "shared"): how far heels lift the body off the root, world units
        V3                        fwd{ 0, 1, 0 };  // facing, horizontal unit
        bool                      canMove{ true };  // false: never shifted (the player by default)
        // per-clip calibration from the real bodies at equal heights (his tools/pair_align.py + calibrate.py):
        // torso thickness toward the partner at pelvis/spine/spine1/spine2 (scale 1), and each palm's signed
        // distance to the partner's skin as animated (L, R)
        std::array<float, 6> calTorso{};
        std::array<bool, 6>  hasCalTorso{};
        std::array<float, 2> calPalm{};
        std::array<bool, 2>  hasCalPalm{};
        // S507: contact targets (world) and whether each came from a real bone (true) or the body model (false)
        std::array<V3, kTargets>   t{};
        std::array<bool, kTargets> hasT{};
        std::array<bool, kTargets> tBone{};
    };

    constexpr int kLevels = 6;

    // Skin distance from the bone, measured on the real bind-pose bodies (his tools/body_radii.py), at scale 1.
    struct Body
    {
        // levels 0..5 = pelvis, spine, spine1, spine2, neck, head (a short partner's head meets a tall one's chest)
        float front[kLevels]{ 7.0f, 12.0f, 12.3f, 13.9f, 7.0f, 10.4f };  // midline front
        float frontPeak[kLevels]{ 7.0f, 12.0f, 12.3f, 14.0f, 7.0f, 10.4f };  // incl. breasts
        float back[kLevels]{ 9.6f, 4.0f, 2.5f, 2.5f, 6.0f, 8.0f };
        float side[kLevels]{ 11.7f, 10.6f, 11.5f, 14.0f, 18.0f, 7.5f };  // level 4 = shoulders (the neck bone sits at their height)
        float upperArmR{ 3.5f }, foreArmR{ 2.6f }, neckR{ 3.0f }, headR{ 4.5f };
        float thighR{ 5.6f }, calfR{ 3.8f };
    };

    // S507: body-model stand-ins for the contact targets when a bone is missing (fills a_p.t where !hasT).
    void FallbackTargets(Pose& a_p, const Body& a_body);

    enum class Kind
    {
        None,
        Kiss,
        FrontHug,
        BackHug,
        Hold,
        Contact,  // S507: hands onto named targets (gropes, fondles, spanks)
        Shared    // S524: both clips authored in one frame: keep the authored contacts at the actors' real heights
    };
    Kind KindFromString(const std::string& a_s);

    struct Settings
    {
        bool  spacing{ true }, kiss{ true }, hands{ true }, legs{ true };
        float maxShift{ 30.0f };      // per axis cap, units
        float compress{ 0.5f };       // share of breast projection that compresses in a front contact (0..1)
        float touchClearance{ 0.0f }; // torso surface gap kept in touching scenes (negative = press in)
        float kneeShare{ 0.3f };      // share of a kiss height gap the taller actor takes with bent knees
        float kneeMax{ 11.0f };        // at scale 1
        float shorterShare{ 0.3f };  // share of the remaining kiss gap the shorter actor's neck/spine closes
        float lipGap{ 0.3f };
        float contactDist{ 5.0f };    // a hand this close (surface, at reference height) is a contact
        float holdContactDist{ 7.5f }; // the same for the arm hold (fingers wrap the arm: the palm sits further out)
        float maxPull{ 8.0f };        // the most two bodies are ever pulled together (pushing apart is not capped this way)
        float maxPullBackHug{ 2.5f }; // back hugs: the body model over-reads the gap there (validated on the real meshes)
        float palmGap{ 1.1f };        // palm centre to skin
        float maxHandMove{ 36.0f };   // a correction bigger than this is not trusted
        // S524 (kind "shared" only): each body part can be switched off on its own
        bool  poseSlide{ true }, poseKnees{ true }, poseTiptoe{ true }, poseHead{ true }, poseArms{ true };
        float poseKneeShare{ 0.5f };     // share of the height gap the taller actor takes with bent knees
        float poseTiptoeShare{ 0.35f };  // share the shorter actor takes on the toes
        float poseTiptoeMax{ 4.0f };     // heel lift, units at scale 1
        float poseHeadMax{ 25.0f };      // degrees, neck + head
        float poseContactDist{ 12.0f };   // authored palm-to-skin distance that still counts as a touch
    };

    // S507: how a contact pair is gated and spaced (from pairs.json).
    struct ContactGate
    {
        int   facing{ 0 };       // 0 any, 1 face to face, 2 same facing
        float maxDist{ 90.0f };  // pelvis to pelvis, flat, at height 1.0
        bool  noOverlap{ false };  // run his torso spacing in "never overlap" mode (the arm hold's rule)
        float shiftShare{ 0.4f };  // share of the horizontal miss taken by sliding a body (capped by maxShift)
        // S524 (kind "shared"): where b stands in a's frame as authored: x right, y ahead, z up; facing minus a's, degrees
        V3    rel{};
        float relRot{ 0.0f };
        float maxErr{ 28.0f };  // a placement further off than this is left alone (being moved, or a failed setup)
    };

    // S507: one hand on one target for this frame. corr = the smoothed correction (world) from the hook layer:
    // where the palm must go relative to its animated place.
    struct ContactRun
    {
        int   who{};     // 0 = a moves its hand, 1 = b
        int   side{};    // 0 = left hand, 1 = right hand
        int   target{};  // T
        V3    corr{};
        float maxMove{ 45.0f };
        bool  on{};      // false: not active this frame (outside its window, or the hand not chosen yet)
    };

    // S507: the raw miss of one hand to its target in the animated pose (world vector palm -> target, incl. the
    // offset given in the partner's frame: fwd, outward side, up; scaled to the partner). Resolves a group target
    // (a_group 1 = breasts, 2 = butt) to the side nearer this hand. Returns false when a piece is missing.
    bool ContactMiss(const Pose& a_x, int a_side, const Pose& a_y, int a_target, int a_group, const V3& a_offset,
        V3& a_miss, int& a_resolved);
    V3 PalmOf(const Pose& a_p, int a_side);

    struct JointRot
    {
        int idx;
        M3  c;
    };
    struct ActorOut
    {
        V3                    shift{};
        std::vector<JointRot> rots;  // parent-first
        std::vector<std::string> notes;
    };
    struct Result
    {
        ActorOut a, b;
        std::string summary;
    };

    // a/b: initiator/target as the scene names them (any order works, roles come from geometry).
    // S507: a_gate / a_runs are used by Kind::Contact only (may be null otherwise).
    Result Solve(const Pose& a_a, const Pose& a_b, const Body& a_bodyA, const Body& a_bodyB, Kind a_kind, const Settings& a_set,
        const ContactGate* a_gate = nullptr, const std::vector<ContactRun>* a_runs = nullptr);
}
