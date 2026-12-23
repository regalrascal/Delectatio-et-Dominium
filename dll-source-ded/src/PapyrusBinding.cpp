#include "PCH.h"
#include "Skeleton.h"   // S458
#include "Downed.h"
#include "DeDPairing.h"   // S544
#include "ServiceState.h"
#include "Scheduler.h"
#include "EventPump.h"
#include "ActorContextStore.h"
#include "DDGuard.h"
#include "ModuleRegistry.h"
#include "UIHost.h"
#include "PanelHost.h"
#include "Director.h"   // S457 Director Mode
#include "PanelFlags.h"
#include "Preview.h"
#include "Struggle.h"
#include "Registry.h"
#include "ModuleBridge.h"   // S457 L4
#include "Dominance.h"      // S478
#include "Choice.h"         // S491
#include "ModuleSignals.h"  // S523
#include "SmallTalk.h"      // S538
#include "BodyChart.h"      // S520 body charts

#include "RE/T/TESForm.h"

namespace DeD
{
	// Spec of record: docs/features/service-dll.md section 1 (script name
	// provisional "DeDService"). All functions GLOBAL; modules never hold
	// service state. Keys are the dotted fully-qualified form ("cum.present").
	static constexpr const char* kScriptName = "DeDService";

	// ---------- helpers ----------
	static std::uint32_t OwnerFormIDOf(RE::Actor* a_owner)
	{
		return a_owner ? a_owner->GetFormID() : 0; // 0 = module-global row
	}

	// ---------- 1.1 registration / presence ----------
	static bool DeD_RegisterState(RE::StaticFunctionTag*,
		std::string_view a_moduleID, std::string_view a_key,
		std::int32_t a_valueType, bool a_actorKeyed,
		std::string_view a_defaultSerialized)
	{
		return ServiceState::GetSingleton().Register(
			std::string(a_moduleID), std::string(a_key),
			static_cast<ValueType>(a_valueType), a_actorKeyed,
			std::string(a_defaultSerialized));
	}

	static bool DeD_RemoveState(RE::StaticFunctionTag*,
		std::string_view a_moduleID, std::string_view a_key)
	{
		return ServiceState::GetSingleton().RemoveState(
			std::string(a_moduleID), std::string(a_key));
	}

	static bool DeD_RemoveTimerRule(RE::StaticFunctionTag*,
		std::string_view a_moduleID, std::string_view a_ruleID)
	{
		return Scheduler::GetSingleton().RemoveRule(
			std::string(a_moduleID), std::string(a_ruleID));
	}

	// ---------- 1.3 timer rules ----------
	static bool DeD_AddTimerRule(RE::StaticFunctionTag*,
		std::string_view a_moduleID, std::string_view a_ruleID,
		float a_cadenceSec, std::int32_t a_predicateClass,
		RE::Actor* a_predicateOwner, std::string_view a_predicateKey,
		float a_failsafeSec, std::string_view a_callbackEvent)
	{
		return Scheduler::GetSingleton().AddRule(
			std::string(a_moduleID), std::string(a_ruleID), a_cadenceSec,
			a_predicateClass, std::string(a_predicateKey),
			OwnerFormIDOf(a_predicateOwner), a_failsafeSec,
			std::string(a_callbackEvent));
	}

	// ---------- 1.2 state access (typed variants) ----------
	// Keys are dotted ("cum.present"); a module reaches only its own family
	// by construction (its moduleID prefixes the key it passes).
	static bool DeD_SetStateInt(RE::StaticFunctionTag*, RE::Actor* a_owner,
		std::string_view a_key, std::int32_t a_value)
	{
		StateValue v;
		v.type = ValueType::Int;
		v.i = a_value;
		return ServiceState::GetSingleton().Set(std::string(a_key), OwnerFormIDOf(a_owner), v);
	}

	static bool DeD_SetStateFloat(RE::StaticFunctionTag*, RE::Actor* a_owner,
		std::string_view a_key, float a_value)
	{
		StateValue v;
		v.type = ValueType::Float;
		v.f = a_value;
		return ServiceState::GetSingleton().Set(std::string(a_key), OwnerFormIDOf(a_owner), v);
	}

	static bool DeD_SetStateString(RE::StaticFunctionTag*, RE::Actor* a_owner,
		std::string_view a_key, std::string_view a_value)
	{
		StateValue v;
		v.type = ValueType::String;
		v.s = std::string(a_value);
		return ServiceState::GetSingleton().Set(std::string(a_key), OwnerFormIDOf(a_owner), v);
	}

	static bool DeD_SetStateBool(RE::StaticFunctionTag*, RE::Actor* a_owner,
		std::string_view a_key, bool a_value)
	{
		StateValue v;
		v.type = ValueType::Bool;
		v.b = a_value;
		return ServiceState::GetSingleton().Set(std::string(a_key), OwnerFormIDOf(a_owner), v);
	}

	static bool DeD_SetStateFormID(RE::StaticFunctionTag*, RE::Actor* a_owner,
		std::string_view a_key, RE::TESForm* a_value)
	{
		StateValue v;
		v.type = ValueType::FormID;
		v.form = a_value ? a_value->GetFormID() : 0;
		return ServiceState::GetSingleton().Set(std::string(a_key), OwnerFormIDOf(a_owner), v);
	}

	static std::int32_t DeD_GetStateInt(RE::StaticFunctionTag*, RE::Actor* a_owner,
		std::string_view a_key, std::int32_t a_default)
	{
		StateValue v;
		return ServiceState::GetSingleton().Get(std::string(a_key), OwnerFormIDOf(a_owner), v) ? static_cast<std::int32_t>(v.i) : a_default;
	}

	static float DeD_GetStateFloat(RE::StaticFunctionTag*, RE::Actor* a_owner,
		std::string_view a_key, float a_default)
	{
		StateValue v;
		return ServiceState::GetSingleton().Get(std::string(a_key), OwnerFormIDOf(a_owner), v) ? static_cast<float>(v.f) : a_default;
	}

	static std::string DeD_GetStateString(RE::StaticFunctionTag*, RE::Actor* a_owner,
		std::string_view a_key, std::string_view a_default)
	{
		StateValue v;
		return ServiceState::GetSingleton().Get(std::string(a_key), OwnerFormIDOf(a_owner), v) ? v.s : std::string(a_default);
	}

	static bool DeD_GetStateBool(RE::StaticFunctionTag*, RE::Actor* a_owner,
		std::string_view a_key, bool a_default)
	{
		StateValue v;
		return ServiceState::GetSingleton().Get(std::string(a_key), OwnerFormIDOf(a_owner), v) ? v.b : a_default;
	}

	static RE::TESForm* DeD_GetStateFormID(RE::StaticFunctionTag*, RE::Actor* a_owner,
		std::string_view a_key, RE::TESForm* a_default)
	{
		StateValue v;
		if (!ServiceState::GetSingleton().Get(std::string(a_key), OwnerFormIDOf(a_owner), v)) return a_default;
		return v.form ? RE::TESForm::LookupByID(v.form) : a_default;
	}

