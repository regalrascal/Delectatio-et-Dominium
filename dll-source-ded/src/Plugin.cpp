#include "PCH.h"
#include "SmallTalk.h"   // S538
#include "Belly.h"       // S545
#include "ServiceState.h"
#include "Scheduler.h"
#include "EventPump.h"
#include "ActorContextStore.h"
#include "DDGuard.h"
#include "ModuleRegistry.h"
#include "UIHost.h"
#include "PanelFlags.h"
#include "PanelHost.h"
#include "MySettings.h"     // S519f
#include "Preview.h"
#include "Downed.h"
#include "Struggle.h"
#include "Registry.h"
#include "ModuleBridge.h"   // S457 L4
#include "Director.h"       // S457 Director Mode
#include "Dominance.h"      // S478
#include "Choice.h"         // S491
#include "BodyChart.h"      // S520 body charts

#include <atomic>
#include <filesystem>
#include <functional>

#include <spdlog/sinks/basic_file_sink.h>
#include <RE/B/BSInputDeviceManager.h>
#include <RE/I/InputEvent.h>

namespace DeD
{
	bool RegisterPapyrusFunctions(RE::BSScript::IVirtualMachine* a_vm);

	// S409 (user reports: "Decorator 'get_ded_encounter_role' not found [action='Untie' rule=0 ...]"): the downed actions'
	// eligibility rule asks for this decorator, and only Baka's quest script registered it - never without
	// SkyrimNet_BakaIntegration.esp, and 6-7 s after a load with it; a Papyrus decorator also answers empty until
	// SkyrimNet has warmed up its cache for a new NPC. Registered here at data load it exists before any game, answers
	// at once and needs no esp. SkyrimNet calls it from its own threads: GetEncounterRole only takes Downed's lock.
	std::atomic_bool g_roleDecorator{ false };   // DeDService.IsRoleDecoratorNative

	void RegisterRoleDecorator(HMODULE a_skyrimNet, int a_version)
	{
		using Fn = bool (*)(const char*, const char*, std::function<std::string(RE::Actor*)>);
		const auto reg = a_version >= 5 ? reinterpret_cast<Fn>(GetProcAddress(a_skyrimNet, "PublicRegisterDecorator")) : nullptr;
		const bool ok = reg && reg("get_ded_encounter_role",
			"DeD Defeat: the actor's role in a running party defeat (victor, party, third), or empty when they have none",
			[](RE::Actor* a) -> std::string {
				static std::atomic_bool said{ false };
				const std::string role = a ? Downed::GetSingleton().GetEncounterRole(a->GetFormID()) : std::string{};
				if (!said.exchange(true))
					SKSE::log::info("[DeDService] decorator get_ded_encounter_role: first answer '{}' for {:08X} (S409).", role, a ? a->GetFormID() : 0);
				return role;
			});
		g_roleDecorator = ok;
		SKSE::log::info("[DeDService] decorator get_ded_encounter_role {} (S409).",
			ok ? "registered natively" : (reg ? "REFUSED by SkyrimNet - Baka's script registers it" : "not possible with this SkyrimNet - Baka's script registers it"));
	}

	// S451: who with whom for Baka's downed actions - one decorator per lane, on the actor who would act: "" while that
	// actor may do it to someone, "refused" when DeD Defeat's settings allow them no one (the action is then not offered).
	// The target is not known to an eligibility rule; Baka's entry checks the pair itself (DeDService.DefeatPairAllowed).
	std::atomic_bool g_pairDecorators{ false };   // DeDService.IsPairDecoratorNative

	void RegisterPairDecorators(HMODULE a_skyrimNet, int a_version)
	{
		using Fn = bool (*)(const char*, const char*, std::function<std::string(RE::Actor*)>);
		const auto reg = a_version >= 5 ? reinterpret_cast<Fn>(GetProcAddress(a_skyrimNet, "PublicRegisterDecorator")) : nullptr;
		bool ok = reg != nullptr;
		for (const char* lane : { "sex", "harass", "tie", "trade" }) {
			if (!reg) break;
			const std::string name = std::string("get_ded_pair_") + lane;
			const std::string l = lane;
			ok = reg(name.c_str(), "DeD Defeat who with whom: empty while the actor may do this to someone, refused when not",
				[l](RE::Actor* a) -> std::string { return Downed::GetSingleton().LaneOpen(a, l) ? std::string{} : std::string("refused"); }) && ok;
		}
		g_pairDecorators = ok;
		SKSE::log::info("[DeDService] decorators get_ded_pair_sex / _harass / _tie / _trade {} (S451).",
			ok ? "registered natively" : (reg ? "REFUSED by SkyrimNet - Baka's script registers them" : "not possible with this SkyrimNet - Baka's script registers them"));
	}
}

