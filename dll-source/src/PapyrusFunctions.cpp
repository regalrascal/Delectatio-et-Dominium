#include "PapyrusFunctions.h"
#include "DeDPanelClient.h"
#include "HitEventSink.h"

#include <cctype>
#include <fstream>
#include <unordered_map>

static constexpr const char* kScriptName     = "SNBakaUI";
static constexpr const char* kOffsetsIniPath = "Data/SKSE/Plugins/SNBaka_Offsets.ini";

namespace {
    std::unordered_map<std::string, float> g_offsets;
    bool                                   g_offsetsLoaded = false;

    std::string ToLower(std::string s) {
        for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    std::string Trim(const std::string& s) {
        const auto first = s.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) return "";
        const auto last = s.find_last_not_of(" \t\r\n");
        return s.substr(first, last - first + 1);
    }

    // Parses "key.axis = value" lines from SNBaka_Offsets.ini into a flat lowercase map.
    // Not a real [section] ini -- just flat key=value pairs, '#'/';' comments, blank lines skipped.
    void LoadOffsets() {
        g_offsets.clear();
        std::ifstream file(kOffsetsIniPath);
        if (!file.is_open()) {
            SKSE::log::warn("LoadOffsets: could not open '{}' -- all GetOffset calls will use their passed-in default.", kOffsetsIniPath);
            g_offsetsLoaded = true;
            return;
        }
        std::string line;
        int count = 0;
        while (std::getline(file, line)) {
            const std::string trimmed = Trim(line);
            if (trimmed.empty() || trimmed[0] == '#' || trimmed[0] == ';') continue;
            const auto eq = trimmed.find('=');
            if (eq == std::string::npos) continue;
            const std::string key = ToLower(Trim(trimmed.substr(0, eq)));
            const std::string val = Trim(trimmed.substr(eq + 1));
            if (key.empty() || val.empty()) continue;
            try {
                g_offsets[key] = std::stof(val);
                ++count;
            } catch (...) {
                SKSE::log::warn("LoadOffsets: bad float value for key '{}': '{}'", key, val);
            }
        }
        g_offsetsLoaded = true;
        SKSE::log::info("LoadOffsets: loaded {} offset entries from '{}'.", count, kOffsetsIniPath);
    }
}

static bool SNBakaUI_IsAvailable(RE::StaticFunctionTag*) {
    const bool result = DeDPanelClient::IsAvailable();
    if (!result)
        SKSE::log::warn("IsAvailable() = false - view invalid, will try to recover.");
    return result;
}

static void SNBakaUI_ShowInteractMenu(RE::StaticFunctionTag*,
                                      RE::Actor* akCaster, RE::Actor* akTarget) {
    DeDPanelClient::ShowInteractMenu(akCaster, akTarget);
}

static RE::Actor* SNBakaUI_GetInteractTarget(RE::StaticFunctionTag*) {
    return DeDPanelClient::GetInteractTarget();
}

static void SNBakaUI_SetNoCollision(RE::StaticFunctionTag*, RE::Actor* akActor, bool abDisable) {
    DeDPanelClient::SetActorCollision(akActor, abDisable);
}

static bool SNBakaUI_IsCraftingTemptation(RE::StaticFunctionTag*, RE::TESObjectREFR* akFurniture) {
    return DeDPanelClient::IsAlchemyOrEnchantingFurniture(akFurniture);
}