	static bool DeD_HasState(RE::StaticFunctionTag*, RE::Actor* a_owner, std::string_view a_key)
	{
		return ServiceState::GetSingleton().HasState(std::string(a_key), OwnerFormIDOf(a_owner));
	}

	static bool DeD_ClearActorState(RE::StaticFunctionTag*, RE::Actor* a_owner,
		std::string_view a_moduleID)
	{
		if (!a_owner) return false;
		return ServiceState::GetSingleton().ClearActorState(a_owner->GetFormID(), std::string(a_moduleID));
	}

	// ---------- 1.4 event pump ----------
	static bool DeD_PushEvent(RE::StaticFunctionTag*,
		std::string_view a_eventName, RE::TESForm* a_sender,
		std::int32_t a_iNumArg, float a_fFloatArg,
		std::string_view a_strArg, RE::TESForm* a_formArg)
	{
		return EventPump::Push(std::string(a_eventName), a_sender, a_iNumArg,
			a_fFloatArg, std::string(a_strArg), a_formArg);
	}

	// ---------- 1.5 actor context (REV-170 Leg 3; design of record:
	// docs/specs/native-optimization-lanes.md Lane 2 s"REV-170 Leg 2") ----------
	static std::string DeD_GetActorContext(RE::StaticFunctionTag*,
		RE::Actor* a_owner, std::string_view a_factClass)
	{
		return ActorContextStore::GetSingleton().Get(a_owner, std::string(a_factClass));
	}

	static bool DeD_SetActorContext(RE::StaticFunctionTag*,
		RE::Actor* a_owner, std::string_view a_factClass,
		std::string_view a_value, std::string_view a_source)
	{
		return ActorContextStore::GetSingleton().Set(
			a_owner, std::string(a_factClass), std::string(a_value), std::string(a_source));
	}

	static bool DeD_InvalidateActorContext(RE::StaticFunctionTag*, RE::Actor* a_owner)
	{
		return ActorContextStore::GetSingleton().Invalidate(a_owner);
	}

	static void DeD_ArmActorContextCooldown(RE::StaticFunctionTag*,
		RE::Actor* a_owner, std::string_view a_factClass)
	{
		ActorContextStore::GetSingleton().ArmCooldown(a_owner, std::string(a_factClass));
	}

	// ---------- 1.6 DDNG stale-strip guard (REV-187; spec of record:
	// docs/specs/ddng-force-strip-after-redress-guard.md v1.2, Component 1
	// Papyrus-side gate) ----------
	static bool DeD_DDNGPresent(RE::StaticFunctionTag*)
	{
		return DDGuard::DDNGPresent();
	}

	// ---------- 1.7 UI host (Magelight workstream Phase 1; docs/workstreams/magelight-ui.md 6c) ----------
	// True when DeDService acquired Magelight and created the installed modules' views.
	static bool DeD_PanelAvailable(RE::StaticFunctionTag*)
	{
		return UIHost::GetSingleton().IsAvailable();
	}

	// True when the module's descriptor was found and its required plugin is loaded.
	static bool DeD_PanelModuleInstalled(RE::StaticFunctionTag*, std::string_view a_moduleID)
	{
		return ModuleRegistry::GetSingleton().IsInstalled(a_moduleID);
	}

	// ---------- 1.8 runtime (VR workstream V1) ----------
	// True on Skyrim VR. Lets scripts take VR-only paths (e.g. D-V5: the scene framework "Auto"
	// resolves to OStim in VR). Declared in DeDService.psc with the next script compile.
	static bool DeD_IsVR(RE::StaticFunctionTag*)
	{
		return REL::Module::IsVR();
	}

	// ---------- S457 the module registry (module separation L2, ruling D5; Registry.cpp) ----------
	static bool DeD_RegisterModule(RE::StaticFunctionTag*, std::string_view a_id, RE::TESForm* a_host, std::string_view a_services)
	{
		return Registry::GetSingleton().RegisterModule(a_id, a_host ? a_host->GetFormID() : 0, a_services);
	}
	static RE::TESForm* DeD_ModuleHost(RE::StaticFunctionTag*, std::string_view a_id)
	{
		const auto id = Registry::GetSingleton().ModuleHost(a_id);
		return id ? RE::TESForm::LookupByID(id) : nullptr;
	}
	static std::vector<std::string> DeD_ModuleIDs(RE::StaticFunctionTag*)
	{
		return Registry::GetSingleton().ModuleIDs();
	}
	static bool DeD_ModuleActive(RE::StaticFunctionTag*, std::string_view a_id)
	{
		return Registry::GetSingleton().ModuleActive(a_id);
	}
	static void DeD_SetService(RE::StaticFunctionTag*, std::string_view a_service, bool a_on, RE::TESForm* a_host)
	{
		Registry::GetSingleton().SetService(a_service, a_on, a_host ? a_host->GetFormID() : 0);
	}
	static bool DeD_HasService(RE::StaticFunctionTag*, std::string_view a_service)
	{
		return Registry::GetSingleton().HasService(a_service);
	}
	static RE::TESForm* DeD_ServiceHost(RE::StaticFunctionTag*, std::string_view a_service)
	{
		const auto id = Registry::GetSingleton().ServiceHost(a_service);
		return id ? RE::TESForm::LookupByID(id) : nullptr;
	}

	// ---------- S453 the button mash (Struggle.cpp; StruggleLab's game, with its author's permission) ----------
	static std::int32_t DeD_MashStart(RE::StaticFunctionTag*, std::int32_t a_base, float a_seconds, std::int32_t a_gap, float a_strength)
	{
		return Struggle::Start(a_base, a_seconds, a_gap, a_strength);
	}
	static std::int32_t DeD_MashPoll(RE::StaticFunctionTag*, std::int32_t a_token) { return Struggle::Poll(a_token); }
	static void DeD_MashCancel(RE::StaticFunctionTag*, std::int32_t a_token) { Struggle::Cancel(a_token); }
	static bool DeD_MashPreferred(RE::StaticFunctionTag*) { return Struggle::PadPreferred(); }
	static bool DeD_MashAvailable(RE::StaticFunctionTag*) { return Struggle::Available(); }

	// ---------- 1.9 the combined panel (Magelight Phase 2; docs/specs/magelight-phase2-spec.md) ----------
	// The DeD power's open request: runs the routing rules on the game thread. True = queued (the panel
	// view exists); the rules may still open, claim or refuse (DeDService.log [PANEL]).
	static bool DeD_OpenPanel(RE::StaticFunctionTag*, RE::Actor* a_caster)
	{
		if (!UIHost::GetSingleton().HasView(PanelHost::kModule, PanelHost::kView)) {
			SKSE::log::info("[DeDService][PANEL] OpenPanel: the panel view is not available.");
			return false;
		}
		if (PanelHost::PowerOpenedRecently(5.0f)) {   // S363 F10: the power already opened it natively
			SKSE::log::info("[DeDService][PANEL] OpenPanel (Papyrus) skipped: the DeD power opened the panel natively just now (F10).");
			return true;
		}
		const std::uint32_t casterId = a_caster ? a_caster->GetFormID() : 0;
		SKSE::GetTaskInterface()->AddTask([casterId]() {
			auto* caster = casterId ? RE::TESForm::LookupByID<RE::Actor>(casterId) : nullptr;
			PanelHost::GetSingleton().Open(caster);
		});
		return true;
	}