// ---------------------------------------------------------------------------
// Scheduler drive: input-event sink as the main-thread frame callback (the
// dll-source-gs proven pattern). The device manager pumps this sink per
// frame (quiet frames arrive with an empty event list), which gives the
// scheduler a zero-thread, zero-hook frame drive; Drive() self-throttles to
// one evaluation pass per second. Input is untouched (always kContinue).
// ---------------------------------------------------------------------------
class ServiceDriveSink : public RE::BSTEventSink<RE::InputEvent*> {
public:
    static ServiceDriveSink* GetSingleton() {
        static ServiceDriveSink instance;
        return &instance;
    }

    RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events,
                                          RE::BSTEventSource<RE::InputEvent*>*) override {
        DeD::Struggle::OnFrame(a_events);   // S453: the button mash (reads, never consumes, input)
        DeD::Scheduler::GetSingleton().Drive();
        return RE::BSEventNotifyControl::kContinue;
    }
};

// ---------------------------------------------------------------------------
// REV-187 -- DDNG stale-strip guard sink (spec of record:
// docs/specs/ddng-force-strip-after-redress-guard.md v1.2, Component 4).
// TESEquipEvent dispatches synchronously inside the engine equip path, on
// the initiating caller's thread, so stack attribution in the sink names the
// initiator (the SNEquipTrap technique). Every event passes through kContinue
// — nothing is blocked or reversed here.
// ---------------------------------------------------------------------------
class DDGuardEquipSink : public RE::BSTEventSink<RE::TESEquipEvent> {
public:
    static DDGuardEquipSink* GetSingleton() {
        static DDGuardEquipSink instance;
        return &instance;
    }

