// Paired Align config - by Hedgeborn (Shin), merged into the Baka DLL in S507 (see PA_Solver.h).
#include "PA_Config.h"
#include "PA_Pairs.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <optional>
#include <unordered_map>
#include <nlohmann/json.hpp>

namespace logs = SKSE::log;

namespace PA::Config
{
    namespace
    {
        using json = nlohmann::json;
        Plugin                                  g_plugin;
        S::Settings                             g_solver;
        BodySet                                 g_bodies;
        std::unordered_map<std::string, Calib>  g_calib;

        const std::filesystem::path kDir{ kConfigDir };

        std::optional<json> Read(const char* a_file)
        {
            const auto p = kDir / a_file;
            std::ifstream f(p);
            if (!f) {
                logs::info("[PA] config: {} not found, defaults kept", p.string());
                return std::nullopt;
            }
            try {
                return json::parse(f, nullptr, true, true);
            } catch (const std::exception& e) {
                logs::error("[PA] config: {} unreadable ({}), defaults kept", p.string(), e.what());
                return std::nullopt;
            }
        }

        void ReadBody(const json& j, S::Body& b, S::V3& mouth)
        {
            auto arr = [&](const char* k, float* dst) {
                if (j.contains(k) && j[k].is_array())
                    for (int i = 0; i < (std::min)(static_cast<int>(j[k].size()), S::kLevels); ++i) dst[i] = j[k][i].get<float>();
            };
            arr("front", b.front);
            arr("frontPeak", b.frontPeak);
            arr("back", b.back);
            arr("side", b.side);
            b.upperArmR = j.value("upperArmR", b.upperArmR);
            b.foreArmR = j.value("foreArmR", b.foreArmR);
            b.neckR = j.value("neckR", b.neckR);
            b.headR = j.value("headR", b.headR);
            b.thighR = j.value("thighR", b.thighR);
            b.calfR = j.value("calfR", b.calfR);
            if (j.contains("mouth") && j["mouth"].size() == 3)
                mouth = { j["mouth"][0].get<float>(), j["mouth"][1].get<float>(), j["mouth"][2].get<float>() };
        }
    }

    void LoadSettings()
    {
        if (auto j = Read("settings.json")) {
            g_plugin.enabled = j->value("enabled", g_plugin.enabled);
            g_plugin.movePlayer = j->value("movePlayer", g_plugin.movePlayer);
            g_plugin.fadeIn = j->value("fadeIn", g_plugin.fadeIn);
            g_plugin.fadeOut = j->value("fadeOut", g_plugin.fadeOut);
            g_plugin.smoothing = std::clamp(j->value("smoothing", g_plugin.smoothing), 0.05f, 1.0f);
        g_plugin.smoothTime = std::clamp(j->value("smoothTime", g_plugin.smoothTime), 0.0f, 1.0f);
            g_plugin.verbose = j->value("verbose", g_plugin.verbose);
            auto& s = g_solver;
            s.spacing = j->value("spacing", s.spacing);
            s.kiss = j->value("kiss", s.kiss);
            s.hands = j->value("hands", s.hands);
            s.legs = j->value("legs", s.legs);
            s.maxShift = j->value("maxShift", s.maxShift);
            s.compress = j->value("compress", s.compress);
            s.touchClearance = j->value("touchClearance", s.touchClearance);
            s.kneeShare = j->value("kneeShare", s.kneeShare);
            s.kneeMax = j->value("kneeMax", s.kneeMax);
            s.shorterShare = j->value("shorterShare", s.shorterShare);
            s.lipGap = j->value("lipGap", s.lipGap);
            s.contactDist = j->value("contactDist", s.contactDist);
            s.palmGap = j->value("palmGap", s.palmGap);
            s.maxHandMove = j->value("maxHandMove", s.maxHandMove);
            s.maxPull = j->value("maxPull", s.maxPull);
            s.maxPullBackHug = j->value("maxPullBackHug", s.maxPullBackHug);
            s.holdContactDist = j->value("holdContactDist", s.holdContactDist);
            s.poseSlide = j->value("poseSlide", s.poseSlide);
            s.poseKnees = j->value("poseKnees", s.poseKnees);
            s.poseTiptoe = j->value("poseTiptoe", s.poseTiptoe);
            s.poseHead = j->value("poseHead", s.poseHead);
            s.poseArms = j->value("poseArms", s.poseArms);
            s.poseKneeShare = std::clamp(j->value("poseKneeShare", s.poseKneeShare), 0.0f, 1.0f);
            s.poseTiptoeShare = std::clamp(j->value("poseTiptoeShare", s.poseTiptoeShare), 0.0f, 1.0f);
            s.poseTiptoeMax = std::clamp(j->value("poseTiptoeMax", s.poseTiptoeMax), 0.0f, 6.0f);
            s.poseHeadMax = std::clamp(j->value("poseHeadMax", s.poseHeadMax), 0.0f, 45.0f);
            s.poseContactDist = std::clamp(j->value("poseContactDist", s.poseContactDist), 2.0f, 20.0f);
        }
        logs::info("[PA] S524 pose switches: slide {} knees {} tiptoe {} head {} arms {} (settings.json, read again on every game load)",
            g_solver.poseSlide, g_solver.poseKnees, g_solver.poseTiptoe, g_solver.poseHead, g_solver.poseArms);
    }

    void Load()
    {
        LoadSettings();
        if (auto j = Read("bodies.json")) {
            if (j->contains("male"))
                ReadBody((*j)["male"], g_bodies.male, g_bodies.mouthMale);
            if (j->contains("female"))
                ReadBody((*j)["female"], g_bodies.female, g_bodies.mouthFemale);
        }
        if (auto j = Read("calib.json")) {
            for (auto& [k, v] : j->items()) {
                Calib c;
                for (int i = 0; v.contains("torso") && i < (std::min)(static_cast<int>(v["torso"].size()), S::kLevels); ++i)
                    if (!v["torso"][i].is_null()) {
                        c.torso[i] = v["torso"][i].get<float>();
                        c.hasTorso[i] = true;
                    }
                for (int i = 0; i < 2 && v.contains("palm"); ++i)
                    if (!v["palm"][i].is_null()) {
                        c.palm[i] = v["palm"][i].get<float>();
                        c.hasPalm[i] = true;
                    }
                std::string key = k;
                std::ranges::transform(key, key.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
                g_calib[key] = c;
            }
        }
        logs::info("[PA] config: alignment {}, move player {}, {} calibrated clips", g_plugin.enabled ? "on" : "OFF",
            g_plugin.movePlayer, g_calib.size());
    }

    const Plugin&      Get() { return g_plugin; }
    const S::Settings& Solver() { return g_solver; }
    const BodySet&     Bodies() { return g_bodies; }
    const Calib*       CalibFor(std::string_view a_lowerClip)
    {
        auto it = g_calib.find(std::string(a_lowerClip));
        return it == g_calib.end() ? nullptr : &it->second;
    }
}