	// S448: open the panel on a module's tab for a given actor (the tattoo menu for an NPC who agreed to be tattooed).
	// True = queued (the panel view exists); DeDService.log [PANEL] "open-at" says what came of it.
	static bool DeD_OpenPanelAt(RE::StaticFunctionTag*, RE::BSFixedString a_module, RE::BSFixedString a_tab, RE::Actor* a_target)
	{
		if (!UIHost::GetSingleton().HasView(PanelHost::kModule, PanelHost::kView)) {
			SKSE::log::info("[DeDService][PANEL] OpenPanelAt: the panel view is not available (S448).");
			return false;
		}
		const std::string module = a_module.c_str() ? a_module.c_str() : "";
		const std::string tab = a_tab.c_str() ? a_tab.c_str() : "";
		if (module.empty()) return false;
		const std::uint32_t targetId = a_target ? a_target->GetFormID() : 0;
		SKSE::log::info("[DeDService][PANEL] OpenPanelAt {}/{} on {:08X} (Papyrus) (S448).", module, tab, targetId);
		SKSE::GetTaskInterface()->AddTask([module, tab, targetId]() {
			auto* target = targetId ? RE::TESForm::LookupByID<RE::Actor>(targetId) : nullptr;
			PanelHost::GetSingleton().OpenAt(module, tab, "interact", nullptr, target, true);
		});
		return true;
	}

	// A module's section data for the page (JSON object).
	// T2 (S330): live preview (Phantasm). True when Phantasm is installed and DeDService's client registered.
	static bool DeD_PreviewAvailable(RE::StaticFunctionTag*)
	{
		return Preview::GetSingleton().Available();
	}

	// The actor's look changed (a tattoo put on or taken off): the open preview of them redraws. None = any.
	static void DeD_PreviewRefresh(RE::StaticFunctionTag*, RE::Actor* a_actor)
	{
		Preview::GetSingleton().Refresh(a_actor ? a_actor->GetFormID() : 0);
	}

	// S331: items off (abOn false) or back on (true) at once, menu open or not; the open picture of the actor rebuilds.
	static void DeD_PreviewDress(RE::StaticFunctionTag*, RE::Actor* a_actor, std::vector<RE::TESForm*> a_items, bool a_on)
	{
		if (!a_actor) return;
		std::vector<std::uint32_t> ids;
		for (auto* f : a_items) {
			if (f) ids.push_back(f->GetFormID());
		}
		Preview::GetSingleton().Dress(a_actor->GetFormID(), std::move(ids), a_on);
	}

	// ---- DeD Downed state (A3b leg 1, S338; spec docs/specs/ded-downed-a2-spec.md section 5) ----
	static std::uint32_t Id(RE::Actor* a) { return a ? a->GetFormID() : 0; }
	static std::vector<RE::Actor*> Actors(const std::vector<std::uint32_t>& a_ids)
	{
		std::vector<RE::Actor*> out;
		for (const auto id : a_ids) {
			if (auto* a = RE::TESForm::LookupByID<RE::Actor>(id)) out.push_back(a);
		}
		return out;
	}
	static bool DeD_IsDowned(RE::StaticFunctionTag*, RE::Actor* a) { return DeD::Downed::GetSingleton().IsDowned(Id(a)); }
	static bool DeD_IsPacified(RE::StaticFunctionTag*, RE::Actor* a) { return DeD::Downed::GetSingleton().IsPacified(Id(a)); }
	static std::int32_t DeD_GetDownedPhase(RE::StaticFunctionTag*, RE::Actor* a) { return static_cast<std::int32_t>(DeD::Downed::GetSingleton().GetPhase(Id(a))); }
	static std::vector<RE::Actor*> DeD_GetDownedActors(RE::StaticFunctionTag*) { return Actors(DeD::Downed::GetSingleton().ListDowned()); }
	static std::vector<RE::Actor*> DeD_GetPacifiedActors(RE::StaticFunctionTag*) { return Actors(DeD::Downed::GetSingleton().ListPacified()); }
	static bool DeD_DownActor(RE::StaticFunctionTag*, RE::Actor* v, RE::Actor* g, std::string a_reason)
	{
		return DeD::Downed::GetSingleton().DownActor(Id(v), Id(g), "api:" + a_reason);
	}
	// S374 AA1 (test of [S369b]: Baka's Release stood the defeated player up mid-encounter): while a party defeat holds
	// the actor (roster "party"), no script may stand them up; DeDDowned.dll ends the encounter itself (C API), Panic Reset
	// always works (PanicRelease).
	static bool LockRefuses(RE::Actor* a, const char* a_fn)
	{
		if (!a || !DeD::Downed::GetSingleton().EncounterHolds(a->GetFormID())) return false;
		SKSE::log::info("[DeDService][DOWNED] HOLD-LOCK refused {}({}) from Papyrus - a party defeat holds them (AA1).", a_fn,
			a->GetDisplayFullName());
		return true;
	}
	static bool DeD_RecoverActor(RE::StaticFunctionTag*, RE::Actor* a, bool full)
	{
		if (LockRefuses(a, "RecoverActor")) return false;
		return DeD::Downed::GetSingleton().Recover(Id(a), full);
	}
	static bool DeD_ReleaseActor(RE::StaticFunctionTag*, RE::Actor* a)
	{
		if (LockRefuses(a, "ReleaseActor")) return false;
		return DeD::Downed::GetSingleton().Release(Id(a));
	}
	// S381 AE6: the aggression in the actor's own record (0 unaggressive .. 3 frenzied; -1 = none), for a restore
	// whose saved value was already zeroed
	static std::int32_t DeD_GetRecordAggression(RE::StaticFunctionTag*, RE::Actor* a)
	{
		auto* npc = a ? a->GetActorBase() : nullptr;
		if (!npc) return -1;
		const int v = (npc->aiData.aggression1 ? 1 : 0) | (npc->aiData.aggression2 ? 2 : 0);
		SKSE::log::info("[DeDService] GetRecordAggression {:08X}: {} (S381).", a->GetFormID(), v);
		return v;
	}
	// S458: who counts as a person (Skeleton.h) - Baka's creature checks ask here so DeD Defeat and Baka agree
	static bool DeD_IsPerson(RE::StaticFunctionTag*, RE::Actor* a) { return DeD::IsPerson(a); }
	// S458: the skeleton's verdict alone: 1 a person, 0 a creature, -1 the skeleton does not decide (Baka keeps its own race list then)
	static std::int32_t DeD_SkeletonClass(RE::StaticFunctionTag*, RE::Actor* a) { return DeD::SkeletonClass(a); }
	static std::string DeD_GetDownKind(RE::StaticFunctionTag*, RE::Actor* a) { return a ? DeD::Downed::GetSingleton().GetDownKind(Id(a)) : std::string{}; }   // S374
	static std::string DeD_GetEncounterRole(RE::StaticFunctionTag*, RE::Actor* a) { return a ? DeD::Downed::GetSingleton().GetEncounterRole(Id(a)) : std::string{}; }   // S374
	extern std::atomic_bool g_roleDecorator;   // Plugin.cpp
	static bool DeD_IsRoleDecoratorNative(RE::StaticFunctionTag*) { return g_roleDecorator.load(); }   // S409
	extern std::atomic_bool g_pairDecorators;   // Plugin.cpp (S451)
	static bool DeD_IsPairDecoratorNative(RE::StaticFunctionTag*) { return g_pairDecorators.load(); }   // S451
	// ---- S478: dominance (docs/specs/ded-dominance-spec.md) ----
	static void DeD_DomSetting(RE::StaticFunctionTag*, RE::BSFixedString key, float value) { DeD::Dominance::SetSetting(key.c_str() ? key.c_str() : "", value); }
	static void DeD_DomSetTrait(RE::StaticFunctionTag*, RE::Actor* a, std::int32_t kind) { if (a) DeD::Dominance::SetTrait(a->GetFormID(), kind > 0 ? 1 : kind < 0 ? -1 : 0); }
	static float DeD_DomScore(RE::StaticFunctionTag*, RE::Actor* a) { return DeD::Dominance::Score(a).total; }
	static float DeD_DomEdge(RE::StaticFunctionTag*, RE::Actor* a, RE::Actor* b) { return DeD::Dominance::Edge(a, b); }
	static RE::BSFixedString DeD_DomWord(RE::StaticFunctionTag*, RE::Actor* a, RE::Actor* b) { return DeD::Dominance::Word(a, b).c_str(); }
	static bool DeD_DomFeelsStronger(RE::StaticFunctionTag*, RE::Actor* a, RE::Actor* b) { return DeD::Dominance::FeelsStronger(a, b); }
	static RE::BSFixedString DeD_DomDescribe(RE::StaticFunctionTag*, RE::Actor* a) { return DeD::Dominance::Describe(a).c_str(); }
	static bool DeD_DomOn(RE::StaticFunctionTag*) { return DeD::Dominance::On(); }