    RE::BSEventNotifyControl ProcessEvent(const RE::TESEquipEvent* a_event,
                                          RE::BSTEventSource<RE::TESEquipEvent>*) override {
        if (a_event && a_event->actor && a_event->equipped == 0) { // unequip only
            const auto actor = skyrim_cast<RE::Actor*>(a_event->actor.get());
            if (actor && DeD::DDGuard::GetSingleton().OnUnequip(actor, a_event->baseObject)) {
                // Hit: DeviousDevices.dll-attributed armor unequip. The Papyrus
                // handler (SkyrimNet_BakaIntegration.OnDDGuardStrip) owns the
                // redress window / zero-device gate / single retry — this DLL stays
                // attribution-only and never touches DD state (ruling of record #3).
                DeD::EventPump::Emit(DeD::DDGuard::kHitEvent, actor,
                                     0.0f, fmt::format("{:08X}", a_event->baseObject));
            }
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};

static void SetupLog() {
    auto logsFolder = SKSE::log::log_directory();
    if (!logsFolder) return;
    auto logPath = *logsFolder / "DeDService.log";
    auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(logPath.string(), true);
    auto logger = std::make_shared<spdlog::logger>("DeDService", std::move(sink));
    logger->set_level(spdlog::level::trace);
    logger->flush_on(spdlog::level::trace);
    spdlog::set_default_logger(std::move(logger));
}

// ---------------------------------------------------------------------------
// Cosave handler (spec section 2.1/2.2 binding constraints; section 0.3
// adoptions: tag + version per record, receipt logging on Save/Load/Revert).
// ---------------------------------------------------------------------------
static void OnSaveCallback(SKSE::SerializationInterface* a_intfc)
{
    auto& state = DeD::ServiceState::GetSingleton();
    auto& sched = DeD::Scheduler::GetSingleton();
    {
        std::lock_guard lock(state.m_mutex);
        const auto buf = state.Save();
        if (!a_intfc->WriteRecord(DeD::ServiceState::kRecordType,
                                  DeD::ServiceState::kSchemaVersion,
                                  buf.data(), static_cast<std::uint32_t>(buf.size()))) {
            SKSE::log::error("[DeDService] STTE save failed.");
        } else {
            // REV-116: positive save receipt (spec §0.3 adoption -- receipt
            // logging on cosave ops; REV-115 shipped failures-only and the
            // dogfood had no way to see success from logs alone).
            SKSE::log::info("[DeDService] STTE record written ({} B, schema v{}).",
                            buf.size(), DeD::ServiceState::kSchemaVersion);
        }
    }
    {
        std::lock_guard lock(sched.m_mutex);
        const auto buf = sched.Save();
        if (!a_intfc->WriteRecord(DeD::Scheduler::kRecordType,
                                  DeD::Scheduler::kSchemaVersion,
                                  buf.data(), static_cast<std::uint32_t>(buf.size()))) {
            SKSE::log::error("[DeDService] TMRS save failed.");
        } else {
            // REV-116: positive save receipt (spec §0.3 adoption).
            SKSE::log::info("[DeDService] TMRS record written ({} B, schema v{}).",
                            buf.size(), DeD::Scheduler::kSchemaVersion);
        }
    }
    {
        // A3b leg 1 (S338): the DeD Downed state (DWND); Downed::Save takes its own lock.
        const auto buf = DeD::Downed::GetSingleton().Save();
        if (!a_intfc->WriteRecord(DeD::Downed::kRecordType, DeD::Downed::kSchemaVersion,
                                  buf.data(), static_cast<std::uint32_t>(buf.size()))) {
            SKSE::log::error("[DeDService] DWND save failed.");
        }
    }
    {
        // S519f My settings: this save has had the kept settings (one byte)
        const std::uint8_t had = DeD::MySettings::Applied() ? 1 : 0;
        if (!a_intfc->WriteRecord(DeD::MySettings::kRecordType, DeD::MySettings::kSchemaVersion, &had, 1)) {
            SKSE::log::error("[DeDService] MYST save failed.");
        }
    }
    {
        // S520: the body charts ledger (BCHT); BodyChart::Save takes its own lock.
        const auto buf = DeD::BodyChart::GetSingleton().Save();
        if (!a_intfc->WriteRecord(DeD::BodyChart::kRecordType, DeD::BodyChart::kSchemaVersion,
                                  buf.data(), static_cast<std::uint32_t>(buf.size()))) {
            SKSE::log::error("[DeDService] BCHT save failed.");
        }
    }
}

static void OnLoadCallback(SKSE::SerializationInterface* a_intfc)
{
    std::uint32_t type, version, length;
    std::uint32_t loaded = 0, rejected = 0, malformed = 0, unknown = 0;
    while (a_intfc->GetNextRecordInfo(type, version, length)) {
        std::vector<std::uint8_t> data(length);
        if (length > 0 && a_intfc->ReadRecordData(data.data(), length) != length) {
            SKSE::log::warn("[DeDService] record {:08x} short read -- skipped.", type);
            continue;
        }
        if (type == DeD::ServiceState::kRecordType) {
            if (version != DeD::ServiceState::kSchemaVersion) {
                SKSE::log::warn("[DeDService] STTE version {} unsupported -- rejected.", version);
                ++rejected;
                continue;
            }
            if (!DeD::ServiceState::GetSingleton().Load(a_intfc, length, data.data())) {
                SKSE::log::warn("[DeDService] STTE malformed -- state reset.");
                ++malformed;
            } else {
                // REV-116: positive load receipt (spec §0.3 adoption).
                SKSE::log::info("[DeDService] STTE record read ({} B, schema v{}) -- loaded.",
                                length, version);
                ++loaded;
            }
        } else if (type == DeD::Scheduler::kRecordType) {
            if (version != DeD::Scheduler::kSchemaVersion) {
                SKSE::log::warn("[DeDService] TMRS version {} unsupported -- rejected.", version);
                ++rejected;
                continue;
            }
            if (!DeD::Scheduler::GetSingleton().Load(length, data.data())) {
                SKSE::log::warn("[DeDService] TMRS malformed -- rules reset.");
                ++malformed;
            } else {
                // REV-116: positive load receipt (spec §0.3 adoption).
                SKSE::log::info("[DeDService] TMRS record read ({} B, schema v{}) -- loaded.",
                                length, version);
                ++loaded;
            }
        } else if (type == DeD::Downed::kRecordType) {
            if (version != DeD::Downed::kSchemaVersion) {
                SKSE::log::warn("[DeDService] DWND version {} unsupported -- rejected.", version);
                ++rejected;
                continue;
            }
            if (!DeD::Downed::GetSingleton().Load(a_intfc, length, data.data())) {
                SKSE::log::warn("[DeDService] DWND malformed -- downed state reset.");
                DeD::Downed::GetSingleton().Revert();
                ++malformed;
            } else {
                ++loaded;
            }
        } else if (type == DeD::BodyChart::kRecordType) {
            // S520: the body charts ledger
            if (version != DeD::BodyChart::kSchemaVersion) {
                SKSE::log::warn("[DeDService] BCHT version {} unsupported -- rejected.", version);
                ++rejected;
                continue;
            }
            if (!DeD::BodyChart::GetSingleton().Load(a_intfc, length, data.data())) {
                SKSE::log::warn("[DeDService] BCHT malformed -- body charts reset.");
                DeD::BodyChart::GetSingleton().Revert();
                ++malformed;
            } else {
                ++loaded;
            }
        } else if (type == DeD::MySettings::kRecordType) {
            // S519f My settings: this save has had the kept settings
            DeD::MySettings::SetApplied(length >= 1 && data[0] != 0);
            ++loaded;
        } else {
            // Unknown tags: skipped silently (standard SKSE shape; spec 0.1.3).
            ++unknown;
        }
    }
    // REV-116: load summary receipt (spec §0.3) -- makes the with-DLL
    // round-trip leg provable from DeDService.log alone, cross-checked by
    // the independent .skse block-walk.
    if (loaded + rejected + malformed + unknown > 0) {
        SKSE::log::info("[DeDService] cosave load complete: {} loaded, {} rejected, {} malformed, {} unknown.",
                        loaded, rejected, malformed, unknown);
    }
}

static void OnRevertCallback(SKSE::SerializationInterface*)
{
    DeD::ServiceState::GetSingleton().Revert();
    DeD::Scheduler::GetSingleton().Revert();
    DeD::ActorContextStore::GetSingleton().Revert(); // REV-170 Leg 3: in-memory only, dropped wholesale
    DeD::PanelFlags::GetSingleton().Revert();
    DeD::BodyChart::GetSingleton().Revert();         // S520: BCHT rows reload from the cosave
    DeD::MySettings::Revert();                       // S519f: MYST reloads from the cosave (none = a new game)
    DeD::Downed::GetSingleton().Revert();            // A3b leg 1: DWND rows reload from the cosave        // Phase 2: modules re-publish their flags after load
    SKSE::log::info("[DeDService] reverted (new game / cosave discard).");
}

// Magelight Phase 2 leg 6: the one DeD power (DeD_Framework.esp SPEL 0x802, effect script DeD_PanelPowerEffect ->
// DeDService.OpenPanel). On every load: with the panel available, the player holds the DeD power and the two old
// powers (Baka "DeD: Interact" 0x80E, GS pose selector 0xD63) are removed - Baka / GS no longer grant them while the
// panel is available. Without the panel (Magelight UI or the page missing) the DeD power is withheld and the old
// powers stay with their Phase 1 menus. Idempotent; unconditional log line.
static void SyncPanelPower()
{
    auto* player = RE::PlayerCharacter::GetSingleton();
    auto* dh     = RE::TESDataHandler::GetSingleton();
    if (!player || !dh) return;
    auto* power = dh->LookupForm<RE::SpellItem>(0x802, "DeD_Framework.esp");
    const bool panel = DeD::UIHost::GetSingleton().HasView(DeD::PanelHost::kModule, DeD::PanelHost::kView);
    int removed = 0;
    if (panel && power) {
        if (!player->HasSpell(power)) player->AddSpell(power);
        // S457 L7: each installed module names its old menu powers in its descriptor ("retiredPowers", local ids in
        // its "requires" plugin); DeDService names no module's plugin.
        for (const auto& m : DeD::ModuleRegistry::GetSingleton().Modules()) {
            if (m.requiredPlugin.empty()) continue;
            for (const auto id : m.retiredPowers) {
                auto* sp = dh->LookupForm<RE::SpellItem>(id, m.requiredPlugin);
                if (sp && player->HasSpell(sp)) { player->RemoveSpell(sp); ++removed; }
            }
        }
    } else if (power && player->HasSpell(power)) {
        player->RemoveSpell(power);
    }
    SKSE::log::info("[DeDService][PANEL] power sync: panel {}, DeD power {} ({}), old powers removed {}.",
        panel ? "available" : "absent", power ? "found" : "MISSING from DeD_Framework.esp",
        panel && power ? "granted" : "withheld", removed);
}

// S363 (LOG ONLY): the intermittent "DeD menu does not open" report. The DeD power's effect script runs in Papyrus
// (DeD_PanelPowerEffect, a 0-duration fire-and-forget effect); under a backed-up script VM its OnEffectStart can be
// dropped. This logs the cast as the engine sees it, so a native line with no matching Papyrus "DeD power cast"
// trace proves the drop.
struct PowerCastSink : RE::BSTEventSink<RE::TESSpellCastEvent>
{
    static PowerCastSink* GetSingleton() { static PowerCastSink s; return &s; }
    RE::BSEventNotifyControl ProcessEvent(const RE::TESSpellCastEvent* a_ev, RE::BSTEventSource<RE::TESSpellCastEvent>*) override
    {
        if (!a_ev || !a_ev->object || !a_ev->object->IsPlayerRef()) return RE::BSEventNotifyControl::kContinue;
        static RE::FormID power = 0;
        if (!power) {
            if (auto* dh = RE::TESDataHandler::GetSingleton()) {
                if (auto* sp = dh->LookupForm<RE::SpellItem>(0x802, "DeD_Framework.esp")) power = sp->GetFormID();
            }
        }
        if (power && a_ev->spell == power) {
            SKSE::log::info("[DeDService][PANEL] DIAG DeD power cast seen natively (spell {:08X}); the Papyrus "
                            "'DeD power cast' trace should follow.", a_ev->spell);
            // S363 F10: open now, natively, with no Papyrus hop (a backed-up script VM can drop the power's 0-duration
            // effect script); the effect script's own open is skipped for 5 s (PanelHost::PowerOpenedRecently)
            SKSE::GetTaskInterface()->AddTask([]() {
                DeD::PanelHost::NotePowerOpen();
                const bool ok = DeD::PanelHost::GetSingleton().Open(RE::PlayerCharacter::GetSingleton());
                SKSE::log::info("[DeDService][PANEL] F10 native open from the DeD power: {}.", ok ? "opened" : "refused / nothing to open");
            });
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};

SKSEPluginLoad(const SKSE::LoadInterface* skse) {
    SKSE::Init(skse);
    SetupLog();
    SKSE::log::info("[DeDService] Plugin loaded.");

    auto* serialization = SKSE::GetSerializationInterface();
    // REV-116: the serialization UID is a BUILD REQUIREMENT (service-dll.md §2
    // constraint 5, amended this rev; the REV-115 dogfood gap of record).
    // skse64's save-callback gate is `info->save && info->hadUID`
    // (skse64 Serialization.cpp L372) -- without SetUniqueID the save
    // callback is silently skipped and STTE/TMRS never reach the cosave.
    // UID of record: 'DSED' (0x44455344), ruled REV-116 by OUR collision
    // check (skse64's own check is warn-only): 0 hits in both byte orders
    // against all 47 plugin UIDs in dogfood saves Save516/Save517 (receipt
    // rev116-uidcheck.txt; re-run when the load order gains a serialization
    // plugin).
    serialization->SetUniqueID('DSED');
    serialization->SetSaveCallback(OnSaveCallback);
    serialization->SetLoadCallback(OnLoadCallback);
    serialization->SetRevertCallback(OnRevertCallback);

    SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* msg) {
        switch (msg->type) {
        case SKSE::MessagingInterface::kPostPostLoad:
            DeD::BodyChart::GetSingleton().QuerySkee();   // S520: RaceMenu body morphs (soft dependency)
            break;
        case SKSE::MessagingInterface::kDataLoaded:
            RE::BSInputDeviceManager::GetSingleton()->AddEventSink(ServiceDriveSink::GetSingleton());
            SKSE::log::info("[DeDService] scheduler drive registered (input sink).");
            RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESSpellCastEvent>(PowerCastSink::GetSingleton());
            SKSE::log::info("[DeDService][PANEL] DIAG power cast sink registered (S363).");
            {
                // REV-187 / spec Component 1 gate: resolve DDNG presence once, at
                // kDataLoaded. Absent -> the guard sink is never armed (zero behavior
                // change on non-DDNG lists) and every Papyrus guard no-ops.
                if (SKSE::GetPluginInfo("DeviousDevices")) {
                    DeD::DDGuard::GetSingleton().SetDDNGPresent();
                    SKSE::log::info("[DeDService] DDNG present -- DDGuard equip sink armed.");
                    RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESEquipEvent>(
                        DDGuardEquipSink::GetSingleton());
                } else {
                    SKSE::log::info("[DeDService] DDNG absent -- DDGuard stays inert this load.");
                }
            }
            {
                // REV-170 Leg 3: resolve the SkyrimNet C++ surface (DevKit
                // CppAPI contract: LoadLibraryA("SkyrimNet") + GetProcAddress;
                // v3+ gates FormIDToUUID; older installs degrade the Actor
                // Context store to always-MISS, never crash).
                auto hSN = LoadLibraryA("SkyrimNet");
                if (hSN) {
                    auto ver = reinterpret_cast<int (*)()>(GetProcAddress(hSN, "PublicGetVersion"));
                    const int snVer = ver ? ver() : 0;
                    if (snVer >= 3) {
                        DeD::ActorContextStore::GetSingleton().PublicFormIDToUUID =
                            reinterpret_cast<std::uint64_t (*)(std::uint32_t)>(
                                GetProcAddress(hSN, "PublicFormIDToUUID"));
                    }
                    SKSE::log::info("[DeDService] SkyrimNet C++ surface {} (api v{}; ActorContext {}).",
                        DeD::ActorContextStore::GetSingleton().PublicFormIDToUUID ? "resolved" : "absent",
                        snVer,
                        DeD::ActorContextStore::GetSingleton().PublicFormIDToUUID ? "LIVE" : "MISS-only");
                    DeD::RegisterRoleDecorator(hSN, snVer);   // S409
                    DeD::RegisterPairDecorators(hSN, snVer);  // S451
                    DeD::Belly::Init(hSN, snVer);             // S545: the belly numbers, answered at once
                    DeD::Dominance::Init(hSN, snVer);         // S478
                } else {
                    SKSE::log::info("[DeDService] SkyrimNet not loaded -- ActorContext MISS-only.");
                    DeD::Belly::Init(nullptr, 0);   // S545
                    DeD::Dominance::Init(nullptr, 0);   // S478
                }
            }
            {
                // Magelight workstream Phase 1 (docs/workstreams/magelight-ui.md 6c): read the
                // installed modules' descriptors, then host their views. Modules talk to the
                // host through the DeDUI C ABI (include/DeDUI_API.h); nothing here knows a module.
                wchar_t exe[MAX_PATH]{};
                ::GetModuleFileNameW(nullptr, exe, MAX_PATH);
                const auto dedRoot = std::filesystem::path(exe).parent_path() / L"Data" / L"Magelight" / L"DeD";
                DeD::ModuleRegistry::GetSingleton().Load(dedRoot);
                DeD::UIHost::GetSingleton().Init(dedRoot);
                DeD::ModuleBridge::Init();   // S457 L4: Papyrus-only modules served by the framework
                DeD::Choice::Init();         // S491: the shared choice page (framework.choice)
            }
            // Tattoo-overhaul T2 (S330): the Phantasm client for live previews (soft dependency, D-T4).
            DeD::Preview::GetSingleton().Init();
            break;
        case SKSE::MessagingInterface::kPreLoadGame:
            DeD::Struggle::OnPreLoad();   // S453
            DeD::Belly::OnPreLoad();       // S545
            DeD::SmallTalk::OnPreLoad();   // S538
            DeD::Registry::GetSingleton().Clear();   // S457: the hosts register again from their OnPlayerLoadGame
            DeD::Dominance::OnPreLoad();             // S478: Dirty Talk pushes the traits again
            break;
        case SKSE::MessagingInterface::kPostLoadGame:
        case SKSE::MessagingInterface::kNewGame:
            DeD::Struggle::OnGameLoaded();   // S453
            DeD::Preview::GetSingleton().OnGameLoad();
            DeD::ModuleBridge::OnGameLoaded();   // S457 L4
            DeD::Director::OnGameLoaded();       // S457 Director Mode
            DeD::MySettings::OnGameLoaded(msg->type == SKSE::MessagingInterface::kNewGame);   // S519f
            DeD::SmallTalk::OnGameLoaded();   // S538: companions freed once from NPC small talk
            SyncPanelPower();
            break;
        }
    });

    SKSE::GetPapyrusInterface()->Register(
        [](RE::BSScript::IVirtualMachine* vm) { return DeD::RegisterPapyrusFunctions(vm); });
    SKSE::log::info("[DeDService] runtime: Skyrim {} {} (one DLL for SE/AE/VR).", (REL::Module::IsVR() ? "VR" : (REL::Module::IsAE() ? "AE" : "SE")), REL::Module::get().version().string());
    SKSE::log::info("[DeDService] boot complete.");
    return true;
}