// S460: the actors at an alchemy lab or enchanting table within 1500 units of akPlayer, in akPlayer's cell, alive, enabled,
// adult; akPlayer included when crafting. One call replaces get_nearby_furniture_actors' per-actor Papyrus walk. At most 32.
static std::vector<RE::Actor*> SNBakaUI_CraftingTemptationActors(RE::StaticFunctionTag*, RE::Actor* akPlayer) {
    std::vector<RE::Actor*> out;
    auto* cell = akPlayer ? akPlayer->GetParentCell() : nullptr;
    if (!cell) return out;
    const auto here = akPlayer->GetPosition();
    auto consider = [&](RE::Actor* a) {
        if (!a || a->GetParentCell() != cell || a->IsDead() || a->IsChild() || a->IsDisabled()) return;
        if (a->GetPosition().GetDistance(here) >= 1500.0f) return;
        auto furn = a->GetOccupiedFurniture().get();
        if (furn && DeDPanelClient::IsAlchemyOrEnchantingFurniture(furn.get())) out.push_back(a);
    };
    consider(akPlayer);
    if (auto* pl = RE::ProcessLists::GetSingleton()) {
        for (auto& h : pl->highActorHandles) {
            auto ptr = h.get();
            if (ptr.get() != akPlayer) consider(ptr.get());
            if (out.size() >= 32) break;
        }
    }
    return out;
}

static void SNBakaUI_ShowSexSpankMenu(RE::StaticFunctionTag*,
                                      RE::BSFixedString json) {
    SKSE::log::info("ShowSexSpankMenu native called.");
    DeDPanelClient::ShowSexSpankMenu(json.c_str() ? json.c_str() : "{}");
}

static void SNBakaUI_ShowEncounterMenu(RE::StaticFunctionTag*,
                                       RE::Actor* akAggressor, RE::Actor* akVictim) {
    DeDPanelClient::ShowEncounterMenu(akAggressor, akVictim);
}

static void SNBakaUI_ShowDownedMenu(RE::StaticFunctionTag*,
                                    RE::Actor* akCaster, RE::Actor* akVictim) {
    DeDPanelClient::ShowDownedMenu(akCaster, akVictim);
}

// S472: Papyrus says whether the next downed menu's victim is tied (SNBaka.Tied), before ShowDownedMenu.
static void SNBakaUI_SetDownedTied(RE::StaticFunctionTag*, bool abTied) {
    DeDPanelClient::s_downedTied = abTied;
    SKSE::log::info("[SNBaka][PANEL] S472 downed menu: victim tied = {}", abTied);
}

static void SNBakaUI_ShowMidCombatMenu(RE::StaticFunctionTag*,
                                    RE::Actor* akCaster, RE::Actor* akTarget) {
    DeDPanelClient::ShowMidCombatMenu(akCaster, akTarget);
}

static float SNBakaUI_GetOffset(RE::StaticFunctionTag*,
                                RE::BSFixedString asKey, RE::BSFixedString asAxis, float afDefault) {
    if (!g_offsetsLoaded) LoadOffsets();
    const std::string key  = ToLower(asKey.c_str()  ? asKey.c_str()  : "");
    const std::string axis = ToLower(asAxis.c_str() ? asAxis.c_str() : "");
    const auto it = g_offsets.find(key + "." + axis);
    return it != g_offsets.end() ? it->second : afDefault;
}

static void SNBakaUI_ReloadOffsets(RE::StaticFunctionTag*) {
    LoadOffsets();
}

static RE::Actor* SNBakaUI_GetLastHitAggressor(RE::StaticFunctionTag*, RE::Actor* akTarget) {
    return HitEventSink::GetLastAggressor(akTarget);
}

static void SNBakaUI_SetGetUpCharge(RE::StaticFunctionTag*, float afPct) {
    DeDPanelClient::SetGetUpCharge(afPct);
}

// REV-147 Feature B: push the ambient mode-button ON/OFF highlight state to the open
// SNBaka_Menu footer (Papyrus -> bridge -> JS payload; Papyrus owns the flags).
static void SNBakaUI_SetModeStates(RE::StaticFunctionTag*, bool abMephala, bool abMolagBal) {
    DeDPanelClient::SetModeStates(abMephala, abMolagBal);
}

// REV-72: SlaveTats set-picker entry point (SNSlaveTats_Menu view, modal).
static void SNBakaUI_ShowSlaveTatsMenu(RE::StaticFunctionTag*, RE::BSFixedString json) {
    DeDPanelClient::ShowSlaveTatsMenu(json.c_str() ? json.c_str() : "{}");
}