	static bool DeD_DefeatPairAllowed(RE::StaticFunctionTag*, RE::BSFixedString lane, RE::Actor* doer, RE::Actor* receiver)   // S451
	{
		return DeD::Downed::GetSingleton().PairAllowed(lane.c_str() ? lane.c_str() : "", doer, receiver);
	}
	static bool DeD_DefeatLaneOpen(RE::StaticFunctionTag*, RE::Actor* doer, RE::BSFixedString lane)   // S451
	{
		return DeD::Downed::GetSingleton().LaneOpen(doer, lane.c_str() ? lane.c_str() : "");
	}
	// ---- S544: the gender filter, one check for every module (a pairing number: DeDPairing.h) ----
	static std::int32_t DeD_PersonSex(RE::StaticFunctionTag*, RE::Actor* a) { return DeD::Downed::GetSingleton().PersonSex(a); }
	static bool DeD_PairAllowed(RE::StaticFunctionTag*, std::int32_t n, RE::Actor* doer, RE::Actor* receiver)
	{
		if (!doer || !receiver) return true;
		const int ds = DeD::Downed::GetSingleton().PersonSex(doer), rs = DeD::Downed::GetSingleton().PersonSex(receiver);
		return ds < 0 || rs < 0 || DeDPairing::Allowed(n, ds, rs);
	}
	static bool DeD_PairOpen(RE::StaticFunctionTag*, std::int32_t n, RE::Actor* doer)
	{
		const int ds = DeD::Downed::GetSingleton().PersonSex(doer);
		return ds < 0 || DeDPairing::AnyReceiver(n, ds);
	}
	static bool DeD_WhoAllowed(RE::StaticFunctionTag*, std::int32_t who, RE::Actor* a)
	{
		const int s = DeD::Downed::GetSingleton().PersonSex(a);
		return s < 0 || DeDPairing::WhoAllowed(who, s);
	}
	static RE::BSFixedString DeD_PairName(RE::StaticFunctionTag*, std::int32_t n) { return DeDPairing::Name(n); }
	static RE::BSFixedString DeD_PairWords(RE::StaticFunctionTag*, std::int32_t n) { return DeDPairing::Words(n).c_str(); }
	static std::int32_t DeD_GenderGet(RE::StaticFunctionTag*, RE::BSFixedString key, std::int32_t def)
	{
		return static_cast<std::int32_t>(std::lround(DeD::Downed::GetSingleton().GetSetting(std::string("gender.") + (key.c_str() ? key.c_str() : ""), static_cast<float>(def))));
	}
	static void DeD_GenderSet(RE::StaticFunctionTag*, RE::BSFixedString key, std::int32_t v)
	{
		const std::string k = std::string("gender.") + (key.c_str() ? key.c_str() : "");
		SKSE::log::info("[DeDService][GENDER] {} {} -> {} -- S544", k, DeD::Downed::GetSingleton().GetSetting(k, -1.0f), v);
		DeD::Downed::GetSingleton().SetSetting(k, static_cast<float>(v));
	}
	static bool DeD_PanicRelease(RE::StaticFunctionTag*, RE::Actor* a) { return DeD::Downed::GetSingleton().PanicRelease(Id(a)); }   // S369 Y5
	static void DeD_ScenePacifyBegin(RE::StaticFunctionTag*, RE::Actor* a) { if (a) DeD::Downed::GetSingleton().ScenePacifyBegin(Id(a)); }
	static void DeD_ScenePacifyEnd(RE::StaticFunctionTag*, RE::Actor* a) { if (a) DeD::Downed::GetSingleton().ScenePacifyEnd(Id(a)); }
	static void DeD_SetRestrained(RE::StaticFunctionTag*, RE::Actor* a, bool on, std::string src) { if (a) DeD::Downed::GetSingleton().SetRestrained(Id(a), on, src); }
	static bool DeD_IsRestrained(RE::StaticFunctionTag*, RE::Actor* a) { return DeD::Downed::GetSingleton().IsRestrained(Id(a)); }
	static void DeD_SetNonViolent(RE::StaticFunctionTag*, RE::Actor* a, bool on) { if (a) DeD::Downed::GetSingleton().SetNonViolent(Id(a), on); }
	static bool DeD_IsNonViolent(RE::StaticFunctionTag*, RE::Actor* a) { return DeD::Downed::GetSingleton().IsNonViolent(Id(a)); }
	static float DeD_GetDownedTimeLeft(RE::StaticFunctionTag*, RE::Actor* a) { return DeD::Downed::GetSingleton().GetTimeLeft(Id(a)); }
	static RE::Actor* DeD_GetDownedAggressor(RE::StaticFunctionTag*, RE::Actor* a)
	{
		const auto id = DeD::Downed::GetSingleton().GetAggressor(Id(a));
		return id ? RE::TESForm::LookupByID<RE::Actor>(id) : nullptr;
	}
	static bool DeD_IsDownedModuleActive(RE::StaticFunctionTag*) { return DeD::Downed::GetSingleton().ModuleArmed(); }
	// A3b leg 3 (S340): the one-shot Acheron migration (spec 14), run by DeD_MCM on a reload.
	static bool DeD_IsDownedMigrated(RE::StaticFunctionTag*) { return DeD::Downed::GetSingleton().IsMigrated(); }
	static void DeD_SetDownedMigrated(RE::StaticFunctionTag*) { DeD::Downed::GetSingleton().SetMigrated(); }
	// A4 leg 1 (S342, D-A58): DeD_MCM reports Acheron's own Enabled toggle each reload.
	static void DeD_SetAcheronProcessing(RE::StaticFunctionTag*, bool on) { DeD::Downed::GetSingleton().SetAcheronProcessing(on); }
	// A4 leg 3 (S344): the downed menu
	static std::int32_t DeD_UseHelpUpHealing(RE::StaticFunctionTag*, RE::Actor* a) { return DeD::Downed::GetSingleton().HelpUpHealing(Id(a), true); }
	static std::int32_t DeD_HasHelpUpHealing(RE::StaticFunctionTag*, RE::Actor* a) { return DeD::Downed::GetSingleton().HelpUpHealing(Id(a), false); }
	static std::string DeD_GetHelpUpHealingName(RE::StaticFunctionTag*) { return DeD::Downed::GetSingleton().LastHealingUsed(); }
	// S363: the helper's potion goes to the downed target, who drinks it (the heal plays out; up at 30%)
	static std::int32_t DeD_GiveHelpUpHealing(RE::StaticFunctionTag*, RE::Actor* h, RE::Actor* t) { return DeD::Downed::GetSingleton().GiveHealing(Id(h), Id(t)); }
	static RE::TESIdleForm* DeD_DownedKillMove(RE::StaticFunctionTag*, RE::Actor* a) { return DeD::Downed::GetSingleton().KillMoveFor(a); }

