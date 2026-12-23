// Paired Align pairs - by Hedgeborn (Shin), merged into the Baka DLL in S507 (see PA_Solver.h).
// S507: the "contact" kind's gate and contacts; the config folder is SNBaka_PairedAlign.
#include "PA_Pairs.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <unordered_map>

#include <nlohmann/json.hpp>

namespace PA
{
    namespace
    {
        std::vector<PairDef>                  g_pairs;
        std::unordered_map<std::string, bool> g_known;

        // S507
        void ReadContacts(const nlohmann::json& p, PairDef& d)
        {
            if (p.contains("gate") && p["gate"].is_object()) {
                const auto& g = p["gate"];
                const std::string f = Lower(g.value("facing", std::string("any")));
                d.gate.facing = f == "face" ? 1 : (f == "same" ? 2 : 0);
                d.gate.maxDist = g.value("maxDist", d.gate.maxDist);
                d.gate.noOverlap = g.value("noOverlap", d.gate.noOverlap);
                d.gate.shiftShare = std::clamp(g.value("shiftShare", d.gate.shiftShare), 0.0f, 1.0f);
                if (g.contains("rel") && g["rel"].is_array() && g["rel"].size() == 3)  // S524
                    d.gate.rel = { g["rel"][0].get<float>(), g["rel"][1].get<float>(), 0.0f }, d.gate.relRot = g["rel"][2].get<float>();
                d.gate.maxErr = g.value("maxErr", d.gate.maxErr);
            }
            if (!p.contains("contacts") || !p["contacts"].is_array())
                return;
            for (const auto& c : p["contacts"]) {
                ContactDef cd;
                cd.who = Lower(c.value("who", std::string("a"))) == "b" ? 1 : 0;
                const std::string h = Lower(c.value("hand", std::string("auto")));
                cd.hand = h == "l" ? 0 : (h == "r" ? 1 : (h == "both" ? 2 : 3));
                const std::string t = c.value("target", std::string());
                const std::string tl = Lower(t);
                if (tl == "breasts")
                    cd.group = 1;
                else if (tl == "butt")
                    cd.group = 2;
                else
                    for (int i = 0; i < S::kTargets; ++i)
                        if (tl == Lower(S::kTargetNames[i]))
                            cd.target = i;
                if (cd.group == 0 && cd.target < 0) {
                    SKSE::log::warn("[PA] pairs.json: {} / {}: unknown contact target '{}', skipped", d.a, d.b, t);
                    continue;
                }
                if (c.contains("offset") && c["offset"].is_array() && c["offset"].size() == 3)
                    cd.offset = { c["offset"][0].get<float>(), c["offset"][1].get<float>(), c["offset"][2].get<float>() };
                cd.mode = Lower(c.value("mode", std::string("hold"))) == "strike" ? 1 : 0;
                cd.maxMove = c.value("maxMove", cd.maxMove);
                cd.from = c.value("from", cd.from);
                cd.to = c.value("to", cd.to);
                cd.label = t;
                d.contacts.push_back(std::move(cd));
            }
        }
    }

    std::string Lower(std::string_view a_s)
    {
        std::string out(a_s);
        std::ranges::transform(out, out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return out;
    }

    bool Load()
    {
        const std::filesystem::path path = std::filesystem::path(kConfigDir) / "pairs.json";
        std::ifstream               in(path);
        if (!in) {
            SKSE::log::error("[PA] pairs.json not found at {}", path.string());
            return false;
        }
        try {
            const auto j = nlohmann::json::parse(in, nullptr, true, true);
            for (const auto& p : j.at("pairs")) {
                PairDef d;
                d.scene = p.value("scene", "");
                d.a = Lower(p.at("a").get<std::string>());
                d.b = Lower(p.at("b").get<std::string>());
                d.rot = p.value("rot", 0.0f);
                d.kind = p.value("kind", "");
                ReadContacts(p, d);
                g_known[d.a] = true;
                g_known[d.b] = true;
                g_pairs.push_back(std::move(d));
            }
        } catch (const std::exception& e) {
            SKSE::log::error("[PA] pairs.json: {}", e.what());
            return false;
        }
        std::size_t nc = 0;
        for (const auto& p : g_pairs)
            nc += p.contacts.empty() ? 0 : 1;
        SKSE::log::info("[PA] loaded {} clip pairs ({} clips, {} contact pairs)", g_pairs.size(), g_known.size(), nc);
        return true;
    }

    bool IsKnownClip(std::string_view a_lowerClip)
    {
        return g_known.contains(std::string(a_lowerClip));
    }

    const PairDef* Find(std::string_view a_c1, std::string_view a_c2, bool& a_firstIsA)
    {
        for (const auto& p : g_pairs) {
            if (p.a == a_c1 && p.b == a_c2) {
                a_firstIsA = true;
                return &p;
            }
            if (p.b == a_c1 && p.a == a_c2) {
                a_firstIsA = false;
                return &p;
            }
        }
        return nullptr;
    }
}
