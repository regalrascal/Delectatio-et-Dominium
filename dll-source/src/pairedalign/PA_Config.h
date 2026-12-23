#pragma once
// Paired Align config - by Hedgeborn (Shin), merged into the Baka DLL in S507 (see PA_Solver.h).
#include "PA_Solver.h"

#include <array>
#include <string_view>

namespace PA::Config
{
    struct Plugin
    {
        bool  enabled{ true };       // alignment on/off (the DeD size fix is always on)
        bool  movePlayer{ false };   // false: the NPC partner takes the spacing shift, the player is only posed
        float fadeIn{ 0.5f };        // seconds
        float fadeOut{ 0.35f };
        float smoothing{ 0.35f };    // legacy (0.3.0), unused since 0.3.1
        float smoothTime{ 0.12f };   // seconds: time constant for easing the shift and joint corrections (0.3.1)
        bool  verbose{ false };
    };

    struct BodySet
    {
        S::Body male, female;
        S::V3   mouthMale{ 0.0f, 10.45f, -0.8f }, mouthFemale{ 0.0f, 9.7f, -1.1f };  // in the head node's space
    };

    struct Calib
    {
        std::array<float, 6> torso{};
        std::array<bool, 6>  hasTorso{};
        std::array<float, 2> palm{};
        std::array<bool, 2>  hasPalm{};
    };

    // Data/SKSE/Plugins/SNBaka_PairedAlign/{settings,bodies,calib}.json (S507: own folder); missing files keep the defaults.
    void Load();
    void LoadSettings();  // S524: settings.json alone, again on every game load

    const Plugin&     Get();
    const S::Settings& Solver();
    const BodySet&    Bodies();
    const Calib*      CalibFor(std::string_view a_lowerClip);
}