	// S413: the play clock's source, and the hold on a timed effect. HoldEffect pushes the end of every running effect of
	// a_spell on the actor out to a_remain seconds from now and returns how many it held. It never casts: OCum removes the
	// decals when its effect ENDS, and a second cast ends the first one.
	// S538 (the user: followers kept in "ongoing scenes" while they just stand there, so Fill Her Up refuses their animations):
	// may DeD stop the scene this companion is held in? Only the ambient small talk the Story Manager starts between NPCs
	// (event ADIA / AHEL, quest type None, priority 40 or less), never one the player is in, never a main, guild, DLC or
	// civil war quest (by EditorID). 0 = no playing scene, 1 = may stop it, 2 = keep it. Logs SCENE-FREE / SCENE-KEEP.
	static std::int32_t DeD_AmbientSceneVerdict(RE::StaticFunctionTag*, RE::Actor* a, RE::BSFixedString a_why)
	{
		RE::BGSScene* sc = nullptr;
		const std::string why = DeD::SmallTalk::Verdict(a, &sc);   // S538: one rule for DeD
		if (why == "none" || !sc) return 0;
		auto* q = sc->parentQuest;
		const char* qid = q && q->GetFormEditorID() ? q->GetFormEditorID() : "";
		const bool ok = why.empty();
		SKSE::log::info("[DeDService] {} {} ({:08X}) for {}: scene {:08X} of quest '{}' {:08X}, phase {}{}{} -- S538", ok ? "SCENE-FREE" : "SCENE-KEEP",
			a->GetDisplayFullName(), a->GetFormID(), a_why.c_str(), sc->GetFormID(), qid, q ? q->GetFormID() : 0, static_cast<std::int32_t>(sc->currentPhaseIndex),
			ok ? "" : " - kept: ", why);
		return ok ? 1 : 2;
	}
	// S547: the wider rule, and the stop itself (0 no scene, 1 small talk stopped, 2 left alone)
	static std::int32_t DeD_FreeFromSmallTalk(RE::StaticFunctionTag*, RE::Actor* a, RE::BSFixedString a_why) { return a ? DeD::SmallTalk::Free(a, a_why.c_str(), true) : 0; }
	static void DeD_HoldFromSmallTalk(RE::StaticFunctionTag*, RE::Actor* a, bool a_on, RE::BSFixedString a_who)
	{
		if (a && !a->IsPlayerRef()) DeD::SmallTalk::Hold(a->GetFormID(), a_on, a_who.c_str());
	}
	static float DeD_GetPlaySeconds(RE::StaticFunctionTag*) { return static_cast<float>(Scheduler::GetSingleton().PlaySeconds()); }
	static std::int32_t DeD_HoldEffect(RE::StaticFunctionTag*, RE::Actor* a, RE::SpellItem* a_spell, float a_remain)
	{
		auto* mt = a && a_spell ? a->AsMagicTarget() : nullptr;
		if (!mt || a_remain <= 0.0f) return 0;
		std::int32_t n = 0;
		mt->VisitActiveEffects([&](RE::ActiveEffect* e) {
			if (e && e->spell == a_spell && e->duration > 0.0f && e->elapsedSeconds < e->duration) {
				e->duration = (std::max)(e->duration, e->elapsedSeconds + a_remain);
				++n;
			}
			return RE::BSContainer::ForEachResult::kContinue;
		});
		return n;
	}

	// S365 G2 (the cum module's rain / snow rule; audit spec 7.5 / pending-s365 README): anything solid straight
	// above the actor's head within 2,000 units (a line-of-sight ray: statics, buildings, rock overhangs, trees)
	// means sheltered. An interior is always sheltered. Not callable from tasklets: it runs with the main thread.
	static bool DeD_IsUnderRoof(RE::StaticFunctionTag*, RE::Actor* a)
	{
		if (!a || !a->Is3DLoaded()) return false;
		auto* cell = a->GetParentCell();
		if (!cell) return false;
		if (cell->IsInteriorCell()) return true;
		auto* world = cell->GetbhkWorld();
		if (!world) return false;
		const float s = RE::bhkWorld::GetWorldScale();
		RE::NiPoint3 from = a->GetPosition();
		from.z += a->GetHeight() + 16.0f;   // above the head: the actor's own capsule is not hit
		RE::NiPoint3 to = from;
		to.z += 2000.0f;
		RE::bhkPickData pick;
		pick.rayInput.from = RE::hkVector4(from.x * s, from.y * s, from.z * s, 0.0f);
		pick.rayInput.to = RE::hkVector4(to.x * s, to.y * s, to.z * s, 0.0f);
		RE::CFilter filter{};
		filter.SetCollisionLayer(RE::COL_LAYER::kLOS);
		pick.rayInput.filterInfo = filter;
		world->PickObject(pick);
		return pick.rayOutput.HasHit();
	}
	static void DeD_AllowDownedTalk(RE::StaticFunctionTag*, RE::Actor* a) { if (a) DeD::Downed::GetSingleton().AllowTalk(Id(a)); }
	// A4 leg 4d (S349): restraints with an end (Baka Tie Up's hours), the assault reset (D-A53)
	static void DeD_RestrainFor(RE::StaticFunctionTag*, RE::Actor* a, float hours, std::string src) { if (a) DeD::Downed::GetSingleton().SetRestrained(Id(a), true, src, hours); }
	static bool DeD_ResetDowned(RE::StaticFunctionTag*, RE::Actor* a, std::string why) { return a && DeD::Downed::GetSingleton().ResetDowned(Id(a), why); }

