#pragma once
// Paired Align pairs - by Hedgeborn (Shin), merged into the Baka DLL in S507 (see PA_Solver.h).
// S507: a pair of kind "contact" also carries a gate and a list of contacts.
#include "PA_Solver.h"

#include <string>
#include <string_view>
#include <vector>

namespace PA
{
    // S507: one contact of a "contact" pair.
    struct ContactDef
    {
        int    who{ 0 };     // 0 = the "a" clip's actor touches, 1 = the "b" clip's actor
        int    hand{ 3 };    // 0 L, 1 R, 2 both, 3 auto (the hand that comes nearer during the first half second)
        int    target{ -1 }; // S::T, or -1 with a group
        int    group{ 0 };   // 0 none, 1 breasts (each hand its own side), 2 butt
        S::V3  offset{};     // partner frame at height 1.0: fwd, outward side, up
        int    mode{ 0 };    // 0 hold (the stroke's centre onto the target), 1 strike (the closest approach onto it)
        float  maxMove{ 45.0f };
        float  from{ 0.0f }, to{ 0.0f };  // seconds since the pair started; to <= 0 = to the end
        std::string label;  // for the log
    };

    struct PairDef
    {
        std::string scene;
        std::string a;     // initiator clip (DeD akA1)
        std::string b;     // target clip (DeD akA2)
        float       rot{}; // target facing minus initiator facing, degrees
        std::string kind;  // kiss / fronthug / backhug / hold / contact (S507) / shared (S524); empty = not aligned (size fix only)
        S::ContactGate          gate;      // S507
        std::vector<ContactDef> contacts;  // S507
    };

    // Loaded once from Data/SKSE/Plugins/SNBaka_PairedAlign/pairs.json.
    bool Load();

    // Lower-cased clip name -> true if any pair uses it.
    bool IsKnownClip(std::string_view a_lowerClip);

    // The pair two clips form, if any (either order). Sets a_firstIsA when a_clip1 plays the initiator role.
    const PairDef* Find(std::string_view a_lowerClip1, std::string_view a_lowerClip2, bool& a_firstIsA);

    std::string Lower(std::string_view a_s);

    // S507: the config folder (his was CSPairedAlign/; ours is separate so both can sit side by side).
    inline constexpr const char* kConfigDir = "Data/SKSE/Plugins/SNBaka_PairedAlign";
}