// REV-92: Execute-gate accept/decline popup entry point (SNBaka_ExecuteConfirm view, modal).
static void SNBakaUI_ShowExecuteConfirm(RE::StaticFunctionTag*,
                                        RE::Actor* akInitiator, RE::Actor* akTarget) {
    DeDPanelClient::ShowExecuteConfirm(akInitiator, akTarget);
}

// S418: the spank ring (hold the spank key in a scene).
static bool SNBakaUI_ShowSpankRing(RE::StaticFunctionTag*, RE::BSFixedString json) {
    return DeDPanelClient::ShowSpankRing(json.c_str() ? json.c_str() : "{}");
}
static void SNBakaUI_SpankRingRelease(RE::StaticFunctionTag*) {
    DeDPanelClient::SpankRingRelease();
}
static bool SNBakaUI_IsSpankRingOpen(RE::StaticFunctionTag*) {
    return DeDPanelClient::IsSpankRingOpen();
}
// S474: the DeD menu during a scene (menu key tap, DeD power), on a scene partner, Baka's claim skipped.
static bool SNBakaUI_OpenPanelInScene(RE::StaticFunctionTag*, RE::Actor* akTarget) {
    return DeDPanelClient::OpenPanelInScene(akTarget);
}

bool PapyrusFunctions::Register(RE::BSScript::IVirtualMachine* vm) {
    RegisterSlaveTatsNatives(vm);
    vm->RegisterFunction("IsAvailable",       kScriptName, SNBakaUI_IsAvailable);
    vm->RegisterFunction("ShowInteractMenu",  kScriptName, SNBakaUI_ShowInteractMenu);
    vm->RegisterFunction("ShowSexSpankMenu",  kScriptName, SNBakaUI_ShowSexSpankMenu);
    vm->RegisterFunction("GetInteractTarget",   kScriptName, SNBakaUI_GetInteractTarget);
    vm->RegisterFunction("SetNoCollision",      kScriptName, SNBakaUI_SetNoCollision);
    vm->RegisterFunction("IsCraftingTemptation", kScriptName, SNBakaUI_IsCraftingTemptation);
    vm->RegisterFunction("CraftingTemptationActors", kScriptName, SNBakaUI_CraftingTemptationActors);   // S460
    vm->RegisterFunction("ShowEncounterMenu",   kScriptName, SNBakaUI_ShowEncounterMenu);
    vm->RegisterFunction("ShowDownedMenu",      kScriptName, SNBakaUI_ShowDownedMenu);
    vm->RegisterFunction("SetDownedTied",       kScriptName, SNBakaUI_SetDownedTied);   // S472
    vm->RegisterFunction("ShowMidCombatMenu",   kScriptName, SNBakaUI_ShowMidCombatMenu);
    vm->RegisterFunction("GetOffset",           kScriptName, SNBakaUI_GetOffset);
    vm->RegisterFunction("ReloadOffsets",       kScriptName, SNBakaUI_ReloadOffsets);
    vm->RegisterFunction("GetLastHitAggressor", kScriptName, SNBakaUI_GetLastHitAggressor);
    vm->RegisterFunction("SetGetUpCharge",      kScriptName, SNBakaUI_SetGetUpCharge);
    vm->RegisterFunction("SetModeStates",       kScriptName, SNBakaUI_SetModeStates);
    vm->RegisterFunction("ShowSlaveTatsMenu",   kScriptName, SNBakaUI_ShowSlaveTatsMenu);
    vm->RegisterFunction("ShowExecuteConfirm",  kScriptName, SNBakaUI_ShowExecuteConfirm);
    vm->RegisterFunction("ShowSpankRing",       kScriptName, SNBakaUI_ShowSpankRing);
    vm->RegisterFunction("SpankRingRelease",    kScriptName, SNBakaUI_SpankRingRelease);
    vm->RegisterFunction("IsSpankRingOpen",     kScriptName, SNBakaUI_IsSpankRingOpen);
    vm->RegisterFunction("OpenPanelInScene",    kScriptName, SNBakaUI_OpenPanelInScene);   // S474
    SKSE::log::info("Papyrus functions registered.");
    return true;
}