	static bool DeD_PanelPush(RE::StaticFunctionTag*, std::string_view a_moduleID, std::string_view a_json)
	{
		const std::string m(a_moduleID), j(a_json);
		return PanelHost::GetSingleton().Push(m.c_str(), j.c_str());
	}

	// Confirms a settings write to the page: {"key":..,"value":..,"ok":..,"reason":..}.
	static bool DeD_PanelSettingResult(RE::StaticFunctionTag*, std::string_view a_moduleID, std::string_view a_json)
	{
		const std::string m(a_moduleID), j(a_json);
		return PanelHost::GetSingleton().SettingResult(m.c_str(), j.c_str());
	}

	// Publishes (abOn) or withdraws a routing flag for an actor ("downed", "in_scene", ...).
	static bool DeD_PanelSetFlag(RE::StaticFunctionTag*, RE::Actor* a_actor, std::string_view a_moduleID,
		std::string_view a_flag, bool a_on)
	{
		return a_actor && PanelFlags::GetSingleton().Set(a_actor->GetFormID(), std::string(a_moduleID), std::string(a_flag), a_on);
	}

	// The interact target the panel would use now (crosshair, else nearest living actor in range); None = none.
	static RE::Actor* DeD_PanelTarget(RE::StaticFunctionTag*)
	{
		return PanelHost::PickTarget();
	}

	// S457 L4: a module opens one of its own views (layer panel/popup) with a JS call: window.<fn>('<json>').
	// Single quotes in the JSON become backticks (the Baka DLL's rule). Picks come back to <panelScript>.ViewPick.
	static bool DeD_OpenModuleView(RE::StaticFunctionTag*, RE::BSFixedString a_module, RE::BSFixedString a_view,
		RE::BSFixedString a_fn, RE::BSFixedString a_json, bool a_pause)
	{
		const std::string module = a_module.c_str() ? a_module.c_str() : "";
		const std::string view = a_view.c_str() ? a_view.c_str() : "";
		const std::string fn = a_fn.c_str() ? a_fn.c_str() : "";
		std::string json = a_json.c_str() ? a_json.c_str() : "";
		for (const char c : fn) {
			if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_')) {
				SKSE::log::warn("[DeDService][UI] OpenModuleView {}.{}: bad JS function name '{}' (S457 L4).", module, view, fn);
				return false;
			}
		}
		if (!UIHost::GetSingleton().HasView(module.c_str(), view.c_str())) {
			SKSE::log::info("[DeDService][UI] OpenModuleView {}.{}: no such view (module not installed or UI unavailable) (S457 L4).", module, view);
			return false;
		}
		for (auto& c : json) if (c == '\'') c = '\x60';
		const std::string call = fn.empty() ? std::string{} : "window." + fn + "('" + json + "')";
		const std::uint32_t flags = DeDUI::kOpenFocus | (a_pause ? DeDUI::kOpenPause : DeDUI::kOpenNone);
		SKSE::log::info("[DeDService][UI] OpenModuleView {}.{} ({} B, pause {}) (S457 L4).", module, view, json.size(), a_pause);
		SKSE::GetTaskInterface()->AddTask([module, view, call, flags]() {
			UIHost::GetSingleton().OpenView(module.c_str(), view.c_str(), call.c_str(), flags);
		});
		return true;
	}

	// S457 L4: OpenPanelAt with a mode ("picker" = the actor-bound tattoo picker), opened by the player.
	static bool DeD_OpenPanelAtMode(RE::StaticFunctionTag*, RE::BSFixedString a_module, RE::BSFixedString a_tab,
		RE::BSFixedString a_mode, RE::Actor* a_target)
	{
		if (!UIHost::GetSingleton().HasView(PanelHost::kModule, PanelHost::kView)) {
			SKSE::log::info("[DeDService][PANEL] OpenPanelAtMode: the panel view is not available (S457 L4).");
			return false;
		}
		const std::string module = a_module.c_str() ? a_module.c_str() : "";
		const std::string tab = a_tab.c_str() ? a_tab.c_str() : "";
		std::string mode = a_mode.c_str() ? a_mode.c_str() : "";
		if (mode.empty()) mode = "interact";
		if (module.empty() || !ModuleRegistry::GetSingleton().IsInstalled(module)) return false;
		const std::uint32_t targetId = a_target ? a_target->GetFormID() : 0;
		SKSE::log::info("[DeDService][PANEL] OpenPanelAtMode {}/{} mode {} on {:08X} (Papyrus) (S457 L4).", module, tab, mode, targetId);
		SKSE::GetTaskInterface()->AddTask([module, tab, mode, targetId]() {
			auto* target = targetId ? RE::TESForm::LookupByID<RE::Actor>(targetId) : nullptr;
			PanelHost::GetSingleton().OpenAt(module, tab, mode, RE::PlayerCharacter::GetSingleton(), target, true);
		});
		return true;
	}

	// S467 (S466 D1 / D3): the Director's marks, for the modules' action gates (Baka's IsEligible, GS Poses' _PoseVibe).
	static bool DeD_DirectorDirected(RE::StaticFunctionTag*, RE::Actor* a_subject) { return Director::Directed(a_subject); }
	static bool DeD_DirectorHolds(RE::StaticFunctionTag*, RE::Actor* a_a, RE::Actor* a_b) { return Director::Holds(a_a, a_b); }

	// S467 (the Baka "Ask" player-target level): a popup choice, answered as the mod event "DeD_Ask" (strArg = the asker's
	// tag, numArg = the button index) and kept for AskAnswer (S467b). S491: it opens the Framework's choice page
	// (Choice.cpp; the game's message box only when the page cannot show). Escape picks the last button.
	static bool DeD_AskChoice(RE::StaticFunctionTag*, RE::BSFixedString a_tag, RE::BSFixedString a_body, RE::BSFixedString a_buttons)
	{
		const std::string tag = a_tag.c_str() ? a_tag.c_str() : "";
		const std::string body = a_body.c_str() ? a_body.c_str() : "";
		const std::string all = a_buttons.c_str() ? a_buttons.c_str() : "";
		return Choice::Ask(tag, "", body, Choice::ParseButtons(all), -1);
	}

	// S467b: the answer to AskChoice's box: -9 = not answered yet, else the button index (-1 = no box). Read once.
	static std::int32_t DeD_AskAnswer(RE::StaticFunctionTag*, RE::BSFixedString a_tag)
	{
		return Choice::Answer(a_tag.c_str() ? a_tag.c_str() : "");
	}

	// S457 Director Mode spike (spec section 8): fire one action the Director way from the console.
	// aiMode 0 = SkyrimNet's lane with the target by name, 1 = by SkyrimNet UUID, 2 = by FormID hex, 3 = the executor.
	static bool DeD_DirectorTest(RE::StaticFunctionTag*, RE::BSFixedString a_action, RE::Actor* a_subject, RE::Actor* a_target, std::int32_t a_mode)
	{
		const std::string action = a_action.c_str() ? a_action.c_str() : "";
		const auto sid = a_subject ? a_subject->GetFormID() : 0u;
		const auto tid = a_target ? a_target->GetFormID() : 0u;
		SKSE::GetTaskInterface()->AddTask([action, sid, tid, a_mode]() {
			Director::Test(action, sid ? RE::TESForm::LookupByID<RE::Actor>(sid) : nullptr, tid ? RE::TESForm::LookupByID<RE::Actor>(tid) : nullptr, a_mode);
		});
		return !action.empty() && a_subject;
	}

	// ---------- registration ----------
	bool RegisterPapyrusFunctions(RE::BSScript::IVirtualMachine* a_vm)
	{
		SKSE::log::info("[DeDService] state natives registered without the frame wait (S461).");
		a_vm->RegisterFunction("RegisterState", kScriptName, DeD_RegisterState);
		a_vm->RegisterFunction("RemoveState", kScriptName, DeD_RemoveState);
		a_vm->RegisterFunction("RemoveTimerRule", kScriptName, DeD_RemoveTimerRule);
		a_vm->RegisterFunction("AddTimerRule", kScriptName, DeD_AddTimerRule);
		// S461: the state-store natives touch only ServiceState (locked on every access): no frame wait.
		a_vm->RegisterFunction("SetStateInt", kScriptName, DeD_SetStateInt, true);
		a_vm->RegisterFunction("SetStateFloat", kScriptName, DeD_SetStateFloat, true);
		a_vm->RegisterFunction("SetStateString", kScriptName, DeD_SetStateString, true);
		a_vm->RegisterFunction("SetStateBool", kScriptName, DeD_SetStateBool, true);
		a_vm->RegisterFunction("SetStateFormID", kScriptName, DeD_SetStateFormID, true);
		a_vm->RegisterFunction("GetStateInt", kScriptName, DeD_GetStateInt, true);
		a_vm->RegisterFunction("GetStateFloat", kScriptName, DeD_GetStateFloat, true);
		a_vm->RegisterFunction("GetStateString", kScriptName, DeD_GetStateString, true);
		a_vm->RegisterFunction("GetStateBool", kScriptName, DeD_GetStateBool, true);
		a_vm->RegisterFunction("GetStateFormID", kScriptName, DeD_GetStateFormID, true);
		a_vm->RegisterFunction("HasState", kScriptName, DeD_HasState, true);
		a_vm->RegisterFunction("ClearActorState", kScriptName, DeD_ClearActorState, true);
		a_vm->RegisterFunction("PushEvent", kScriptName, DeD_PushEvent);
		a_vm->RegisterFunction("GetActorContext", kScriptName, DeD_GetActorContext);
		a_vm->RegisterFunction("SetActorContext", kScriptName, DeD_SetActorContext);
		a_vm->RegisterFunction("InvalidateActorContext", kScriptName, DeD_InvalidateActorContext);
		a_vm->RegisterFunction("ArmActorContextCooldown", kScriptName, DeD_ArmActorContextCooldown);
		a_vm->RegisterFunction("DDNGPresent", kScriptName, DeD_DDNGPresent);
		a_vm->RegisterFunction("PanelAvailable", kScriptName, DeD_PanelAvailable);
		a_vm->RegisterFunction("PanelModuleInstalled", kScriptName, DeD_PanelModuleInstalled);
		a_vm->RegisterFunction("IsVR", kScriptName, DeD_IsVR);
		a_vm->RegisterFunction("RegisterModule", kScriptName, DeD_RegisterModule);   // S457
		a_vm->RegisterFunction("ModuleHost", kScriptName, DeD_ModuleHost);
		a_vm->RegisterFunction("ModuleActive", kScriptName, DeD_ModuleActive);
		a_vm->RegisterFunction("ModuleIDs", kScriptName, DeD_ModuleIDs);
		a_vm->RegisterFunction("SetService", kScriptName, DeD_SetService);
		a_vm->RegisterFunction("HasService", kScriptName, DeD_HasService);
		a_vm->RegisterFunction("ServiceHost", kScriptName, DeD_ServiceHost);
		a_vm->RegisterFunction("MashStart", kScriptName, DeD_MashStart);           // S453
		a_vm->RegisterFunction("MashPoll", kScriptName, DeD_MashPoll);
		a_vm->RegisterFunction("MashCancel", kScriptName, DeD_MashCancel);
		a_vm->RegisterFunction("MashPreferred", kScriptName, DeD_MashPreferred);
		a_vm->RegisterFunction("MashAvailable", kScriptName, DeD_MashAvailable);
		a_vm->RegisterFunction("OpenPanel", kScriptName, DeD_OpenPanel);
		a_vm->RegisterFunction("OpenPanelAt", kScriptName, DeD_OpenPanelAt);   // S448
		a_vm->RegisterFunction("OpenPanelAtMode", kScriptName, DeD_OpenPanelAtMode);   // S457 L4
		a_vm->RegisterFunction("OpenModuleView", kScriptName, DeD_OpenModuleView);     // S457 L4
		a_vm->RegisterFunction("DirectorTest", kScriptName, DeD_DirectorTest);         // S457 Director spike
		a_vm->RegisterFunction("DirectorDirected", kScriptName, DeD_DirectorDirected);   // S467
		a_vm->RegisterFunction("DirectorHolds", kScriptName, DeD_DirectorHolds);         // S467
		a_vm->RegisterFunction("AskChoice", kScriptName, DeD_AskChoice);                 // S467 the ask box
		a_vm->RegisterFunction("AskAnswer", kScriptName, DeD_AskAnswer);                 // S467b
		RegisterModuleSignalNatives(a_vm);   // S523: item watch + alias jobs (ModuleSignals.cpp)
		RegisterSlaveTatsNatives(a_vm);   // S457 L4: the SlaveTats module natives (SlaveTatsNative.cpp)
		RegisterBodyChartNatives(a_vm);   // S520: the body charts ledger + chart JSON (BodyChart.cpp)
		a_vm->RegisterFunction("PanelPush", kScriptName, DeD_PanelPush);
		a_vm->RegisterFunction("PanelSettingResult", kScriptName, DeD_PanelSettingResult);
		a_vm->RegisterFunction("PanelSetFlag", kScriptName, DeD_PanelSetFlag);
		a_vm->RegisterFunction("PanelTarget", kScriptName, DeD_PanelTarget);
		a_vm->RegisterFunction("PreviewAvailable", kScriptName, DeD_PreviewAvailable);
		a_vm->RegisterFunction("PreviewRefresh", kScriptName, DeD_PreviewRefresh);
		a_vm->RegisterFunction("PreviewDress", kScriptName, DeD_PreviewDress);   // S331
		// A3b leg 1 (S338): the DeD Downed state
		a_vm->RegisterFunction("IsDowned", kScriptName, DeD_IsDowned);
		a_vm->RegisterFunction("IsPacified", kScriptName, DeD_IsPacified);
		a_vm->RegisterFunction("GetDownedPhase", kScriptName, DeD_GetDownedPhase);
		a_vm->RegisterFunction("GetDownedActors", kScriptName, DeD_GetDownedActors);
		a_vm->RegisterFunction("GetPacifiedActors", kScriptName, DeD_GetPacifiedActors);
		a_vm->RegisterFunction("DownActor", kScriptName, DeD_DownActor);
		a_vm->RegisterFunction("RecoverActor", kScriptName, DeD_RecoverActor);
		a_vm->RegisterFunction("ReleaseActor", kScriptName, DeD_ReleaseActor);
		a_vm->RegisterFunction("PanicRelease", kScriptName, DeD_PanicRelease);   // S369 Y5
		a_vm->RegisterFunction("GetRecordAggression", kScriptName, DeD_GetRecordAggression);   // S381 AE6
		a_vm->RegisterFunction("IsPerson", kScriptName, DeD_IsPerson);   // S458 the skeleton rule
		a_vm->RegisterFunction("SkeletonClass", kScriptName, DeD_SkeletonClass);   // S458
		SKSE::log::info("[DeDService] IsPerson registered: the skeleton rule (S458).");
		a_vm->RegisterFunction("GetDownKind", kScriptName, DeD_GetDownKind);           // S374
		a_vm->RegisterFunction("GetEncounterRole", kScriptName, DeD_GetEncounterRole); // S374
		a_vm->RegisterFunction("IsRoleDecoratorNative", kScriptName, DeD_IsRoleDecoratorNative); // S409
		a_vm->RegisterFunction("IsPairDecoratorNative", kScriptName, DeD_IsPairDecoratorNative); // S451
		a_vm->RegisterFunction("DefeatPairAllowed", kScriptName, DeD_DefeatPairAllowed);         // S451
		a_vm->RegisterFunction("DefeatLaneOpen", kScriptName, DeD_DefeatLaneOpen);               // S451
		a_vm->RegisterFunction("PersonSex", kScriptName, DeD_PersonSex);                         // S544
		a_vm->RegisterFunction("PairAllowed", kScriptName, DeD_PairAllowed);
		a_vm->RegisterFunction("PairOpen", kScriptName, DeD_PairOpen);
		a_vm->RegisterFunction("WhoAllowed", kScriptName, DeD_WhoAllowed);
		a_vm->RegisterFunction("PairName", kScriptName, DeD_PairName);
		a_vm->RegisterFunction("PairWords", kScriptName, DeD_PairWords);
		a_vm->RegisterFunction("GenderGet", kScriptName, DeD_GenderGet);
		a_vm->RegisterFunction("GenderSet", kScriptName, DeD_GenderSet);
		a_vm->RegisterFunction("ScenePacifyBegin", kScriptName, DeD_ScenePacifyBegin);
		a_vm->RegisterFunction("ScenePacifyEnd", kScriptName, DeD_ScenePacifyEnd);
		a_vm->RegisterFunction("SetRestrained", kScriptName, DeD_SetRestrained);
		a_vm->RegisterFunction("IsRestrained", kScriptName, DeD_IsRestrained);
		a_vm->RegisterFunction("SetNonViolent", kScriptName, DeD_SetNonViolent);
		a_vm->RegisterFunction("IsNonViolent", kScriptName, DeD_IsNonViolent);
		a_vm->RegisterFunction("GetDownedTimeLeft", kScriptName, DeD_GetDownedTimeLeft);
		a_vm->RegisterFunction("GetDownedAggressor", kScriptName, DeD_GetDownedAggressor);
		a_vm->RegisterFunction("IsDownedModuleActive", kScriptName, DeD_IsDownedModuleActive);
		a_vm->RegisterFunction("IsDownedMigrated", kScriptName, DeD_IsDownedMigrated);
		a_vm->RegisterFunction("SetDownedMigrated", kScriptName, DeD_SetDownedMigrated);
		a_vm->RegisterFunction("SetAcheronProcessing", kScriptName, DeD_SetAcheronProcessing);
		a_vm->RegisterFunction("UseHelpUpHealing", kScriptName, DeD_UseHelpUpHealing);
		a_vm->RegisterFunction("HasHelpUpHealing", kScriptName, DeD_HasHelpUpHealing);
		a_vm->RegisterFunction("GetHelpUpHealingName", kScriptName, DeD_GetHelpUpHealingName);
		a_vm->RegisterFunction("GiveHelpUpHealing", kScriptName, DeD_GiveHelpUpHealing);   // S363
		a_vm->RegisterFunction("DownedKillMove", kScriptName, DeD_DownedKillMove);
		a_vm->RegisterFunction("IsUnderRoof", kScriptName, DeD_IsUnderRoof);   // S365 G2
		a_vm->RegisterFunction("AllowDownedTalk", kScriptName, DeD_AllowDownedTalk);
		a_vm->RegisterFunction("RestrainFor", kScriptName, DeD_RestrainFor);
		a_vm->RegisterFunction("ResetDowned", kScriptName, DeD_ResetDowned);
		a_vm->RegisterFunction("AmbientSceneVerdict", kScriptName, DeD_AmbientSceneVerdict);   // S538
		a_vm->RegisterFunction("FreeFromSmallTalk", kScriptName, DeD_FreeFromSmallTalk);        // S547
		a_vm->RegisterFunction("HoldFromSmallTalk", kScriptName, DeD_HoldFromSmallTalk, true);   // S547: a locked set, no frame wait
		a_vm->RegisterFunction("GetPlaySeconds", kScriptName, DeD_GetPlaySeconds, true);   // S413; S499: an atomic read, no frame wait
		a_vm->RegisterFunction("HoldEffect", kScriptName, DeD_HoldEffect);           // S413
		a_vm->RegisterFunction("DomSetting", kScriptName, DeD_DomSetting, true);   // S478
		a_vm->RegisterFunction("DomSetTrait", kScriptName, DeD_DomSetTrait, true);
		a_vm->RegisterFunction("DomOn", kScriptName, DeD_DomOn, true);
		a_vm->RegisterFunction("DomScore", kScriptName, DeD_DomScore);
		a_vm->RegisterFunction("DomEdge", kScriptName, DeD_DomEdge);
		a_vm->RegisterFunction("DomWord", kScriptName, DeD_DomWord);
		a_vm->RegisterFunction("DomFeelsStronger", kScriptName, DeD_DomFeelsStronger);
		a_vm->RegisterFunction("DomDescribe", kScriptName, DeD_DomDescribe);
		SKSE::log::info("[DeDService] Papyrus functions registered (76).");
		return true;
	}
}
