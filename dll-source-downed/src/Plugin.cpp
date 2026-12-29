// DeDDowned.dll -- the DeD Downed module's engine side (A3b leg 2, S339). Spec: docs/specs/ded-downed-a2-spec.md
// (sections 3, 4, 6, 10, 18). All state lives in DeDService (DeDDowned_API.h); this DLL only hooks the engine and
// writes through that API. With Acheron installed it waits until Acheron's own "Enabled" toggle is off (D-A58, S342;
// DeD_MCM reports it each reload); it disarms when DeDService is missing.
//   H1/H2  Actor::HandleHealthDamage (0x104, NPC + player vtables): it runs after the health change and before the
//          engine processes death / essential bleedout (A3a). A blow from an actor that leaves a humanoid at <= 0 health
//          is rolled (Player / Companions / NPCs); pass -> health back to 1, Downed. A blow on a Downed actor is the
//          second blow: absorbed in the grace window, when protected, or from a companion; otherwise it kills.
//   H3     Character::UpdateCombat (0xE4): a pacified actor drops combat; an actor whose target is pacified drops it.
//   H4     PlayerCharacter::Update (0xAD): drives DeDService's timers (pauses with the game).
//   H5     TESNPC::Activate (0x37): the player activating a Downed actor opens the DeD panel on them instead of talking.
//   H6     TESObjectLoadedEvent: a Downed actor's pose is re-applied when its 3D loads.
//   Poses: vanilla bleedout graph events WITHOUT the engine's bleedout state (D-A52: LoreRim's Press E to Heal
//   Followers only offers itself on IsBleedingOut, so it never doubles DeD's Help Up).
// Leg 3 (S340): the module's own DeD panel section (status + settings, saved per save in DeDService's DWND) and the
// one-shot Acheron migration (spec 14: player controls here, SNAcheron.* keys by DeD_MCM). Log: SKSE\DeDDowned.log.
// ASCII only.
#include "PCH.h"
extern "C" __declspec(dllimport) short __stdcall GetAsyncKeyState(int);           // S537: a held key Windows says is up
extern "C" __declspec(dllimport) unsigned int __stdcall MapVirtualKeyW(unsigned int, unsigned int);
#include "Skeleton.h"   // S458
#include "Utf8Safe.h"   // S380 A2
#include "DeDPairing.h"   // S451: who with whom

#include <atomic>
#include <chrono>
#include <deque>
#include <fstream>
#include <cstring>
#include <mutex>
#include <random>
#include <shared_mutex>
#include <thread>
#include <unordered_map>
#include <unordered_set>

#include <nlohmann/json.hpp>
#include <spdlog/sinks/basic_file_sink.h>

#include "DeDDowned_API.h"
#include "DeDUI_API.h"
#include "DeDChoice_API.h"   // S491: the shared DeD choice popup
#include "PublicAPI.h"   // SkyrimNet public API (MIT, external/skyrimnet), S347: decisions + prompts

namespace
{
	constexpr auto kTag = "[DeDDowned]";

	// ---- settings (spec defaults: D-A28 chances, D-A17 grace, 6.1 durations, D-A44 companions) ----
	struct Settings
	{
		int   chancePlayer = 100;
		int   chanceCompanion = 100;
		int   chanceNPC = 50;
		float graceSeconds = 1.5f;
		bool  downedProtected = false;        // "Downed actors are protected"
		bool  companionsMayFinish = false;    // "Companions may finish downed enemies"
		float downedSeconds = 180.0f;    // S383 (user: 3 minutes held in the downed state, 2 minutes pacified)
		float pacifiedSeconds = 120.0f;
	} g_set;

	const DeDDowned::Api1* g_api = nullptr;
	const DeDUI::Api2*     g_ui = nullptr;
	bool                   g_armed = false;
	RE::TESFaction*        g_slFaction = nullptr;
	RE::TESFaction*        g_osFaction = nullptr;
	RE::TESFaction*        g_followerFaction = nullptr;

	std::mutex                               g_mx;
	std::unordered_map<std::uint32_t, float> g_downAt;   // real seconds when the module downed it (second-blow grace)
	std::unordered_set<std::uint32_t>        g_posed;    // actors the module put in the downed pose
	std::unordered_set<std::uint32_t>        g_recovering;   // S343 (D-A59): Recovering NPCs held under 30% health
	std::unordered_map<std::uint32_t, float> g_downHp;       // S345 (D-A60): a Downed actor's health at the last check
	std::mt19937                             g_rng{ std::random_device{}() };
	thread_local bool                        t_inHook = false;
	bool                                     g_acheron = false;   // Acheron installed (S342)
	std::atomic<bool>                        g_encounter{ false }; // S346 (spec 19.2): victors interacting with a downed player

	// S342 (D-A58): the hooks act only while DeDService says so (Acheron absent, or installed with its toggle off).
	// S384 (user ruling: "we should have a master switch that toggles the module on and off. If there are any problems
	// the player can turn it off temporarily"): module.on. Off = every hook passes through, everything held is released,
	// and DeDService reports the module inactive, so Baka falls back to its own downed handling.
	bool  g_moduleOn = true;
	bool  g_moduleOffPending = false;   // S388 A1: switched off while the "after" runs - done once it is over
	void  NotePartyAction(std::uint32_t a_target, const char* a_what);   // below (S388: beaten enemies wait for the party)
	void  EnemyHoldTick();
	void  EnemyHoldClear(const char* a_why);
	void  VictorWatchTick();                                   // below (S389: the victors stay and watch)
	void  FellowHelpReset(const char* a_why);                  // below (S405: fellows help their own up)
	void  FellowHelpTick();
	bool  AnyPending();                                        // below (keep-going answers outstanding)
	// S392: the S391 victor calm (Aggression 0 for the encounter) is gone again - an unaggressive actor reads as no enemy
	// to DeD's own fight checks (WouldAttack), and calmed enemies did not fight back before (S363 J3, the Downed test, Baka's
	// aggressor bond C1 / C2). In its place: the leash (VictorWatchTick) and, after "where you fell", the wake grace.
	float g_wakeGraceUntil = 0.0f;                             // S392: the player goes unseen until then (where you fell)
	std::vector<RE::Actor*> ThirdPartyNow(RE::PlayerCharacter* a_pc);   // below (S391)
	void  VictorWatchOff(std::uint32_t a_id, const char* a_why);
	void  VictorWatchClear(const char* a_why);
	float g_dhlpSince = 0.0f;    // S386: when a captivity mod's stand-down began (0 = none this session)
	float g_noticeAt = 0.0f;     // S386: when the other-defeat-mods notice is due (0 = none)
	bool Active() { return g_armed && g_moduleOn && g_api && g_api->IsModuleActive(); }

	float Now()
	{
		static const auto start = std::chrono::steady_clock::now();
		return std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
	}

	std::string Name(RE::TESObjectREFR* a_ref)
	{
		if (!a_ref) return "none";
		const char* n = a_ref->GetDisplayFullName();
		return std::format("{} ({:08X})", (n && *n) ? n : "?", a_ref->GetFormID());
	}

	float Health(RE::Actor* a_actor) { return a_actor->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth); }

	bool IsHumanoid(RE::Actor* a_actor) { return DeD::IsPerson(a_actor); }   // S458: the skeleton rule (Skeleton.h), else ActorTypeNPC

	// S363 H1 (test 3: Ronja back up at full health ~25 ms after every down): a protected / essential actor in the
	// engine's own bleedout gets up - healed - as soon as its combat ends, and DeD stops a downed actor's combat. The
	// engine's "no bleedout recovery" flag (Papyrus SetNoBleedoutRecovery; vanilla brawls and LoreRim Respawn use it to
	// keep a loser down) stays set while DeD holds the actor down.
	void SetNoRecovery(RE::Actor* a_actor, bool a_on)
	{
		auto& f = a_actor->GetActorRuntimeData().boolFlags;
		if (a_on)
			f.set(RE::Actor::BOOL_FLAGS::kNoBleedoutRecovery);
		else
			f.reset(RE::Actor::BOOL_FLAGS::kNoBleedoutRecovery);
	}

	bool InScene(RE::Actor* a_actor)
	{
		return (g_slFaction && a_actor->IsInFaction(g_slFaction)) || (g_osFaction && a_actor->IsInFaction(g_osFaction));
	}

	// S519g (a) (the [REV-287] kit run: Sigrid's harass on a downed bandit - DeD put the bandit back in the bleedout pose
	// every 2-3 s and the harass animation stumbled): Baka says when a pair animation starts and ends on someone
	// (ModEvent DeD_BakaPairBusy, 1 / 0); while it plays DeD does not re-pose them. 120 s at most, in case the end is lost.
	std::mutex                               g_bakaBusyMx;
	std::unordered_map<std::uint32_t, float> g_bakaBusy;   // actor -> real time the animation started
	float Now();                                          // below
	bool BakaBusy(std::uint32_t a_id)
	{
		std::lock_guard lk(g_bakaBusyMx);
		const auto it = g_bakaBusy.find(a_id);
		if (it == g_bakaBusy.end()) return false;
		if (Now() - it->second > 120.0f) {
			g_bakaBusy.erase(it);
			return false;
		}
		return true;
	}

	// ---- S363 diagnostics (LOG ONLY; docs/workstreams/ded-downed-hardening-requests.md B3-B5). Three open questions:
	// (1) why a downed actor still dies ~2 s later with no second blow (suspect: MiddleHighProcessData::killQueued set
	// by the engine's damage path before H1/H2 restore health, or a kill move), (2) why an essential player (LoreRim
	// Respawn) sometimes gets no ROLL at all, (3) why DeD_Downed sometimes never poses the actor. Own mutex: these run
	// inside hooks and sinks that may already hold g_mx.
	std::mutex                               g_diagMx;
	std::unordered_map<std::uint32_t, int>   g_diagLines;   // DIAG HHD lines per actor (reset at each ROLL)
	std::unordered_map<std::uint32_t, float> g_diagWatch;   // actor -> real time the 6 s per-frame watch started
	std::unordered_map<std::uint32_t, float> g_diagLast;    // actor -> last WATCH sample

	bool DiagBudget(std::uint32_t a_id)
	{
		std::lock_guard lk(g_diagMx);
		return ++g_diagLines[a_id] <= 60;
	}

	void DiagStartWatch(std::uint32_t a_id)
	{
		std::lock_guard lk(g_diagMx);
		g_diagWatch.try_emplace(a_id, Now());
	}

	bool DiagWatched(std::uint32_t a_id)
	{
		std::lock_guard lk(g_diagMx);
		return g_diagWatch.contains(a_id);
	}

	// life: 0 alive, 1 dying, 2 dead, 3 unconscious, 4 reanimate, 5 recycle, 6 restrained, 7 essential down, 8 bleedout.
	// kq / dk: MiddleHighProcessData::killQueued / inDeferredKill (-1 = no middle-high process). km: in a kill move.
	std::string DiagState(RE::Actor* a)
	{
		if (!a) return "none";
		const auto* mh = a->GetMiddleHighProcess();
		const auto* st = a->AsActorState();
		return std::format("hp={:.1f} life={} dead={} bleed={} ess={} prot={} kq={} dk={} km={}", Health(a),
			st ? static_cast<int>(st->GetLifeState()) : -1, a->IsDead(), st && st->IsBleedingOut(), a->IsEssential(),
			a->IsProtected(), mh ? static_cast<int>(mh->killQueued) : -1, mh ? static_cast<int>(mh->inDeferredKill) : -1,
			a->IsInKillMove());
	}

	bool DiagAlive(RE::Actor* a)
	{
		const auto* st = a->AsActorState();
		return st && st->GetLifeState() == RE::ACTOR_LIFE_STATE::kAlive;
	}

	// ---- S363 fixes (spec docs/specs/ded-downed-hardening-spec.md v0.2) ----
	// Who last hit whom: TESHitEvent fires before the damage lands (A3a spike), so the pre-damage catch (F1a) knows the
	// attacker even though CheckClampDamageModifier has no attacker argument; lingering spell ticks carry no attacker.
	struct LastHit
	{
		std::uint32_t by = 0;
		float         at = 0.0f;
	};
	std::mutex                                 g_hitMx;
	std::unordered_map<std::uint32_t, LastHit> g_lastHit;   // victim -> last actor that hit it
	std::unordered_map<std::uint32_t, float>   g_decided;   // victim -> when the pre-damage catch last decided (H1/H2 skip)
	thread_local bool                          t_selfDamage = false;   // our own health writes pass the clamp untouched

	struct SelfDamage
	{
		SelfDamage() { t_selfDamage = true; }
		~SelfDamage() { t_selfDamage = false; }
	};

	void NoteHit(std::uint32_t a_target, std::uint32_t a_by)
	{
		std::lock_guard lk(g_hitMx);
		g_lastHit[a_target] = { a_by, Now() };
	}

	// ---- S381 AE1 (a tester's logs: twelve bandits fought, two became victors - hostility was read at one instant,
	// after DeD's own COMBAT-END, in a list whose bandits are not faction-hostile; Baka's calm left "nobody near"): the
	// fight roster. Everyone seen fighting the party (a combat target on the player or a companion, a hostile hit on
	// one, the aggressor of a party member's down) is noted. A note counts for 180 s, and for as long as the player
	// lies down.
	std::mutex                               g_foeMx;
	std::unordered_map<std::uint32_t, float> g_foes;                   // actor -> last seen fighting the party
	std::atomic<float>                       g_partyDownAt{ 0.0f };    // when the player went down (0 = up)
	constexpr float                          kFoeWindow = 180.0f;

	bool NoteFoe(std::uint32_t a_id)   // true when newly on the roster
	{
		if (!a_id || a_id == 0x14) return false;
		std::lock_guard lk(g_foeMx);
		const float now = Now();
		if (g_foes.size() > 96) std::erase_if(g_foes, [now](const auto& kv) { return now - kv.second > 900.0f; });
		const auto it = g_foes.find(a_id);
		const bool fresh = it == g_foes.end() || now - it->second > kFoeWindow;
		g_foes[a_id] = now;
		return fresh;
	}

	bool IsFoe(std::uint32_t a_id)
	{
		std::lock_guard lk(g_foeMx);
		const auto it = g_foes.find(a_id);
		if (it == g_foes.end()) return false;
		const float downAt = g_partyDownAt.load();
		return Now() - it->second <= kFoeWindow || (downAt > 0.0f && it->second >= downAt - kFoeWindow);
	}

	// S388: everyone on the fight roster of the current down
	std::vector<std::uint32_t> RosterNow()
	{
		std::lock_guard lk(g_foeMx);
		std::vector<std::uint32_t> out;
		const float downAt = g_partyDownAt.load(), now = Now();
		for (const auto& [id, at] : g_foes)
			if (now - at <= kFoeWindow || (downAt > 0.0f && at >= downAt - kFoeWindow)) out.push_back(id);
		return out;
	}

	std::size_t ClearFoes()
	{
		std::lock_guard lk(g_foeMx);
		const auto n = g_foes.size();
		g_foes.clear();
		return n;
	}

	// the actor that hit a_victim within a_window seconds, else its combat target (lingering damage in a fight)
	RE::Actor* RecentAttacker(RE::Actor* a_victim, float a_window)
	{
		std::uint32_t by = 0;
		{
			std::lock_guard lk(g_hitMx);
			if (const auto it = g_lastHit.find(a_victim->GetFormID()); it != g_lastHit.end() && Now() - it->second.at <= a_window)
				by = it->second.by;
		}
		auto* a = by ? RE::TESForm::LookupByID<RE::Actor>(by) : nullptr;
		if (a && a != a_victim && !a->IsDead()) return a;
		if (a_victim->IsInCombat()) {
			auto t = a_victim->GetActorRuntimeData().currentCombatTarget.get();
			if (t && t.get() != a_victim && !t->IsDead()) return t.get();
		}
		return nullptr;
	}

	void MarkDecided(std::uint32_t a_id)
	{
		std::lock_guard lk(g_hitMx);
		g_decided[a_id] = Now();
	}

	bool DecidedRecently(std::uint32_t a_id)
	{
		std::lock_guard lk(g_hitMx);
		const auto it = g_decided.find(a_id);
		return it != g_decided.end() && Now() - it->second < 0.5f;
	}

	// S375 the Downed test's quiet mode; S516: the harness is gone, so it is never on (the branches it guarded stay dead)
	constexpr bool g_testQuiet = false;
	std::atomic<bool> g_bakaUpgraded{ false };   // S398: a Baka down became a party defeat - the encounter may start
	const std::string g_testAct = "threaten";   // S516: dead with the quiet mode
	const std::string g_testSpoils;             // S516: dead with the quiet mode
	bool g_turnWaiting = false;  // S376 AB5: the next turn waits for its victors to stop fighting
	// S583 (the game froze 0.7 s after the escape key ended a running scene: the scene, four stand-ups and the released
	// attackers all in one frame): the escape waits here until the scene has let everyone go
	struct EscapeWait
	{
		bool        on = false;
		bool        baka = false;       // a pure Baka down
		float       ran = 0.0f;         // game seconds since the scene was told to stop
		float       clear = 0.0f;       // game seconds with nobody of the party in a scene
		float       last = 0.0f;
	} g_esc;
	int  g_redowns = 0;          // S374 AA1: re-downs this encounter (capped)
	bool g_ownRecover = false;   // S374 AA1: DeDDowned's own stand-ups (EndEncounter) pass the re-down guard

	bool IsCompanion(RE::Actor* a_actor)
	{
		return a_actor && !a_actor->IsPlayerRef() &&
		       (a_actor->IsPlayerTeammate() || (g_followerFaction && a_actor->IsInFaction(g_followerFaction)));
	}

	// ---- S374 (spec 27): who owns a down ----
	// 27.5 brawls are not ours: the vanilla brawl quest (DGIntimidateQuest, Brawl Bugs CE keeps it) with either actor in
	// its aliases, or (belt, D-27c) an unarmed blow between two actors who are not hostile to each other and not in
	// combat with anyone else.
	RE::TESQuest* g_brawlQuest = nullptr;

	bool InQuestAliases(RE::Actor* a_actor, RE::TESQuest* a_quest)
	{
		if (!a_actor || !a_quest || !a_quest->IsRunning()) return false;
		auto* xa = a_actor->extraList.GetByType<RE::ExtraAliasInstanceArray>();
		if (!xa) return false;
		RE::BSReadLockGuard lk(xa->lock);
		for (auto* d : xa->aliases)
			if (d && d->quest == a_quest) return true;
		return false;
	}

	bool Unarmed(RE::Actor* a_actor)
	{
		for (const bool left : { false, true }) {
			auto* o = a_actor->GetEquippedObject(left);
			auto* w = o ? o->As<RE::TESObjectWEAP>() : nullptr;
			if (o && (!w || w->GetWeaponType() != RE::WEAPON_TYPE::kHandToHandMelee)) return false;
		}
		return true;
	}

	bool IsBrawl(RE::Actor* a_victim, RE::Actor* a_attacker)
	{
		if (!a_victim || !a_attacker) return false;
		if (g_brawlQuest && (InQuestAliases(a_victim, g_brawlQuest) || InQuestAliases(a_attacker, g_brawlQuest))) return true;
		if (a_attacker->IsHostileToActor(a_victim) || a_victim->IsHostileToActor(a_attacker) || !Unarmed(a_attacker)) return false;
		for (auto* x : { a_victim, a_attacker }) {   // a fistfight between these two only
			if (!x->IsInCombat()) continue;
			const auto t = x->GetActorRuntimeData().currentCombatTarget.get();
			if (t && t.get() != a_victim && t.get() != a_attacker) return false;
		}
		return true;
	}

	// 27.3 the fight tracker: a fight is going on for an actor when it is in combat, or a hostile hit it / it hit someone
	// within the last 10 s (the hits come from the HitSink's g_lastHit; brawl hits are never noted).
	bool FightGoingOn(RE::Actor* a_actor)
	{
		if (!a_actor) return false;
		if (a_actor->IsInCombat()) return true;
		const auto id = a_actor->GetFormID();
		std::lock_guard lk(g_hitMx);
		for (const auto& [victim, hit] : g_lastHit) {
			if (Now() - hit.at > 10.0f || (victim != id && hit.by != id)) continue;
			auto* other = RE::TESForm::LookupByID<RE::Actor>(victim == id ? hit.by : victim);
			if (other && other != a_actor && (other->IsHostileToActor(a_actor) || other->IsInCombat())) return true;
		}
		return false;
	}

	// S378 AD2 / AD3 (the third test run: a bandit that attacks through its aggression is not faction-hostile, so its
	// blow on a Baka-downed player was not an enemy's, and a bandit third party that beat the victors "rescued" you):
	// a_actor would attack a_target when the engine says hostile, or by the Creation Kit's aggression rule on its fight
	// reaction to a_target (1 attacks enemies, 2 enemies and neutrals, 3 anyone). Never a companion, the player, the
	// dead or a non-violent actor.
	bool WouldAttack(RE::Actor* a_actor, RE::Actor* a_target)
	{
		if (!a_actor || !a_target || a_actor == a_target || a_actor->IsPlayerRef() || a_actor->IsDead() || IsCompanion(a_actor)) return false;
		if (g_api && g_api->IsNonViolent && g_api->IsNonViolent(a_actor->GetFormID())) return false;
		if (a_actor->IsHostileToActor(a_target)) return true;
		const float ag = a_actor->AsActorValueOwner()->GetActorValue(RE::ActorValue::kAggression);
		if (ag < 0.5f) return false;
		if (ag >= 2.5f) return true;
		const auto r = a_actor->GetFactionReaction(a_target);
		if (r == RE::FIGHT_REACTION::kEnemy) return true;
		return ag >= 1.5f && r == RE::FIGHT_REACTION::kNeutral;
	}

	// S381 AE1: a hit on a party member by someone outside the party who is fighting them
	void NoteFoeHit(RE::Actor* a_victim, RE::Actor* a_by)
	{
		if (!a_victim || !a_by || a_by->IsPlayerRef() || IsCompanion(a_by) || a_by->IsDead()) return;
		if (!a_victim->IsPlayerRef() && !IsCompanion(a_victim)) return;
		const auto ct = a_by->IsInCombat() ? a_by->GetActorRuntimeData().currentCombatTarget.get() : RE::NiPointer<RE::Actor>();
		if (!(ct && ct.get() == a_victim) && !a_by->IsHostileToActor(a_victim) && !WouldAttack(a_by, a_victim)) return;
		if (NoteFoe(a_by->GetFormID()))
			SKSE::log::info("[DeDDowned] ROSTER {:08X}: on the fight roster (a hit on {:08X}) (AE1).", a_by->GetFormID(), a_victim->GetFormID());
	}

	std::string KindOf(std::uint32_t a_id)
	{
		if (!g_api || !g_api->GetDownKind) return {};
		char b[16]{};
		g_api->GetDownKind(a_id, b, sizeof(b));
		return b;
	}

	std::string RoleOf(std::uint32_t a_id)
	{
		if (!g_api || !g_api->GetEncounterRole) return {};
		char b[16]{};
		g_api->GetEncounterRole(a_id, b, sizeof(b));
		return b;
	}

	void SetRole(std::uint32_t a_id, const char* a_role)
	{
		if (g_api && g_api->SetEncounterRole) g_api->SetEncounterRole(a_id, a_role);
	}

	void ClearRoster()
	{
		if (g_api && g_api->ClearRoster) g_api->ClearRoster();
	}

	void SendModEvent(const char* a_name, RE::TESForm* a_sender, const std::string& a_str)
	{
		if (auto* src = SKSE::GetModCallbackEventSource()) {
			SKSE::ModCallbackEvent ev{ RE::BSFixedString(a_name), RE::BSFixedString(a_str.c_str()), 0.0f, a_sender };
			src->SendEvent(&ev);
		}
	}

	void RestoreToFloor(RE::Actor* a_actor)
	{
		const float h = Health(a_actor);
		if (h < 1.0f) a_actor->AsActorValueOwner()->RestoreActorValue(RE::ActorValue::kHealth, 1.0f - h);
		// S363 (F1c backstop): the engine's HandleHealthDamage queues the kill before H1/H2 can restore health (smoke test:
		// kq 0 -> 1 on every lethal call), so a restore alone still ends in death / the engine's bleedout. Undo the queue.
		if (auto* mh = a_actor->GetMiddleHighProcess(); mh && mh->killQueued) {
			mh->killQueued = false;
			SKSE::log::info("{} KILL-UNQUEUED {}: the engine's queued kill cleared after the restore (F1c backstop, deferred={}).",
				kTag, Name(a_actor), mh->inDeferredKill);
		}
	}

	// ---- S463 lingering harm (a user: downed by a Falmer, back up, then dead of poison; user: "consider magic effects and
	// other damage types from items or foods"). F4 ended such effects only at the moment of a down; whatever landed during
	// the down (the down absorbs the damage, the effect stays) resumed when the person stood, and a lethal tick with no
	// fresh attacker took the vanilla "fall, trap" path. Now the harm ends again when a down ends, the party has a 12 s
	// stand guard, rolling damage never kills the party nor finishes a downed person, and for anyone else the effect's
	// caster counts as the attacker.
	// Harm: an active effect - not an ability, a disease or DeD's own - flagged hostile or detrimental that works on health
	// (a value / dual value / peak value modifier, an absorb, a scripted effect): poisons, spell and enchantment damage over
	// time, a cloak's ticks, harmful foods and ingredients (self-cast).
	bool IsHarm(RE::ActiveEffect* a_e)
	{
		const auto* b = a_e ? a_e->GetBaseObject() : nullptr;
		if (!b || !(b->IsDetrimental() || b->IsHostile())) return false;
		if (auto* sp = a_e->spell) {
			const auto t = sp->GetSpellType();
			if (t == RE::MagicSystem::SpellType::kAbility || t == RE::MagicSystem::SpellType::kDisease) return false;
			if (const auto* f = sp->GetFile(0); f && !_stricmp(std::string(f->GetFilename()).c_str(), "DeD_Framework.esp")) return false;
		}
		using A = RE::EffectSetting::Archetype;
		const auto arch = b->GetArchetype();
		const bool onHealth = b->data.primaryAV == RE::ActorValue::kHealth ||
			(arch == A::kDualValueModifier && b->data.secondaryAV == RE::ActorValue::kHealth);
		return onHealth && (arch == A::kValueModifier || arch == A::kDualValueModifier || arch == A::kPeakValueModifier ||
			arch == A::kAbsorb || arch == A::kScript);
	}

	std::string HarmName(RE::ActiveEffect* a_e)
	{
		const char* n = a_e && a_e->spell ? a_e->spell->GetFullName() : nullptr;
		if (!n || !*n) n = a_e && a_e->GetBaseObject() ? a_e->GetBaseObject()->GetFullName() : nullptr;
		return (n && *n) ? n : "an unnamed effect";
	}

	// the first harm working on the actor: its caster (the actor itself for a food; none for some scripted harm) and name.
	// Reads only (callable from the damage path); ending effects goes through QueueDispelHarm.
	bool HarmOn(RE::Actor* a_actor, RE::Actor** a_caster = nullptr, std::string* a_what = nullptr)
	{
		auto* mt = a_actor ? a_actor->AsMagicTarget() : nullptr;
		if (!mt) return false;
		bool found = false;
		mt->VisitActiveEffects([&](RE::ActiveEffect* a_e) {
			if (!IsHarm(a_e)) return RE::BSContainer::ForEachResult::kContinue;
			found = true;
			if (a_caster) {
				auto c = a_e->caster.get();
				*a_caster = c ? c.get() : nullptr;
			}
			if (a_what) *a_what = HarmName(a_e);
			return RE::BSContainer::ForEachResult::kStop;
		});
		return found;
	}

	// ends every harm on the actor (main thread); the count, and their names in a_names
	int DispelHarm(RE::Actor* a_actor, std::string* a_names = nullptr)
	{
		auto* mt = a_actor ? a_actor->AsMagicTarget() : nullptr;
		if (!mt) return 0;
		std::vector<RE::ActiveEffect*> harm;
		mt->VisitActiveEffects([&](RE::ActiveEffect* a_e) {
			if (IsHarm(a_e)) harm.push_back(a_e);
			return RE::BSContainer::ForEachResult::kContinue;
		});
		for (auto* e : harm) {
			if (a_names && a_names->size() < 160) *a_names += (a_names->empty() ? "" : ", ") + HarmName(e);
			e->Dispel(true);
		}
		return static_cast<int>(harm.size());
	}

	void QueueDispelHarm(std::uint32_t a_id, const char* a_why)
	{
		const std::string why = a_why;
		SKSE::GetTaskInterface()->AddTask([a_id, why]() {
			auto* a = RE::TESForm::LookupByID<RE::Actor>(a_id);
			if (!a || a->IsDead()) return;
			std::string names;
			if (const int n = DispelHarm(a, &names); n > 0)
				SKSE::log::info("{} DISPEL {}: {} harmful effect(s) on health ended ({}): {} (S463).", kTag, Name(a), n, why, names);
		});
	}

	// the 12 s stand guard: the player or a companion just up from a down
	std::mutex                               g_standMx;
	std::unordered_map<std::uint32_t, float> g_standUntil;

	void ArmStandGuard(RE::Actor* a_actor, const char* a_why)
	{
		if (!a_actor) return;
		{
			std::lock_guard lk(g_standMx);
			g_standUntil[a_actor->GetFormID()] = Now() + 12.0f;
		}
		SKSE::log::info("{} STAND-GUARD {}: up ({}) - nothing takes them below 1 health for 12 s (S463).", kTag, Name(a_actor), a_why);
	}

	bool StandGuard(std::uint32_t a_id)
	{
		std::lock_guard lk(g_standMx);
		const auto it = g_standUntil.find(a_id);
		return it != g_standUntil.end() && Now() < it->second;
	}

	// a blow (TESHitEvent) landed on the actor within a_window seconds - lingering ticks raise no hit
	bool FreshHit(std::uint32_t a_id, float a_window)
	{
		std::lock_guard lk(g_hitMx);
		const auto it = g_lastHit.find(a_id);
		return it != g_lastHit.end() && Now() - it->second.at <= a_window;
	}

	// the end of a down: the harm ends again; the party gets the stand guard
	void DownEnded(RE::Actor* a_actor, const char* a_why)
	{
		if (!a_actor || a_actor->IsDead()) return;
		QueueDispelHarm(a_actor->GetFormID(), a_why);
		if (a_actor->IsPlayerRef() || IsCompanion(a_actor)) ArmStandGuard(a_actor, a_why);
	}

	// ---- settings (leg 3): per save in DeDService; keys shared by the panel section ----
	struct SettingDef
	{
		const char* key;
		const char* group;
		const char* label;
		const char* desc;
		bool        toggle;
		float       min, max, step;
		const char* unit;
		float       def;
		bool        level = false;   // S351 (D-A65): a five-level outcome setting (Never .. Very often)
		int         need = 0;        // outcome owner: 0 DeD Downed, 1 Baka, 2 Baka + SexLab / OStim, 3 Baka + SlaveTats,
		                             // 4 Baka + Simple Slavery++, 5 Baka + Follower Slavery (S371);
		                             // S448: 6 SexLab Defeat, 7 ODefeat, 8 Naked Defeat loaded (the row shows only then)
		                             // S456: 9 Baka + Slave Auction, 10 = 4 or 9 (sell), 11 = 5 or 9 (enslave)
		bool        info = false;    // shown only (greyed), never set
		const char* const* choices = nullptr;   // S451: a choice row (labels, nullptr-ended; the stored value = the index)
	};
	// S451 (user: "every encounter lane getting a gender setting option"; layout B): who with whom. Drafts (register 140).
	// The order is DeDPairing::kMask's.
	const char* const kPairChoices[] = { "Anyone", "Women as targets", "Men as targets", "Men as the doers", "Women as the doers",
		"Men on women", "Women on men", "Opposite sex", "Same sex", "Men on men", "Women on women",
		"All but women on men", "All but women on women", "All but men on men", "All but men on women", nullptr };   // S544: the last four
	const char* const kLaneChoices[] = { "As above", "Anyone", "Women as targets", "Men as targets", "Men as the doers", "Women as the doers",
		"Men on women", "Women on men", "Opposite sex", "Same sex", "Men on men", "Women on women",
		"All but women on men", "All but women on women", "All but men on men", "All but men on women", nullptr };
	// Labels and descriptions are placeholders (register entry 74).
	// S519g (the user: "We need these settings mirrored in both baka and defeat"): Baka's Execute gate, mirrored. Baka
	// enforces it; this copy and Baka's are kept equal through ModEvent DeD_ExecGateMirror. Default 2 = Always ask.
	// S530 (the user: "a 'Lazy Escape' option that just requires one click per escape level"): the bound bar. The order is the
	// stored value (S529 kept 0 = off, 1 = on). The test build for a player is made with DED_LAZY_DEFAULT 1.
#ifndef DED_LAZY_DEFAULT
#define DED_LAZY_DEFAULT 0
#endif
	const char* const kTieBarChoices[] = { "Off", "Tap in turn", "Lazy Escape", nullptr };   // drafts (register 192)
	const char* const kExecGateChoices[] = { "Unlimited", "Companions ask", "Always ask", nullptr };
	const SettingDef kSettings[] = {
		{ "module.on", "Downed instead of killed", "DeD Defeat is on", "The master switch. Off: killing blows kill as in the plain game, everyone DeD holds down is released, and Baka uses its own downed handling until you switch it back on.", true, 0, 1, 1, "", 1 },   // S384 (draft)
		// S448 (user: "provide a user override to allow DeD Defeat to function anyway"): shown only while that mod's plugin is
		// loaded (need 6-8). Drafts (register 137).
		{ "other.sexlabdefeat", "Downed instead of killed", "Override: ignore SexLab Defeat", "Safety lock override. DeD Defeat locks itself off while SexLab Defeat is installed, because two defeat mods running at once catch the same blows and break each other's scenes. Turn this on only if SexLab Defeat is switched off in its own menu. With both active, things will break: this is not supported.", true, 0, 1, 1, "", 0, false, 6 },
		{ "other.odefeat", "Downed instead of killed", "Override: ignore ODefeat", "Safety lock override. DeD Defeat locks itself off while ODefeat is installed, because two defeat mods running at once catch the same blows and break each other's scenes. Turn this on only if ODefeat is switched off in its own menu. With both active, things will break: this is not supported.", true, 0, 1, 1, "", 0, false, 7 },
		{ "other.nakeddefeat", "Downed instead of killed", "Override: ignore Naked Defeat", "Safety lock override. DeD Defeat locks itself off while Naked Defeat is installed, because two defeat mods running at once catch the same blows and break each other's scenes. Turn this on only if Naked Defeat is switched off in its own menu. With both active, things will break: this is not supported.", true, 0, 1, 1, "", 0, false, 8 },
		{ "chance.player", "Downed instead of killed", "Player", "Chance that a killing blow from an enemy downs you instead. 0 = never, 100 = always.", false, 0, 100, 5, "%", 100 },
		{ "chance.companion", "Downed instead of killed", "Companions", "Chance for your companions.", false, 0, 100, 5, "%", 100 },
		{ "chance.npc", "Downed instead of killed", "Everyone else", "Chance for every other person.", false, 0, 100, 5, "%", 50 },
		{ "time.downed", "Timers", "Time downed", "How long a downed person stays on the ground before getting up (real seconds while the game runs).", false, 60, 600, 30, " s", 180 },   // S341 user: 1-10 min; S383: default 3
		{ "interrupt.hold", "Timers", "Interrupted encounter hold", "When someone else attacks the enemies who beat you, how long you and your companions stay down before getting up hurt (real seconds).", false, 30, 600, 10, " s", 120 },   // S374 AA6 (draft, register 104)
		{ "time.pacified", "Timers", "Time unable to fight", "After getting up, how long they stay too hurt to fight.", false, 60, 600, 30, " s", 120 },   // S341 user: 1-10 min, no 0; S383: default 2
		{ "range.npc", "Downed instead of killed", "Range for everyone else", "Other people are only downed within this distance of you; farther away a killing blow kills as usual. The game keeps roughly 120 to 150 m around you loaded outdoors.", false, 25, 200, 25, " m", 100 },   // S384 (draft)
		{ "cap.npc", "Downed instead of killed", "Most others down at once", "The most people other than you and your companions DeD holds down at the same time. Past it a killing blow kills.", false, 1, 30, 1, "", 8 },   // S384 (draft)
		{ "named.only", "Downed instead of killed", "Named people only", "On: only named people (the game's unique characters, and anyone essential or protected) are downed instead of killed. Generic bandits, guards, soldiers and creatures die as in the plain game. You and your companions are always downed.", true, 0, 1, 1, "", 0 },   // S508 (draft, register 180)
		{ "time.enemyhold", "Timers", "Beaten enemies wait while you act", "While you or a companion do something to one of the enemies you have beaten, all of them stay down. Once this long passes with nothing done to any of them, their time down runs on. A scene still running counts as acting. 0: off.", false, 0, 600, 15, " s", 120 },   // S388 (draft)
		{ "pacify.neutral", "Timers", "Bystanders get up unable to fight", "Off: someone who was not your enemy simply gets up. On: they too stay unable to fight, and untouchable, for the time above.", true, 0, 1, 1, "", 0 },   // S384 (draft)
		{ "crime.assault", "Combat", "Bounty for assaulting a bystander", "On: forcing a struggle or worse on a downed person who was not your enemy adds an assault bounty where they live.", true, 0, 1, 1, "", 0 },   // S384 (draft)
		{ "time.grace", "Timers", "Second blow grace", "Right after someone goes down, hits on them are absorbed for this long.", false, 0, 60, 0.5f, " s", 1.5f },
		{ "combat.protected", "Combat", "Downed people are protected", "When on, no hit kills a downed person.", true, 0, 1, 1, "", 0 },
		{ "combat.companionsfinish", "Combat", "Companions may finish downed enemies", "When off, your companions' hits on downed enemies are absorbed.", true, 0, 1, 1, "", 0 },
		// S344 (A4 leg 3): read by DeDService's Help Up cost and kill-move pick (same DWND settings store)
		{ "helpup.custompotions", "Downed menu", "Use custom potions for Help Up", "In a fight, Help Up uses your weakest health potion. When on, potions you brewed yourself count too.", true, 0, 1, 1, "", 0 },
		{ "execute.anims", "Downed menu", "Execution animations", "Execute plays a kill move that fits your weapon when there is one; otherwise a plain killing blow.", true, 0, 1, 1, "", 1 },
		{ "execute.gate", "Downed menu", "Execution Action Use", "How the AI's Execute action may be used. Unlimited = no gate. Companions ask = a companion's execution asks you first; other people's are refused. Always ask = every execution asks you first. Your own Execute from the menu is never gated. The same setting as in Baka Interactions.", false, 0, 2, 1, "", 2, false, 1, false, kExecGateChoices },   // S519g (draft, register 187)
		// S346 (spec 19.3): the encounter after the player goes down, and the "after"
		{ "encounter.radius", "When you are down", "Encounter radius", "How close enemies must be to take part when you are down (units; 1500 is about 20 m).", false, 500, 4000, 100, "", 1500 },
		{ "encounter.groupchance", "When you are down", "Group scene chance", "When two or more enemies want you, the chance they share one scene instead of taking turns.", false, 0, 100, 5, "%", 50 },
		{ "encounter.maxpartners", "When you are down", "Most partners in a group scene", "The largest group scene, you included. Lower it if your animation packs lack big group scenes.", false, 2, 5, 1, "", 3 },
		{ "encounter.scenepace", "When you are down", "Quicker encounter scenes", "How much faster the scenes of an encounter build to their end (SkyrimNet SexLab's enjoyment). 1: as your own SexLab settings have it. Only DeD's encounter scenes, only while they run; your settings are never changed.", false, 1, 4, 0.5, "x", 2 },   // S395 (draft)
		{ "encounter.scenepaceplayer", "When you are down", "Quicker scenes with you in them", "Off: a scene you are in keeps the pace your own SexLab settings give it. On: \"Quicker encounter scenes\" applies to it too.", true, 0, 1, 1, "", 0 },   // S396 (draft)
		{ "encounter.turncap", "When you are down", "Turn time cap", "The longest one enemy's turn may last before the next one goes.", false, 60, 600, 30, " s", 180 },
		{ "after.hours", "When you are down", "Time passed afterwards", "How much time passes while you come to after it is over (not counted as sleep).", false, 0, 8, 1, " h", 1 },
		{ "after.linger", "When you are down", "Pause before the fade", "After the victors are done, how long the moment lingers before the screen fades to black.", false, 0, 20, 1, " s", 8 },   // S363 T2 (register 96)
		// S349 (A4 leg 4d, spec 9 / D-A39): robbery by victors
		{ "out.rob", "Robbery", "Robbery", "How often a victor also goes through the person's belongings (asked separately, before what they do; Never = never asked).", false, 0, 4, 1, "", 2, true, 0 },
		{ "robbery.gold", "Robbery", "Most gold taken", "The largest share of the purse a robber takes (they take between half of this and all of it).", false, 0, 100, 5, "%", 25 },
		{ "robbery.weapons", "Robbery", "Robbers take weapons", "A robber may take a weapon.", true, 0, 1, 1, "", 1 },
		{ "robbery.armour", "Robbery", "Robbers take armour", "A robber may take a piece of armour or clothing.", true, 0, 1, 1, "", 1 },
		{ "robbery.misc", "Robbery", "Robbers take other items", "A robber may take potions, gems, books and other valuables (never quest items or keys).", true, 0, 1, 1, "", 1 },
		{ "robbery.equipped", "Robbery", "Robbers may take equipped items", "A robber may take something you are wearing or holding.", true, 0, 1, 1, "", 0 },
		// S351 (spec 20, D-A65..D-A70): what victors may do
		{ "encounter.weighted", "What victors may do", "The AI decides", "On: each victor decides in character through the AI, and the levels below make each outcome more or less likely. Off: the AI is left out of the choice; the levels below alone set the odds.", true, 0, 1, 1, "", 1 },   // S381 (draft)
		{ "out.sex", "What victors may do", "Sex scene", "A sexual scene through SexLab or OStim.", false, 0, 4, 1, "", 2, true, 2 },
		{ "out.threaten", "What victors may do", "Threaten first", "How often a victor opens with threats and taunts before what they do. A victor who only walks away may threaten first too.", false, 0, 4, 1, "", 2, true, 0 },   // S381 (draft)
		{ "outcome.floor", "What victors may do", "Least chance for each outcome", "With the AI deciding: every allowed outcome gets at least this share before the levels apply, so a victor's character never rules one out completely. Outcomes set to Often or Very often always keep a fair share. 0 = the AI's own numbers only.", false, 0, 50, 5, "%", 20 },   // S363 R4 (register 94)
		{ "outcome.arousal", "What victors may do", "Arousal raises the scene chance", "With OSL Aroused or SexLab Aroused installed, a victor's arousal raises the chance of a scene (up to double at full arousal).", true, 0, 1, 1, "", 1 },   // S363 R4 (register 94)
		{ "out.strip", "What victors may do", "Strip", "They strip the person; the clothes stay in the person's inventory.", false, 0, 4, 1, "", 1, true, 1 },
		{ "out.tattoo", "What victors may do", "Tattoo", "They mark the person with a tattoo.", false, 0, 4, 1, "", 1, true, 3 },
		{ "out.makeup", "What victors may do", "Force makeup", "They paint the person's face to humiliate them.", false, 0, 4, 1, "", 1, true, 3 },
		{ "out.execute", "What victors may do", "Execute", "They kill the person. On you this is death.", false, 0, 4, 1, "", 0, true, 1 },
		// S371 (slavery hand-offs spec 7.1): how often a victor picks each (the selection chance); shown only when the mod
		// is installed. Drafts (register entry 103).
		// S456: either destination mod; which one is Baka's setting (Where they sell you / Where companions go). Drafts (register 142).
		{ "out.sell", "What victors may do", "Sell into slavery", "They tie you up, then haul you off to a slave auction. Which auction is set in Baka's settings (Where they sell you).", false, 0, 4, 1, "", 1, true, 10 },
		{ "out.enslave", "What victors may do", "Take a companion as a slave", "They tie up one of your downed companions, then take them away as a slave. Where they go is set in Baka's settings (Where companions go).", false, 0, 4, 1, "", 1, true, 11 },
		// S432 (user: "Make the chance lower", "It should be completely de-activatable in settings"): half the weight of the other
		// outcomes at the same level; Never = off altogether, and whoever is bound by it at that moment is freed. Drafts (register 128).
		{ "out.tie", "What victors may do", "Tie up", "They bind the person hand and foot. Less likely than the other outcomes at the same level. Bound yourself, the knots come loose in time (see Bound bar). Never: off altogether, and it frees you at once. Starts at Never unless Simple Slavery++, Follower Slavery Mod or Slave Auction is installed.", false, 0, 4, 1, "", 1, true, 1 },
		// S529 (a player's report): its own switch, off. Draft (register 191).
		{ "tie.bar", "What victors may do", "Bound bar", "How you work the knots loose while you are bound. Tap in turn: left and right in turn; a failed try may be noticed. Lazy Escape: one press for each of four breaks in the chain. Off: no bar, the knots come loose by themselves, more slowly (also while a free camera is open).", false, 0, 2, 1, "", DED_LAZY_DEFAULT ? 2.0f : 1.0f, false, 0, false, kTieBarChoices },   // S529 / S530 (draft, register 192)
		{ "tie.hours", "What victors may do", "Longest time bound", "The knots give by themselves after this much game time.", false, 1, 24, 1, " h", 4 },
		// S444 (user: "If you're tied for several minutes without breaking free, and you haven't been sold, then fadeout"). Draft (register 135).
		// S444b: a victor who means to sell someone ties them first; this long after, the sale. Draft (register 135).
		{ "tie.sellwait", "What victors may do", "Time before a sale", "A victor who means to sell you, or take a companion as a slave, ties them up first and says so. This many minutes later (real time) they are taken, unless you get loose before.", false, 1, 10, 1, " min", 2 },
		{ "tie.wait", "What victors may do", "Left bound", "When the victors have had their extra turns and you are still bound and not sold, everything fades after this many minutes (real time) unless you get loose first.", false, 1, 10, 1, " min", 3 },
		{ "out.leave", "What victors may do", "Leave", "They leave the person where they lie (always possible).", false, 1, 4, 1, "", 2, true, 0 },
		{ "encounter.companionshare", "What victors may do", "Companions as targets", "The least chance that a victor turns to one of your downed companions instead of you, when companions lie beaten beside you.", false, 0, 100, 5, "%", 30 },   // S377 AC5 (draft, register 106)
		{ "struggle.npcwin", "What victors may do", "Companions win a struggle", "The chance that a downed companion (or any downed character other than you) breaks free when a victor grapples them. You play your own struggle.", false, 0, 100, 5, "%", 15 },   // S378 (draft, register 107)
		{ "encounter.keepgoing", "What victors may do", "Victors keep going until they lose interest", "Off: one thing per victor (plus a robbery). On: after each turn a victor may go on, until they have had enough.", true, 0, 1, 1, "", 0 },
		{ "encounter.maxvictors", "What victors may do", "Most victors in an encounter", "How many of those who beat you take part in what happens next. The nearest take part; the rest stay back.", false, 1, 12, 1, "", 6 },   // S390 (user: "number of allowed victors should be a setting. A default of 6 is fine"; draft)
		{ "encounter.maxturns", "What victors may do", "Most turns per victor", "With \"keep going\" on: the most turns one victor takes.", false, 1, 10, 1, "", 3 },
		// S381 (user: "another one that sets the maximum turns total allowed per encounter, with the max being unlimited (maybe a
		// separate tick) and the min being 1"); drafts (register 111)
		{ "encounter.watch", "What victors may do", "The victors stay and watch", "While they wait for their turn, those who beat you come close, stand and watch you instead of going back to what they were doing.", true, 0, 1, 1, "", 1 },   // S389 (draft)
		{ "encounter.fellowhelp", "What victors may do", "Fellows help their own up", "How often one of those who beat you, while waiting for their turn, goes over to one of their own side lying beaten and helps them back up. The one helped up stays and watches too; helping takes no turn.", false, 0, 4, 1, "", 2, true, 0 },   // S405 (draft, register 125)
		{ "encounter.limitturns", "What victors may do", "Limit the turns in an encounter", "Off: no limit - every victor takes their turns. On: the encounter ends once the number of turns below has been played, whoever is left.", true, 0, 1, 1, "", 0 },
		{ "encounter.totalturns", "What victors may do", "Most turns in an encounter", "With the limit on: the most turns all victors together take in one encounter. A robbery on its own counts as a turn.", false, 1, 20, 1, "", 6 },
		// S352 (A4 leg 5, spec 15 / 7.1): companions and beaten enemies
		// S363 Q1 (user: crawling back now that the engine holds the bleedout state, P2): register 87 text
		{ "crawl.on", "When you are down", "Crawl while downed", "While you are down you can crawl slowly in the downed pose. Off: you lie still.", true, 0, 1, 1, "", 1 },
		{ "crawl.speed", "When you are down", "Crawl speed", "How fast you crawl while down, as a share of your normal speed.", false, 10, 60, 5, "%", 30 },
		{ "special.death", "When you are down", "Regular death in special places", "In places where a downed state is likely to break things (the Soul Cairn, Apocrypha, Sovngarde, Skuldafn), a killing blow is not caught and your installed death alternative takes over. Off: you stay alive there and nobody is moved.", true, 0, 1, 1, "", 1 },   // S363 E11 (register 93)
		{ "creature.npc", "Creatures", "Creatures act on other beaten people", "A creature that beats down someone outside your party gets its chance at them too (through Baka; its own creature switches still decide).", true, 0, 1, 1, "", 1 },   // S385 (draft)
		{ "creature.npcfight", "Creatures", "Creatures grapple others mid-fight", "A creature may grab someone outside your party in the middle of a fight, as it can you and your followers (through Baka).", true, 0, 1, 1, "", 0 },   // S385 (draft)
		{ "creature.pets", "Creatures", "Your creatures act on beaten enemies", "A creature of your own party that beats down one of your enemies gets its chance at them (through Baka). Never on your party, never on a bystander.", true, 0, 1, 1, "", 1 },   // S386 (draft)
		{ "creature.player", "Creatures", "Creatures pick you", "When creatures beat your party, how likely one picks you rather than a downed companion. The middle setting gives every downed party member an even chance. Needs Baka's creature escalation.", false, 0, 4, 1, "", 2, true, 1 },   // S363 O3 (register 93)
		{ "companions.revivedecision", "Companions", "Companions decide in character", "When you are down mid-fight, each companion decides through SkyrimNet whether to finish the fight or come to revive you. Off: a fixed rule decides (they fight on only when clearly winning).", true, 0, 1, 1, "", 1 },
		{ "companions.resist", "Companions", "Companions keep fighting", "When you go down, your companions fight on and may heal you back into the fight. Off: they give up and go down with you.", true, 0, 1, 1, "", 1 },
		{ "companions.advantage", "Companions", "Companions may take advantage", "After your side wins while you are down: off, a companion helps you up; on, each companion decides (helping you up is the likeliest; never an execution).", true, 0, 1, 1, "", 0 },
		{ "parley.on", "Beaten enemies", "Beaten enemies may stand down", "When an enemy you beat recovers, they decide (from what you said to them) whether to stop fighting you for good.", true, 0, 1, 1, "", 1 },
		{ "after.cometo", "When you are down", "Come to when no enemy is left", "When you lie beaten and everyone who fought you is dead or beaten too, you come to where you lie after a few seconds instead of waiting out your time down. An enemy who is alive anywhere - out of sight, out of reach, calmed - keeps you down.", true, 0, 1, 1, "", 1 },   // S388 (draft)
		{ "after.move", "When you are down", "Where you come to", "After a defeat, while the screen is black. 0: where you fell (those who beat you leave you alone for 2 minutes). 1: you are asked. 2: somewhere safer, away from them.", false, 0, 2, 1, "", 2 },   // S391 (draft)
		{ "camera.free", "When you are down", "Free camera while down", "On: TFC and photo modes open while you are down. You stay down and the encounter goes on. Off: the game's own bleedout state, which keeps free cameras closed.", true, 0, 1, 1, "", 1 },   // S397 (draft)
		{ "camera.look", "When you are down", "DeD turns the camera", "On: while you are down, DeD turns the camera with the mouse or the right stick. Off: the camera is left to the game and your camera mods.", true, 0, 1, 1, "", 0 },   // S397 (draft)
		{ "escape.on", "When you are down", "Hold Jump to break free", "Hold Jump for 10 seconds while you are down to get back up, with your downed companions, at half health. It ends the encounter. Never during a scene or a struggle.", true, 0, 1, 1, "", 1 },   // S397 (draft)
		{ "after.wounded", "When you are down", "Wounded until you sleep", "After it is over: less maximum health and stamina and slower regeneration until you next sleep.", true, 0, 1, 1, "", 1 },
		// S363 V3 (user: each SkyrimNet speech trigger on its own switch, in a collapsible section; register 99 drafts)
		{ "speak.rob", "Spoken lines", "A robber speaks", "The victor says something to the person they rob.", true, 0, 1, 1, "", 1 },
		{ "speak.threaten", "Spoken lines", "A threat is spoken", "The victor taunts and threatens the person out loud.", true, 0, 1, 1, "", 1 },
		{ "speak.strip", "Spoken lines", "Stripping is spoken", "The victor mocks the person they strip.", true, 0, 1, 1, "", 1 },
		{ "speak.tattoo", "Spoken lines", "Tattooing is spoken", "The victor mocks the person they tattoo.", true, 0, 1, 1, "", 1 },
		{ "speak.makeup", "Spoken lines", "Forced makeup is spoken", "The victor mocks the person whose face they paint.", true, 0, 1, 1, "", 1 },
		{ "speak.execute", "Spoken lines", "An execution is spoken", "The victor speaks before the killing blow.", true, 0, 1, 1, "", 1 },
		{ "speak.tie", "Spoken lines", "Tying up is spoken", "The victor mocks the person they bind, and speaks when they catch you at the knots.", true, 0, 1, 1, "", 1 },   // S432
		{ "speak.sell", "Spoken lines", "A sale is spoken", "The victor speaks as they size you up for the slave market.", true, 0, 1, 1, "", 1 },   // S371
		{ "speak.enslave", "Spoken lines", "Taking a slave is spoken", "The victor speaks as they bind a companion to take them away.", true, 0, 1, 1, "", 1 },   // S371
		{ "speak.struggle", "Spoken lines", "The struggle starts", "The victor speaks as they grab the person and the struggle begins.", true, 0, 1, 1, "", 1 },
		{ "speak.struggleend", "Spoken lines", "The struggle ends", "The victor reacts when the struggle is decided: the person broke free, or was choked down.", true, 0, 1, 1, "", 1 },
		{ "speak.wake", "Spoken lines", "A companion speaks on waking", "A companion who comes round beside you speaks to you once you can see again.", true, 0, 1, 1, "", 1 },
		{ "speak.wakethought", "Spoken lines", "Your thought on waking", "Waking up alone, you have a thought of your own.", true, 0, 1, 1, "", 1 },
		{ "speak.gloat", "Spoken lines", "A victor gloats", "When a victor's turn goes quiet, they gloat over and threaten the person on the ground.", true, 0, 1, 1, "", 1 },   // S377 AC4 (draft, register 106)
		{ "speak.leave", "Spoken lines", "A victor walks away", "A victor who is done with you says so as they leave you lying there.", true, 0, 1, 1, "", 1 },   // S374 26.4 (draft)
		{ "speak.recover", "Spoken lines", "A beaten enemy gets up", "A beaten enemy reacts as they get back to their feet, still your enemy but too hurt to fight yet.", true, 0, 1, 1, "", 1 },   // S384 (draft)
		{ "speak.spoils", "Spoken lines", "A companion's deed is spoken", "A companion who acts on a beaten enemy says something about it.", true, 0, 1, 1, "", 1 },   // S374 27.6 (draft)
		// S374 27.6: companions and beaten enemies (drafts, register 104)
		{ "spoils.chance", "Companions and beaten enemies", "Companions act on beaten enemies", "How likely each companion is to do something to an enemy left beaten on the ground once a fight is won.", false, 0, 4, 1, "", 2, true, 0 },
		{ "spoils.sex", "Companions and beaten enemies", "Take them", "A sexual scene with the beaten enemy (SexLab or OStim).", false, 0, 4, 1, "", 1, true, 2 },
		{ "spoils.harass", "Companions and beaten enemies", "Harass and grope", "Rough handling, groping and mockery.", false, 0, 4, 1, "", 2, true, 1 },
		{ "spoils.tie", "Companions and beaten enemies", "Tie them up", "Bind the beaten enemy and leave them tied.", false, 0, 4, 1, "", 1, true, 1 },
		{ "spoils.strip", "Companions and beaten enemies", "Strip them", "Take their clothes and armour.", false, 0, 4, 1, "", 1, true, 1 },
		// S383 (user: robbery "is not an encounter option that should be enacted on NPCs"): "Loot them for you" (spoils.rob)
		// is gone from the settings and from the companions' choices; only the Downed test still plays it.
		{ "spoils.execute", "Companions and beaten enemies", "Finish them", "Kill the beaten enemy where they lie.", false, 0, 4, 1, "", 0, true, 1 },
		{ "spoils.leave", "Companions and beaten enemies", "Leave them", "Leave the beaten enemy alone (always possible).", false, 1, 4, 1, "", 2, true, 0 },
		// S451: who with whom (drafts, register 140). pair.all = a pairing index; each lane 0 = As above, else index + 1.
		{ "pair.all", "Who with whom", "Everyone", "Who may do what to whom after a fight, by sex: those who beat you to you and your companions, your companions to beaten enemies, and anyone to a beaten enemy. Each kind of act below follows this unless set otherwise. What you do yourself is never limited. Creatures follow the Creatures settings.", false, 0, 14, 1, "", 0, false, 0, false, kPairChoices },
		{ "pair.sex", "Who with whom", "Sex", "Sex scenes, and the struggle before one.", false, 0, 15, 1, "", 0, false, 0, false, kLaneChoices },
		{ "pair.harass", "Who with whom", "Harassment and groping", "Rough handling, groping, pinning, kissing and choking.", false, 0, 15, 1, "", 0, false, 0, false, kLaneChoices },
		{ "pair.strip", "Who with whom", "Strip", "Taking someone's clothes and armour.", false, 0, 15, 1, "", 0, false, 0, false, kLaneChoices },
		{ "pair.tattoo", "Who with whom", "Tattoo", "Marking someone with a tattoo.", false, 0, 15, 1, "", 0, false, 0, false, kLaneChoices },
		{ "pair.makeup", "Who with whom", "Force makeup", "Painting someone's face.", false, 0, 15, 1, "", 0, false, 0, false, kLaneChoices },
		{ "pair.tie", "Who with whom", "Tie up and capture", "Binding someone, or taking them captive.", false, 0, 15, 1, "", 0, false, 0, false, kLaneChoices },
		{ "pair.trade", "Who with whom", "Sell or enslave", "Selling someone at a slave auction, or taking a companion as a slave.", false, 0, 15, 1, "", 0, false, 0, false, kLaneChoices },
		{ "pair.execute", "Who with whom", "Execute", "Killing someone where they lie.", false, 0, 15, 1, "", 1, false, 0, false, kLaneChoices },
		{ "pair.threaten", "Who with whom", "Threaten", "Threats and taunts.", false, 0, 15, 1, "", 1, false, 0, false, kLaneChoices },
		{ "pair.rob", "Who with whom", "Robbery", "Going through someone's belongings.", false, 0, 15, 1, "", 1, false, 0, false, kLaneChoices },
	};
	constexpr const char* kSpokenGroup = "Spoken lines";

	bool HasPlugin(const char* a_name);   // below (S397)

	// S502 (the user: the tie-up "exists essentially as a pre-enslavement stage, it might be best to turn it off by default
	// if no slavery mod is present"): Tie up starts at Never unless Simple Slavery++, Follower Slavery Mod or Slave Auction is
	// loaded. Plugins only: Baka registers seconds after a load, and a Baka-based default would read Never in that gap and
	// free a saved tie. Only the default moves; DeDService stores just the values the player set, and those are kept.
	bool SlaveryModLoaded()
	{
		return HasPlugin("SimpleSlavery.esp") || HasPlugin("Follower Slavery Mod.esp") || HasPlugin("skyrimnet_SlaveAuction.esp");
	}

	float DefaultOf(const SettingDef& d) { return !std::strcmp(d.key, "out.tie") && !SlaveryModLoaded() ? 0.0f : d.def; }

	float Setting(const char* a_key)
	{
		for (const auto& d : kSettings)
			if (!std::strcmp(d.key, a_key)) return std::clamp(g_api ? g_api->GetSetting(d.key, DefaultOf(d)) : DefaultOf(d), d.min, d.max);   // S502: DefaultOf   // S341: old saves pulled into range
		return 0.0f;
	}

	void ModuleSwitch(bool a_on);   // below (S384)
	void OtherDefeatsChanged();     // below (S448)
	bool AfterActiveFwd();          // below (S388 A1)

	void LoadSettings(const char* a_why)
	{
		OtherDefeatsChanged();   // S448: an override may have changed
		if (const bool on = Setting("module.on") >= 0.5f; g_armed && on != g_moduleOn) {   // S384
			// S388 A1: switched off in the middle of the "after" (the linger, the fade, the pass-out image) the frame hook
			// stopped and the screen stayed black. The switch now waits until the "after" is over.
			if (!on && AfterActiveFwd()) {
				if (!g_moduleOffPending)
					SKSE::log::info("{} MODULE off asked while the after-sequence runs - it is switched off as soon as that is over (S388 A1).", kTag);
				g_moduleOffPending = true;
			} else {
				g_moduleOffPending = false;
				ModuleSwitch(on);
			}
		} else {
			g_moduleOffPending = false;
		}
		g_set.chancePlayer = static_cast<int>(Setting("chance.player"));
		g_set.chanceCompanion = static_cast<int>(Setting("chance.companion"));
		g_set.chanceNPC = static_cast<int>(Setting("chance.npc"));
		g_set.downedSeconds = Setting("time.downed");
		g_set.pacifiedSeconds = Setting("time.pacified");
		g_set.graceSeconds = Setting("time.grace");
		g_set.downedProtected = Setting("combat.protected") >= 0.5f;
		g_set.companionsMayFinish = Setting("combat.companionsfinish") >= 0.5f;
		if (g_api) g_api->SetDurations(g_set.downedSeconds, g_set.pacifiedSeconds);
		if (g_api && g_api->GetSetting("robbery.on", -1.0f) == 0.0f) {   // S351: S349's Robbery off -> Robbery = Never
			g_api->SetSetting("out.rob", 0.0f);
			g_api->SetSetting("robbery.on", 2.0f);
			SKSE::log::info("{} SETTINGS: Robbery off (S349) -> Robbery level Never.", kTag);
		}
		SKSE::log::info("{} SETTINGS ({}): chances {} / {} / {}, downed {:.0f} s, pacified {:.0f} s, grace {:.1f} s, protected={}, "
		                "companions may finish={}.", kTag, a_why, g_set.chancePlayer, g_set.chanceCompanion, g_set.chanceNPC,
			g_set.downedSeconds, g_set.pacifiedSeconds, g_set.graceSeconds, g_set.downedProtected, g_set.companionsMayFinish);
		{   // S502
			const bool slv = SlaveryModLoaded();
			const bool mine = g_api && g_api->GetSetting("out.tie", -1.0f) >= 0.0f;
			SKSE::log::info("{} SETTINGS: Tie up level {} ({}); its default is {} - a slavery mod is {}loaded (S502).", kTag, static_cast<int>(Setting("out.tie") + 0.5f),
				mine ? "set by the player" : "the default", slv ? "Rarely" : "Never", slv ? "" : "not ");
		}
	}

	// ---- the lethal-blow decision, shared by the pre-damage catch (F1a, CheckClampDamageModifier) and the H1/H2
	// backstop. Kill = let the blow through; Down = the victim goes down; Absorb = a downed victim takes no harm.
	enum class Lethal
	{
		Kill,
		Down,
		Absorb
	};

	// S363 E11 (user: special worlds or other places likely to cause bugs -> the installed death alternative takes over;
	// a setting picks "regular death" or "stay alive, nobody moves"): the worldspaces where a down is risky.
	bool SpecialPlace(RE::Actor* a_actor)
	{
		if (!a_actor) return false;
		auto* ws = a_actor->GetWorldspace();
		const char* e = ws ? ws->GetFormEditorID() : nullptr;
		static constexpr const char* kWs[] = { "Sovngarde", "DLC01SoulCairn", "DLC01Boneyard", "DLC2ApocryphaWorld", "SkuldafnWorld" };
		if (e)
			for (const auto* k : kWs)
				if (!_stricmp(e, k)) return true;
		auto* cell = a_actor->GetParentCell();
		const char* ce = cell && cell->IsInteriorCell() ? cell->GetFormEditorID() : nullptr;
		return ce && (!_strnicmp(ce, "DLC2Apocrypha", 13) || !_strnicmp(ce, "DLC01SoulCairn", 14));
	}

	// S397 (user: "let's not allow it to catch killing blows with other defeat mods present, and when the player goes
	// down, put up a papyrus message with the warning"): the other defeat mods found at data loaded ("" = none)
	bool HasPlugin(const char* a_name);   // below (S397)

	// ---- S436 DeD and Diary of Mine (docs/specs/ded-dom-handoff-spec.md v0.2). DOM is called by name only: no DOM type,
	// no requirement. A: "Enslave [DOM]" from Baka's downed menu. B1-B3: DeD keeps its hands off DOM's people.
	constexpr auto kDOM = "DiaryOfMine.esm";
	constexpr RE::FormID kDomBeingCaptured = 0x1598FF, kDomActor = 0x58FC50, kDomPlayerSlave = 0x56C505, kDomExcluded = 0x8FBDBA,
						 kDomManagerQuest = 0x0ED87C;   // DOM02Topic, the quest that carries DOM_SlaveManager
	std::mutex g_domMx;
	std::unordered_set<std::uint32_t> g_domHandsOff;   // let go of for DOM: never caught, posed or downed by DeD again this session

	RE::TESFaction* DomFaction(RE::FormID a_local)
	{
		auto* dh = RE::TESDataHandler::GetSingleton();
		return dh ? dh->LookupForm<RE::TESFaction>(a_local, kDOM) : nullptr;
	}

	bool DomMarked(RE::Actor* a_actor)
	{
		std::lock_guard lk(g_domMx);
		return a_actor && g_domHandsOff.contains(a_actor->GetFormID());
	}

	// B2 / B3: someone DeD let go of for DOM, or in DOM's capture / slave factions
	bool DomHandsOff(RE::Actor* a_actor)
	{
		if (!a_actor || a_actor->IsPlayerRef() || !HasPlugin(kDOM)) return false;
		if (DomMarked(a_actor)) return true;
		for (const auto f : { kDomBeingCaptured, kDomActor, kDomPlayerSlave })
			if (auto* fac = DomFaction(f); fac && a_actor->IsInFaction(fac)) return true;
		return false;
	}
	// ---- S456 DeD and SkyrimNet Slave Auction (docs/specs/ded-slave-auction-and-fsm-awareness-spec.md). Called by name
	// and form id only: no requirement. A3.1 / A3.2: its captives, its house actors and anyone in its hall are its own.
	constexpr auto kSA = "skyrimnet_SlaveAuction.esp";
	constexpr auto kSASample = "skyrimnet_SlaveAuction_EntryDefeat.esp";
	constexpr auto kSASampleLabel = "Slave Auction: Defeat";
	constexpr RE::FormID kSAHall = 0x800, kSAStaff = 0x802, kSABuyer = 0x815, kSALiberator = 0x816, kSACaptive = 0x817;

	bool SAHandsOff(RE::Actor* a_actor)
	{
		if (!a_actor || !HasPlugin(kSA)) return false;
		auto* dh = RE::TESDataHandler::GetSingleton();
		if (!dh) return false;
		if (auto* cell = a_actor->GetParentCell(); cell && cell == dh->LookupForm<RE::TESObjectCELL>(kSAHall, kSA)) return true;
		for (const auto f : { kSACaptive, kSAStaff, kSABuyer, kSALiberator })
			if (auto* fac = dh->LookupForm<RE::TESFaction>(f, kSA); fac && a_actor->IsInFaction(fac)) return true;
		return false;
	}

	// A3.3: its defeat sample counts as another defeat mod only while its own switch ("Sold when defeated") is on. DeD
	// reads the sample's JSON (PapyrusUtil format, {"int":{"enabled":1}}); a missing file means on (the sample's
	// default). Read at most every 10 s; never written.
	bool g_saSampleOn = false;
	bool SASampleOn()
	{
		static float lastRead = -100.0f;
		static bool  last = false;
		static bool  first = true;
		const float  now = static_cast<float>(std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count());
		if (!first && now - lastRead < 10.0f) return last;
		lastRead = now;
		bool on = false;
		std::string how = "not installed";
		if (HasPlugin(kSASample)) {
			on = true;
			how = "no settings.json (its default: on)";
			std::ifstream in("Data/SKSE/Plugins/skyrimnet_SlaveAuction_EntryDefeat/settings.json");
			if (in) {
				try {
					const auto j = nlohmann::json::parse(in, nullptr, true, true);
					int v = 1;
					if (j.contains("int") && j["int"].is_object())
						for (const auto& [k, val] : j["int"].items())
							if (!_stricmp(k.c_str(), "enabled") && val.is_number()) v = val.get<int>();
					on = v == 1;
					how = std::format("enabled={} in its settings.json", v);
				} catch (...) {
					how = "settings.json unreadable (taken as on)";
				}
			}
		}
		if (first || on != last)
			SKSE::log::info("{} SLAVE AUCTION sample: {} - {} (S456 A3.3).", kTag, on ? "on" : "off", how);
		first = false;
		last = on;
		g_saSampleOn = on;
		return on;
	}

	std::string g_otherDefeat;
	bool        g_otherDefeatLooked = false;

	// S448: the other defeat mods DeD knows, with the safety-lock override for each (S448b wording)
	struct OtherDefeat { const char* file; const char* label; const char* setting; int need; };
	constexpr OtherDefeat kOtherDefeats[] = { { "SexLabDefeat.esp", "SexLab Defeat", "other.sexlabdefeat", 6 }, { "ODefeat.esp", "ODefeat", "other.odefeat", 7 },
		{ "Defeat.esp", "Naked Defeat", "other.nakeddefeat", 8 }, { "Naked Defeat.esp", "Naked Defeat", "other.nakeddefeat", 8 },
		{ "NakedDefeat.esp", "Naked Defeat", "other.nakeddefeat", 8 } };
	float Setting(const char* a_key);   // below
	std::string g_otherOverridden;   // S448: installed, but the player overrode the safety lock

	void OtherDefeatsChanged() { g_otherDefeatLooked = false; }

	// The other defeat mods that make DeD Defeat stand aside: installed, and not overridden in the settings (S448).
	const std::string& OtherDefeatMods()
	{
		static bool saWas = false;
		if (const bool sa = SASampleOn(); sa != saWas) {   // S456 A3.3: its switch was flipped in its own menu
			saWas = sa;
			g_otherDefeatLooked = false;
		}
		if (!g_otherDefeatLooked) {
			g_otherDefeatLooked = true;
			g_otherDefeat.clear();
			g_otherOverridden.clear();
			for (const auto& o : kOtherDefeats) {
				if (!HasPlugin(o.file)) continue;
				auto& into = Setting(o.setting) >= 0.5f ? g_otherOverridden : g_otherDefeat;
				if (into.find(o.label) == std::string::npos) into += (into.empty() ? "" : ", ") + std::string(o.label);
			}
			if (saWas) g_otherDefeat += (g_otherDefeat.empty() ? "" : ", ") + std::string(kSASampleLabel);   // S456: no override, its own switch
			SKSE::log::info("{} OTHER DEFEAT MODS: standing aside for [{}]; ignored (the player's safety-lock override) [{}] (S448b).", kTag, g_otherDefeat, g_otherOverridden);
			if (saWas)
				SKSE::log::info("{} OTHER DEFEAT MODS: standing aside for [{}] (enabled=1 in its settings.json) (S456).", kTag, kSASampleLabel);
		}
		return g_otherDefeat;
	}

	// S456 A3.3 (user: "so they aren't at a loss for why it's not working"): the way back to DeD Defeat. Drafts (register 142).
	std::string StandAsideHow()
	{
		const auto& others = OtherDefeatMods();
		if (g_saSampleOn && others == kSASampleLabel)
			return "DeD Defeat is not running: Slave Auction's defeat sample is on, and only one defeat mod can run. To use DeD Defeat, open "
				   "Mod Configuration > Slave Auction: Defeat and turn off 'Sold when defeated', then load a save.";
		std::string t = std::format("{} is also installed. Two defeat mods catch the same blows and break each other's scenes, so DeD Defeat "
			"catches none while it is. To use DeD Defeat, disable it, or override this safety lock in DeD Defeat's settings if it is switched "
			"off in its own menu.", others);
		if (g_saSampleOn)
			t += " For Slave Auction: Defeat, open Mod Configuration > Slave Auction: Defeat and turn off 'Sold when defeated', then load a save.";
		return t;
	}

	Lethal Decide(RE::Actor* a_victim, RE::Actor* a_attacker, float a_hp, const char* a_via)
	{
		const auto id = a_victim->GetFormID();
		if (const auto& others = OtherDefeatMods(); !others.empty()) {   // S397
			static bool logged = false;
			if (!logged) {
				logged = true;
				SKSE::log::warn("{} STAND-ASIDE: {} is active - DeD Defeat catches no killing blows (the other mod's defeat runs) (S397).", kTag, others);
			}
			return Lethal::Kill;
		}
		if (DomHandsOff(a_victim)) {   // S436 B2 / B3: DOM's people, and DOM's killing blow on the original, are DOM's
			if (g_api->GetPhase(id) != DeDDowned::Phase::None) g_api->Release(id);
			SKSE::log::info("{} DOM HANDS-OFF: {} is DOM's - the blow is not caught (B2/B3, S436).", kTag, Name(a_victim));
			return Lethal::Kill;
		}
		if (g_api->GetPhase(id) == DeDDowned::Phase::None && SAHandsOff(a_victim)) {   // S456 A3.1 / A3.2
			SKSE::log::info("{} SLAVE AUCTION HANDS-OFF: {} is the auction's (its captive, its house, or in its hall) - the blow is not caught (S456).", kTag, Name(a_victim));
			return Lethal::Kill;
		}
		const auto phase = g_api->GetPhase(id);
		if (IsBrawl(a_victim, a_attacker)) {   // S374 27.5
			SKSE::log::info("{} BRAWL: {} vs {} - left to the brawl (27).", kTag, Name(a_victim), Name(a_attacker));
			return Lethal::Kill;
		}
		if (phase == DeDDowned::Phase::Downed && a_attacker && (a_victim->IsPlayerRef() || IsCompanion(a_victim)) && KindOf(id) == "baka" &&
			(a_attacker->IsHostileToActor(a_victim) || a_attacker->IsInCombat() ||
				// S378 AD2: an attacker who would attack you by its aggression - not the Baka down's own aggressor, not in a scene
				(WouldAttack(a_attacker, a_victim) && !InScene(a_attacker) &&
					(!g_api->GetAggressor || g_api->GetAggressor(id) != a_attacker->GetFormID())))) {   // S374 27.2: the one upgrade
			if (g_api->SetDownKind) g_api->SetDownKind(id, "party");
			SKSE::log::info("{} KIND {}: Baka down -> party defeat (a hostile's blow by {}{}) (27 / AD2).", kTag, Name(a_victim), Name(a_attacker),
				a_attacker->IsHostileToActor(a_victim) || a_attacker->IsInCombat() ? "" : ", aggressive");
		}
		if (phase == DeDDowned::Phase::Downed) {
			// S363 F4: lingering damage with no attacker never finishes a downed person; a new blow follows the rules
			const char* src = !a_attacker ? "none" : a_attacker->IsPlayerRef() ? "player" : IsCompanion(a_attacker) ? "companion" : "npc";
			float since = 1.0e9f;
			{
				std::lock_guard lk(g_mx);
				if (const auto it = g_downAt.find(id); it != g_downAt.end()) since = Now() - it->second;
			}
			const char* result = nullptr;
			if (!a_attacker)
				result = "absorbed (no attacker)";
			else if (a_victim->IsPlayerRef() || IsCompanion(a_victim))   // S363 L1: only a deliberate execution ends them
				result = "protected (your side, L1)";
			else if (since < g_set.graceSeconds)
				result = "grace";
			else if (g_set.downedProtected)
				result = "protected";
			else if (!std::strcmp(src, "companion") && !g_set.companionsMayFinish)
				result = "absorbed";
			if (result) {
				SKSE::log::info("{} SECOND-BLOW victim={} source={} by={} result={} ({:.1f} s after the down, via {})", kTag,
					Name(a_victim), src, Name(a_attacker), result, since, a_via);
				return Lethal::Absorb;
			}
			SKSE::log::info("{} SECOND-BLOW victim={} source={} by={} result=kill hp={:.1f} (via {})", kTag, Name(a_victim), src,
				Name(a_attacker), a_hp, a_via);
			g_api->Release(id);   // the blow goes through: the death follows
			return Lethal::Kill;
		}
		if (a_victim->AsActorState() && a_victim->AsActorState()->IsSwimming()) {   // S363 E10
			SKSE::log::info("{} ROLL skipped: {} is swimming - vanilla (E10).", kTag, Name(a_victim));
			return Lethal::Kill;
		}
		if (SpecialPlace(a_victim) && Setting("special.death") >= 0.5f) {   // S363 E11
			SKSE::log::info("{} ROLL skipped: {} is in a special place - regular death / your death alternative (E11).", kTag, Name(a_victim));
			return Lethal::Kill;
		}
		if (InScene(a_victim)) {
			SKSE::log::info("{} ROLL skipped: {} is in a SexLab / OStim scene (vanilla blow).", kTag, Name(a_victim));
			return Lethal::Kill;
		}
		if (a_victim->IsPlayerRef() && g_api && g_api->GetSetting("state.dhlp", 0.0f) >= 0.5f) {   // S371
			SKSE::log::info("{} ROLL skipped: a captivity mod has DeD stand down (dhlp-Suspend) - vanilla blow.", kTag);
			return Lethal::Kill;
		}
		const bool player = a_victim->IsPlayerRef();
		// S384 (user rulings): a summon is "sent back to oblivion" as in the plain game; everyone other than the party is
		// only downed near the player (range.npc, metres; 1 m = 70 units) and only cap.npc of them at a time
		if (!player && a_victim->IsCommandedActor()) {
			SKSE::log::info("{} ROLL skipped: {} is a summon - it dies as in the plain game (S384).", kTag, Name(a_victim));
			return Lethal::Kill;
		}
		if (!player && !IsCompanion(a_victim)) {
			auto* pc0 = RE::PlayerCharacter::GetSingleton();
			const float rangeM = Setting("range.npc");
			const float distM = pc0 ? a_victim->GetDistance(pc0) / 70.0f : 0.0f;
			if (distM > rangeM) {
				SKSE::log::info("{} ROLL skipped: {} is {:.0f} m from you (range {:.0f} m) - the plain game (S384).", kTag, Name(a_victim), distM, rangeM);
				return Lethal::Kill;
			}
			int held = 0;
			{
				std::lock_guard lk(g_mx);
				for (const auto& [did, at] : g_downAt)
					if (did != 0x14 && g_api->GetPhase(did) == DeDDowned::Phase::Downed)
						if (auto* d = RE::TESForm::LookupByID<RE::Actor>(did); d && !d->IsDead() && !IsCompanion(d)) ++held;
			}
			if (const int cap = static_cast<int>(Setting("cap.npc") + 0.5f); held >= cap) {
				SKSE::log::info("{} ROLL skipped: {} other(s) lie downed already (the most at once is {}) - {} dies as in the plain game (S384).",
					kTag, held, cap, Name(a_victim));
				return Lethal::Kill;
			}
		}
		// S508 (a user: only named NPCs downed, generic bandits / NPCs / enemies killed outright): "Named people only" - the
		// game's unique characters and anyone essential or protected are downed; everyone else dies as in the plain game.
		if (!player && !IsCompanion(a_victim) && Setting("named.only") >= 0.5f) {
			auto* base = a_victim->GetActorBase();
			const bool named = (base && base->IsUnique()) || a_victim->IsEssential() || a_victim->IsProtected();
			if (!named) {
				SKSE::log::info("{} ROLL skipped: {} is not a named person (Named people only) - dies as in the plain game (S508).", kTag, Name(a_victim));
				return Lethal::Kill;
			}
		}
		const char* group = player ? "player" : IsCompanion(a_victim) ? "companion" : "npc";
		const int chance = player ? g_set.chancePlayer : !std::strcmp(group, "companion") ? g_set.chanceCompanion : g_set.chanceNPC;
		const int roll = std::uniform_int_distribution<int>(0, 99)(g_rng);
		const bool pass = roll < chance;
		SKSE::log::info("{} ROLL victim={} group={} chance={} roll={} -> {} (blow by {}, hp {:.1f}, via {})", kTag, Name(a_victim),
			group, chance, roll, pass ? "DOWN" : "kill", Name(a_attacker), a_hp, a_via);
		{
			std::lock_guard lk(g_diagMx);   // S363: a fresh DIAG budget for each roll
			g_diagLines.erase(id);
		}
		if (!pass) return Lethal::Kill;
		SetNoRecovery(a_victim, true);   // S363 H1: before anything stops its combat
		{
			std::lock_guard lk(g_mx);
			g_downAt[id] = Now();
		}
		g_api->DownActor(id, a_attacker ? a_attacker->GetFormID() : 0, "lethal");
		return Lethal::Down;
	}

	// ---- H1 / H2 (backstop since S363): a lethal blow the pre-damage catch did not see ----
	void OnLethal(RE::Actor* a_victim, RE::Actor* a_attacker, float a_hp)
	{
		if (Decide(a_victim, a_attacker, a_hp, "H1/H2") != Lethal::Kill) RestoreToFloor(a_victim);
	}

	void HandleDamage(RE::Actor* a_victim, RE::Actor* a_attacker)
	{
		if (!Active() || t_inHook || !a_victim || !a_attacker || a_attacker == a_victim) return;
		if (a_victim->IsDead() || !(IsHumanoid(a_victim) || a_victim->IsPlayerRef())) return;
		const float hp = Health(a_victim);
		if (hp > 0.0f) return;
		if (DecidedRecently(a_victim->GetFormID())) return;   // S363: the pre-damage catch already decided this blow
		// S463: rolling damage the pre-damage catch did not see never kills the party either
		if ((a_victim->IsPlayerRef() || IsCompanion(a_victim)) && OtherDefeatMods().empty() && !FreshHit(a_victim->GetFormID(), 0.75f)) {
			std::string what;
			if (HarmOn(a_victim, nullptr, &what)) {
				RestoreToFloor(a_victim);
				QueueDispelHarm(a_victim->GetFormID(), "lingering harm, backstop");
				SKSE::log::info("{} LINGERING-HARM {}: {} took them to {:.1f} with no fresh blow -> back to 1 (H1/H2 backstop, S463).", kTag,
					Name(a_victim), what, hp);
				return;
			}
		}
		t_inHook = true;
		OnLethal(a_victim, a_attacker, hp);
		t_inHook = false;
	}

	// S363 (log only): why HandleDamage would not roll this call; mirrors its checks in order.
	const char* DamageSkip(RE::Actor* a_victim, RE::Actor* a_attacker)
	{
		if (!Active()) return "inactive";
		if (t_inHook) return "nested";
		if (!a_attacker) return "no attacker";
		if (a_attacker == a_victim) return "self";
		if (a_victim->IsDead()) return "dead";
		if (!(IsHumanoid(a_victim) || a_victim->IsPlayerRef())) return "not ActorTypeNPC";
		if (Health(a_victim) > 0.0f) return "not lethal";
		return "none";
	}

	// S363 K5: for a few seconds after the "after" stands the player up, nothing may take them to 0 health (test 4: the
	// Wounded cut did, the engine's essential bleedout followed and LoreRim Respawn moved the player to Jorrvaskr).
	float g_afterGuardUntil = 0.0f;

	// S363 M2 (test 6: losing a Fortify Health at the down took the player 0.2 -> -23 with no attacker; the backstop
	// skipped it, the engine's essential bleedout started, LoreRim Respawn took the player 10 s later): while DeD holds
	// a life - a downed player or companion, the player in an encounter or right after the "after" - health never
	// stays below 1, whatever lowered it, and the engine's queued kill is cleared in the same call.
	bool AfterActiveFwd();   // S374: below (AfterActive)
	bool PlayerRawHeld();    // S374: below (g_rawHold)

	bool HeldByDeD(RE::Actor* a_actor)
	{
		if (!a_actor || !g_api || a_actor->IsDead()) return false;
		const bool party = a_actor->IsPlayerRef() || IsCompanion(a_actor);
		if (party && g_api->GetPhase(a_actor->GetFormID()) == DeDDowned::Phase::Downed) return true;
		if (party && StandGuard(a_actor->GetFormID())) return true;   // S463
		return a_actor->IsPlayerRef() && (Now() < g_afterGuardUntil || g_encounter.load());
	}

	void FloorIfHeld(RE::Actor* a_actor, RE::Actor* a_by, float a_damage)
	{
		if (!Active() || !HeldByDeD(a_actor)) return;
		const float h = Health(a_actor);
		if (h > 0.0f) return;
		RestoreToFloor(a_actor);
		SKSE::log::info("{} FLOOR {}: {:.1f} -> 1 ({}, {:.1f} damage) (M2).", kTag, Name(a_actor), h,
			a_by ? Name(a_by) : std::string("no attacker"), a_damage);
	}

	// S363 (log only): health is already lowered when H1/H2 run (A3a spike: hp before == after), so a lethal call is
	// known on entry. Watched: health <= 0 on entry, or the player outside the alive life state (essential bleedout).
	bool DiagWanted(RE::Actor* a_this)
	{
		if (!a_this || !g_armed || t_inHook) return false;
		if (Health(a_this) <= 0.0f) return !a_this->IsDead() || a_this->IsPlayerRef();
		return a_this->IsPlayerRef() && !DiagAlive(a_this);
	}

	template <class T>
	void HealthDamageThunk(const char* a_who, RE::Actor* a_this, RE::Actor* a_attacker, float a_damage)
	{
		const bool diag = DiagWanted(a_this) && DiagBudget(a_this->GetFormID());
		const std::string in = diag ? DiagState(a_this) : std::string();
		T::func(a_this, a_attacker, a_damage);
		const std::string engine = diag ? DiagState(a_this) : std::string();
		const char* skip = diag ? DamageSkip(a_this, a_attacker) : "";
		HandleDamage(a_this, a_attacker);
		FloorIfHeld(a_this, a_attacker, a_damage);   // S363 M2
		if (!diag) return;
		SKSE::log::info("{} DIAG HHD[{}] victim={} by={} dmg={:.1f} skip={} | in: {} | engine: {} | after DeD: {} | "
		                "phase={} attacker km={}", kTag, a_who, Name(a_this), Name(a_attacker), a_damage, skip, in, engine,
			DiagState(a_this), g_api ? static_cast<int>(g_api->GetPhase(a_this->GetFormID())) : -1,
			a_attacker ? a_attacker->IsInKillMove() : false);
		DiagStartWatch(a_this->GetFormID());
	}

	struct HealthDamageNPC
	{
		static void thunk(RE::Actor* a_this, RE::Actor* a_attacker, float a_damage)
		{
			HealthDamageThunk<HealthDamageNPC>("npc", a_this, a_attacker, a_damage);
		}
		static inline REL::Relocation<decltype(thunk)> func;
	};

	struct HealthDamagePlayer
	{
		static void thunk(RE::Actor* a_this, RE::Actor* a_attacker, float a_damage)
		{
			HealthDamageThunk<HealthDamagePlayer>("player", a_this, a_attacker, a_damage);
		}
		static inline REL::Relocation<decltype(thunk)> func;
	};

	// (S363 K5's g_afterGuardUntil is declared above HealthDamageThunk since M2)

	// S363 (LOG ONLY, pass-through): Actor::CheckClampDamageModifier (vfunc 0x127) gets an actor value delta BEFORE it
	// is applied. Logged when a health delta would take a living actor to <= 0, so the test run shows whether it fires
	// ahead of H1/H2 for weapons, spells, damage over time and kill moves (candidate pre-damage catch point, spec F1).
	template <class T>
	float ClampThunk(const char* a_who, RE::Actor* a_this, RE::ActorValue a_av, float a_delta)
	{
		// S363 G1: decide on the INCOMING delta, before the engine's own clamp runs: for a protected / essential actor that
		// call itself cuts a lethal blow short and starts the engine's bleedout (test 2: Ronja in bleedout at 11.4 health
		// before DeD saw a lethal delta). On a DOWN / absorb the engine only ever sees the delta that leaves 1 health.
		if (a_av != RE::ActorValue::kHealth || a_delta >= 0.0f || !a_this || !g_armed || t_inHook || t_selfDamage)
			return T::func(a_this, a_av, a_delta);
		if (a_this->IsDead() || !Active()) return T::func(a_this, a_av, a_delta);
		const float out = a_delta;
		const auto id = a_this->GetFormID();
		const float hp = Health(a_this);
		const float keep = hp > 1.0f ? 1.0f - hp : 0.0f;   // the delta that leaves the victim at 1 health
		// S374 AA3: an actor a party defeat holds takes no harm at all, from anyone
		if (RoleOf(id) == "party") {
			if (DiagBudget(id)) SKSE::log::info("{} HELD-BLOW cleared: {:.1f} on {} (a party defeat holds them) (AA3).", kTag, -out, Name(a_this));
			return 0.0f;
		}
		// S374 AA3 (test of [S369b]: a bandit's blow inside the encounter's scene went through - vanilla bleedout, Respawn):
		// while DeD manages the player, a blow in a SexLab / OStim scene never takes them below 1 health
		if (a_this->IsPlayerRef() && InScene(a_this) && hp + out <= 1.0f &&
			(g_api->GetPhase(id) != DeDDowned::Phase::None || g_encounter.load() || AfterActiveFwd() || PlayerRawHeld())) {
			SKSE::log::info("{} SCENE-BLOW kept at 1: {:.1f} on you in a scene while DeD manages you (AA3).", kTag, -out);
			return keep < 0.0f ? T::func(a_this, a_av, keep) : 0.0f;
		}
		// S398: a hostile's blow on a pure Baka down makes it a party defeat (S374 27.2). F3 below absorbs every blow on a
		// downed player before the killing-blow decision, where that check lived, so it never ran for the player.
		if ((a_this->IsPlayerRef() || IsCompanion(a_this)) && g_api->GetPhase(id) == DeDDowned::Phase::Downed && KindOf(id) == "baka" &&
			g_api->SetDownKind && OtherDefeatMods().empty()) {   // S401: never while another defeat mod runs the defeats
			auto* by = RecentAttacker(a_this, 5.0f);
			const bool ownAggressor = by && g_api->GetAggressor && g_api->GetAggressor(id) == by->GetFormID();
			if (by && !by->IsDead() && by != a_this && !IsCompanion(by) &&
				(by->IsHostileToActor(a_this) || (by->IsInCombat() && !ownAggressor) || (WouldAttack(by, a_this) && !InScene(by) && !ownAggressor))) {
				g_api->SetDownKind(id, "party");
				g_bakaUpgraded = true;
				SKSE::log::info("{} KIND {}: Baka down -> party defeat (a hostile's blow by {}, absorbed) (27 / S398).", kTag, Name(a_this), Name(by));
			}
		}
		// S363 F3: a player DeD holds downed takes no harm at all (executions kill through Kill(), not damage)
		if (a_this->IsPlayerRef() && g_api->GetPhase(id) == DeDDowned::Phase::Downed) {
			if (DiagBudget(id))
				SKSE::log::info("{} PROTECT player: {:.1f} damage absorbed while downed (F3).", kTag, -out);
			return 0.0f;
		}
		// S363 L1 (test 5: the second-blow rule "killed" protected Ronja -> released -> up -> down again, three times in
		// 5 s): a downed companion takes no harm at all, as the downed player (F3)
		if (IsCompanion(a_this) && g_api->GetPhase(id) == DeDDowned::Phase::Downed) {
			if (DiagBudget(id))
				SKSE::log::info("{} PROTECT {}: {:.1f} damage absorbed while downed (L1).", kTag, Name(a_this), -out);
			return 0.0f;
		}
		if (a_this->IsPlayerRef() && Now() < g_afterGuardUntil && hp + out <= 1.0f) {   // S363 K5
			SKSE::log::info("{} AFTER-GUARD: {:.1f} damage right after the \"after\" stood you up -> kept at 1, back to 30% (K5).", kTag, -out);
			SKSE::GetTaskInterface()->AddTask([]() {
				if (auto* pc = RE::PlayerCharacter::GetSingleton(); pc && !pc->IsDead()) {
					auto* av = pc->AsActorValueOwner();
					const float max = av->GetPermanentActorValue(RE::ActorValue::kHealth);
					const float cur = av->GetActorValue(RE::ActorValue::kHealth);
					if (cur < max * 0.3f) av->RestoreActorValue(RE::ActorValue::kHealth, max * 0.3f - cur);
				}
			});
			return keep < 0.0f ? T::func(a_this, a_av, keep) : 0.0f;
		}
		// S463: for 12 s after a down ends nothing takes the player or a companion below 1 health; the harm is ended again
		if (hp + out <= 1.0f && (a_this->IsPlayerRef() || IsCompanion(a_this)) && StandGuard(id)) {
			SKSE::log::info("{} STAND-GUARD {}: {:.1f} damage right after getting up -> kept at 1, the harm ended (S463).", kTag, Name(a_this), -out);
			QueueDispelHarm(id, "stand guard");
			return keep < 0.0f ? T::func(a_this, a_av, keep) : 0.0f;
		}
		if (hp + out > 0.0f) return T::func(a_this, a_av, a_delta);
		if (DiagBudget(id))
			SKSE::log::info("{} DIAG CLAMP[{}] victim={} delta={:.1f} returns={:.1f} | {}", kTag, a_who, Name(a_this), a_delta, out,
				DiagState(a_this));
		if (!(IsHumanoid(a_this) || a_this->IsPlayerRef())) return T::func(a_this, a_av, a_delta);
		const auto phase = g_api->GetPhase(id);
		auto* by = RecentAttacker(a_this, 30.0f);
		// S463: rolling damage - no blow in the last 0.75 s while harm works on health (poison, a spell or enchantment over
		// time, a harmful food) - never kills the party and never finishes a downed person; for anyone else the harm's
		// living caster counts as the attacker
		RE::Actor* harmBy = nullptr;
		std::string harmWhat;
		if (!FreshHit(id, 0.75f) && HarmOn(a_this, &harmBy, &harmWhat)) {
			const bool party = a_this->IsPlayerRef() || IsCompanion(a_this);
			const int chance = a_this->IsPlayerRef() ? g_set.chancePlayer : g_set.chanceCompanion;
			const bool standDown = a_this->IsPlayerRef() && g_api->GetSetting("state.dhlp", 0.0f) >= 0.5f;   // S371: a captivity mod
			if ((party && chance > 0 && !standDown && OtherDefeatMods().empty()) || phase == DeDDowned::Phase::Downed) {
				SKSE::log::info("{} LINGERING-HARM {}: {:.1f} from {} (cast by {}) would kill with no fresh blow -> kept at 1, the harm ended ({}) (S463).",
					kTag, Name(a_this), -out, harmWhat, harmBy ? Name(harmBy) : std::string("nobody"),
					party ? "rolling damage never kills the party" : "rolling damage never finishes a downed person");
				MarkDecided(id);
				QueueDispelHarm(id, "lingering harm");
				return keep < 0.0f ? T::func(a_this, a_av, keep) : 0.0f;
			}
			if (!by && harmBy && harmBy != a_this && !harmBy->IsDead()) {
				by = harmBy;
				SKSE::log::info("{} LINGERING-HARM {}: {} cast by {} counts as their blow (S463).", kTag, Name(a_this), harmWhat, Name(by));
			}
		}
		if (!by && phase == DeDDowned::Phase::None) {
			SKSE::log::info("{} LETHAL {} with no attacker and no harm from anyone: vanilla (fall, trap) (S463).", kTag, Name(a_this));
			return T::func(a_this, a_av, a_delta);
		}
		MarkDecided(id);
		t_inHook = true;
		const auto r = Decide(a_this, by, hp + out, "pre-damage");
		t_inHook = false;
		if (r == Lethal::Kill) return T::func(a_this, a_av, a_delta);
		SKSE::log::info("{} CAUGHT {} before the damage: {:.1f} -> {:.1f} (health {:.1f} -> {:.1f}, F1a / G1).", kTag, Name(a_this), out,
			keep, hp, hp + keep);
		return keep < 0.0f ? T::func(a_this, a_av, keep) : 0.0f;
	}

	// S363 G2 (user: downed people must not even try their own potions): Actor::DrinkPotion (vfunc 0x10F) refuses any
	// potion for an actor DeD holds Downed, except one DeD just handed them (GiveHealing). Their combat stays stopped
	// (H3), which is where NPCs decide to drink; any attempt that still arrives is logged, so a retry loop would show.
	std::mutex                               g_drinkMx;
	std::unordered_map<std::uint32_t, float> g_drinkLog;   // actor -> last BLOCKED-DRINK line
	// S363 J1: LoreRim's "Press E to Heal Followers" heals a downed follower with a dummy potion carrying the strength of
	// the player's best health potion (HealFollowers_PotDummy, ALCH 0x84B in "Press E To Heal Followers.esp"): the player
	// beside the follower spending a real potion - a helper's heal. Its drink is allowed and its effect counts (H2).
	RE::AlchemyItem*                                                   g_pressEPotion = nullptr;
	std::unordered_map<std::uint32_t, std::pair<std::uint32_t, float>> g_localGiven;   // actor -> (potion, when)

	std::uint32_t LocalGivenPotion(std::uint32_t a_id, float a_window)
	{
		std::lock_guard lk(g_drinkMx);
		const auto it = g_localGiven.find(a_id);
		return it != g_localGiven.end() && Now() - it->second.second <= a_window ? it->second.first : 0;
	}

	template <class T>
	bool DrinkThunk(RE::Actor* a_this, RE::AlchemyItem* a_potion, RE::ExtraDataList* a_extra)
	{
		if (a_this && a_potion && g_armed && Active() && !a_potion->IsFood() && !a_potion->IsPoison()) {
			const auto id = a_this->GetFormID();
			if (g_api->GetPhase(id) == DeDDowned::Phase::Downed && g_pressEPotion && a_potion == g_pressEPotion) {   // S363 J1
				{
					std::lock_guard lk(g_drinkMx);
					g_localGiven[id] = { a_potion->GetFormID(), Now() };
				}
				SKSE::log::info("{} PRESS-E heal: {} drinks Press E to Heal Followers' potion - a helper's heal (J1).", kTag, Name(a_this));
				return T::func(a_this, a_potion, a_extra);
			}
			if (g_api->GetPhase(id) == DeDDowned::Phase::Downed &&
				!(g_api->HealingGivenRecently && g_api->HealingGivenRecently(id))) {
				bool log = false;
				{
					std::lock_guard lk(g_drinkMx);
					auto& at = g_drinkLog[id];
					if (Now() - at > 2.0f) {
						at = Now();
						log = true;
					}
				}
				if (log)
					SKSE::log::info("{} BLOCKED-DRINK {} tried '{}' while downed: refused (only a helper's potion counts, G2).", kTag,
						Name(a_this), a_potion->GetName());
				return false;
			}
		}
		return T::func(a_this, a_potion, a_extra);
	}

	struct DrinkNPC
	{
		static bool thunk(RE::Actor* a_this, RE::AlchemyItem* a_potion, RE::ExtraDataList* a_extra) { return DrinkThunk<DrinkNPC>(a_this, a_potion, a_extra); }
		static inline REL::Relocation<decltype(thunk)> func;
	};

	struct DrinkPlayer
	{
		static bool thunk(RE::Actor* a_this, RE::AlchemyItem* a_potion, RE::ExtraDataList* a_extra) { return DrinkThunk<DrinkPlayer>(a_this, a_potion, a_extra); }
		static inline REL::Relocation<decltype(thunk)> func;
	};

	struct ClampNPC
	{
		static float thunk(RE::Actor* a_this, RE::ActorValue a_av, float a_delta) { return ClampThunk<ClampNPC>("npc", a_this, a_av, a_delta); }
		static inline REL::Relocation<decltype(thunk)> func;
	};

	struct ClampPlayer
	{
		static float thunk(RE::Actor* a_this, RE::ActorValue a_av, float a_delta) { return ClampThunk<ClampPlayer>("player", a_this, a_av, a_delta); }
		static inline REL::Relocation<decltype(thunk)> func;
	};

	// ---- H3: pacify enforcement ----
	// S363 F11: an attacker whose target is downed / pacified turns to the nearest valid target still standing (the player
	// first), or stops fighting when none is left. Throttled per attacker; the work runs on the game thread.
	std::mutex                               g_retargetMx;
	std::unordered_map<std::uint32_t, float> g_retargetAt;

	// ---- S363 L1-L6 (test 5 of [S363f]; Acheron's model, KrisV-777/Acheron src/Acheron/Defeat.cpp + Hooks/Hooks.cpp) ----
	// L2: the actors DeD holds pacified (DeDService IsPacified: Downed, Recovering, Restrained, scene-held) as a snapshot
	// the detection hook can read cheaply; refreshed each second and at every down. Undetected, they drop out of every
	// enemy's target list and the engine picks the next target itself (no forced retargeting).
	std::shared_mutex                 g_unseenMx;
	std::unordered_set<std::uint32_t> g_unseen;

	bool AnyUnseen()
	{
		std::shared_lock lk(g_unseenMx);
		return !g_unseen.empty();
	}

	bool Unseen(std::uint32_t a_id)
	{
		std::shared_lock lk(g_unseenMx);
		return g_unseen.contains(a_id);
	}

	void MarkUnseen(std::uint32_t a_id, bool a_on)
	{
		std::unique_lock lk(g_unseenMx);
		if (a_on) g_unseen.insert(a_id);
		else g_unseen.erase(a_id);
	}

	void RefreshUnseen()
	{
		std::vector<std::uint32_t> ids;
		{
			std::lock_guard lk(g_mx);
			ids.assign(g_posed.begin(), g_posed.end());
			for (const auto& [id, at] : g_downAt) ids.push_back(id);
			ids.insert(ids.end(), g_recovering.begin(), g_recovering.end());
		}
		{
			std::shared_lock lk(g_unseenMx);
			ids.insert(ids.end(), g_unseen.begin(), g_unseen.end());
		}
		ids.push_back(0x14);
		std::unordered_set<std::uint32_t> next;
		for (const auto id : ids) {
			auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
			const bool grace = id == 0x14 && Now() < g_wakeGraceUntil;   // S392
			if (!a || a->IsDead() || (!g_api->IsPacified(id) && !grace)) continue;
			// S369 Y5 belt: the player is undetectable ONLY while actually down or in a scene - never from a stale
			// restraint / scene count (an unseen player gets sneak attacks on everything and no enemy aggro)
			if (id == 0x14 && g_api->GetPhase(id) != DeDDowned::Phase::Downed && !InScene(a) && Now() >= g_wakeGraceUntil) continue;
			next.insert(id);
		}
		std::vector<std::uint32_t> added, gone;
		{
			std::unique_lock lk(g_unseenMx);
			for (const auto id : next)
				if (!g_unseen.contains(id)) added.push_back(id);
			for (const auto id : g_unseen)
				if (!next.contains(id)) gone.push_back(id);
			g_unseen = std::move(next);
		}
		for (const auto id : added)
			SKSE::log::info("{} UNSEEN {}: undetected by AI while pacified (L2).", kTag, Name(RE::TESForm::LookupByID<RE::Actor>(id)));
		for (const auto id : gone)
			SKSE::log::info("{} SEEN again {}: no longer pacified (L2).", kTag, Name(RE::TESForm::LookupByID<RE::Actor>(id)));
	}

	// Acheron's PacifyUnsafe: out of every combat group at once (detection paused while it runs)
	void LeaveCombat(RE::Actor* a_actor)
	{
		if (auto* pl = RE::ProcessLists::GetSingleton()) {
			const bool det = pl->runDetection;
			pl->runDetection = false;
			pl->ClearCachedFactionFightReactions();
			pl->StopCombatAndAlarmOnActor(a_actor, false);
			pl->runDetection = det;
		}
	}

	// L6: an enemy's combat target, logged once per change while anyone is pacified (the targeting trace)
	std::unordered_map<std::uint32_t, std::uint32_t> g_lastTarget;   // under g_retargetMx

	void TraceTarget(RE::Actor* a_actor, std::uint32_t a_target)
	{
		if (!a_actor || !AnyUnseen()) return;
		std::uint32_t old = 0;
		{
			std::lock_guard lk(g_retargetMx);
			auto& v = g_lastTarget[a_actor->GetFormID()];
			if (v == a_target) return;
			old = v;
			v = a_target;
		}
		SKSE::log::info("{} TARGET {}: {:08X} -> {:08X}{} (L6).", kTag, Name(a_actor), old, a_target,
			a_target && Unseen(a_target) ? " (a pacified actor)" : "");
	}

	// L3 (Acheron: WaitingForPlayer 1 + a blank package override): a downed companion stays where it fell. The vanilla
	// bleedout behaviour has movement clips, so a follow package walked downed Ronja after the player (test 5).
	void CallActorBool(RE::Actor* a_actor, const char* a_fn, bool a_value)
	{
		auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		if (!vm || !a_actor) return;
		auto* policy = vm->GetObjectHandlePolicy();
		const auto handle = policy ? policy->GetHandleForObject(static_cast<RE::VMTypeID>(RE::Actor::FORMTYPE), a_actor) : 0;
		if (!handle) return;
		RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
		auto* args = RE::MakeFunctionArguments(std::move(a_value));
		vm->DispatchMethodCall2(handle, "Actor", a_fn, args, cb);
		delete args;
	}

	void HoldPackage(RE::Actor* a_actor, bool a_on);   // below (S363 M7)

	void CallActorNoArgs(RE::Actor* a_actor, const char* a_fn)
	{
		auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		if (!vm || !a_actor) return;
		auto* policy = vm->GetObjectHandlePolicy();
		const auto handle = policy ? policy->GetHandleForObject(static_cast<RE::VMTypeID>(RE::Actor::FORMTYPE), a_actor) : 0;
		if (!handle) return;
		RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
		auto* args = RE::MakeFunctionArguments();
		vm->DispatchMethodCall2(handle, "Actor", a_fn, args, cb);
		delete args;
	}

	void QuestSetStage(RE::TESQuest* a_quest, std::int32_t a_stage)
	{
		auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		if (!vm || !a_quest) return;
		auto* policy = vm->GetObjectHandlePolicy();
		const auto handle = policy ? policy->GetHandleForObject(static_cast<RE::VMTypeID>(RE::TESQuest::FORMTYPE), a_quest) : 0;
		if (!handle) return;
		RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
		auto* args = RE::MakeFunctionArguments(std::move(a_stage));
		vm->DispatchMethodCall2(handle, "Quest", "SetStage", args, cb);
		delete args;
	}

	// S363 E9 / E10: off the horse, and back from a werewolf / vampire lord (as SexLab Defeat does: stage 100 of the
	// transformation quest) before the player's down
	void PrepPlayerDown(RE::Actor* a_pc)
	{
		if (a_pc->IsOnMount()) {
			CallActorNoArgs(a_pc, "Dismount");
			SKSE::log::info("{} DISMOUNT: the player goes down off the horse (E10).", kTag);
		}
		if (!IsHumanoid(a_pc)) {
			auto* dh = RE::TESDataHandler::GetSingleton();
			RE::TESQuest* qs[] = { RE::TESForm::LookupByID<RE::TESQuest>(0x0002BA16),   // PlayerWerewolfQuest
								   dh ? dh->LookupForm<RE::TESQuest>(0x0071D0, "Dawnguard.esm") : nullptr };   // DLC1PlayerVampireQuest
			for (auto* q : qs)
				if (q && q->IsRunning()) {
					QuestSetStage(q, 100);
					SKSE::log::info("{} SHIFT-BACK: {} stage 100 - the player changes back before the down (E9).", kTag, q->GetFormEditorID());
				}
		}
	}

	void Stay(RE::Actor* a_actor, bool a_on)
	{
		if (!a_actor || a_actor->IsPlayerRef() || !g_api) return;
		const auto key = std::format("stay.{:08X}", a_actor->GetFormID());
		auto* av = a_actor->AsActorValueOwner();
		const float prior = g_api->GetSetting(key.c_str(), 0.0f);   // the old WaitingForPlayer + 1 (0 = not held)
		if (a_on) {
			if (!IsCompanion(a_actor)) return;
			if (prior == 0.0f) g_api->SetSetting(key.c_str(), av->GetActorValue(RE::ActorValue::kWaitingForPlayer) + 1.0f);
			av->SetActorValue(RE::ActorValue::kWaitingForPlayer, 1.0f);
			HoldPackage(a_actor, true);   // S363 M7 (replaces L3's SetDontMove)
			a_actor->EvaluatePackage();
			SKSE::log::info("{} STAY {}: waits, does not move (L3 / M7).", kTag, Name(a_actor));
		} else if (prior != 0.0f) {
			av->SetActorValue(RE::ActorValue::kWaitingForPlayer, prior - 1.0f);
			g_api->SetSetting(key.c_str(), 0.0f);
			HoldPackage(a_actor, false);   // S363 M7
			CallActorBool(a_actor, "SetDontMove", false);   // a save from the L3 build may still carry it
			a_actor->EvaluatePackage();
			SKSE::log::info("{} STAY-END {}: moves and follows again (L3 / M7).", kTag, Name(a_actor));
		}
	}

	// L4: a heal running at a new down belongs to the time before it (test 5: the first Press E potion, still running,
	// stood Ronja up again 6 s after her next down). Ended at the down, as F4 ends the damage.
	int DispelHealthRestore(RE::Actor* a_actor)
	{
		auto* mt = a_actor->AsMagicTarget();
		if (!mt) return 0;
		int n = 0;
		mt->VisitActiveEffects([&](RE::ActiveEffect* a_e) {
			const auto* b = a_e ? a_e->GetBaseObject() : nullptr;
			// S363 M1: a value modifier only (a heal over time); a peak value modifier is a Fortify Health, and ending it
			// lowers maximum and current health (test 6: -25 -> below 0 -> the engine's bleedout -> Respawn)
			if (b && !b->IsDetrimental() && b->data.primaryAV == RE::ActorValue::kHealth && a_e->magnitude > 0.0f && a_e->duration > 0.0f &&
				b->GetArchetype() == RE::EffectSetting::Archetype::kValueModifier) {
				a_e->Dispel(true);
				++n;
			}
			return RE::BSContainer::ForEachResult::kContinue;
		});
		return n;
	}

	// L4 diagnostic: what keeps healing a downed actor (test 5: +18..20 health per 5 s, source unknown)
	void LogRegenSources(RE::Actor* a_actor, float a_gain)
	{
		std::string list;
		if (auto* mt = a_actor->AsMagicTarget()) {
			mt->VisitActiveEffects([&](RE::ActiveEffect* a_e) {
				const auto* b = a_e ? a_e->GetBaseObject() : nullptr;
				if (b && !b->IsDetrimental() && b->data.primaryAV == RE::ActorValue::kHealth && a_e->magnitude > 0.0f) {
					auto caster = a_e->caster.get();
					const char* sn = a_e->spell ? a_e->spell->GetFullName() : nullptr;
					list += std::format("{}{} [{}] mag {:.1f} by {}", list.empty() ? "" : "; ", b->GetFullName(), sn ? sn : "?", a_e->magnitude,
						caster ? Name(caster.get()) : std::string("none"));
				}
				return RE::BSContainer::ForEachResult::kContinue;
			});
		}
		auto* av = a_actor->AsActorValueOwner();
		SKSE::log::info("{} REGEN-SOURCE {}: +{:.1f} | HealRate {:.2f} HealRateMult {:.1f} in combat {} | effects: {} (L4).", kTag,
			Name(a_actor), a_gain, av->GetActorValue(RE::ActorValue::kHealRate), av->GetActorValue(RE::ActorValue::kHealRateMult),
			a_actor->IsInCombat(), list.empty() ? std::string("none") : list);
	}

	// L5: DeD supersedes Press E to Heal Followers while a companion is DeD-downed (its perk's Activate entry takes the
	// activation before DeD's TESNPC::Activate hook). The perk comes off the player, and back once nobody is down;
	// "presse.off" in the save's DeD settings gives it back after a load.
	RE::BGSPerk* g_pressEPerk = nullptr;

	void PressEPerkTick()
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!g_pressEPerk || !pc || !g_api) return;
		std::vector<std::uint32_t> ids;
		{
			std::lock_guard lk(g_mx);
			ids.assign(g_posed.begin(), g_posed.end());
		}
		int n = 0;
		for (const auto id : ids) {
			auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
			if (a && !a->IsDead() && IsCompanion(a) && g_api->GetPhase(id) == DeDDowned::Phase::Downed) ++n;
		}
		const bool off = g_api->GetSetting("presse.off", 0.0f) >= 0.5f;
		if (n > 0) {
			if (pc->HasPerk(g_pressEPerk)) {
				pc->RemovePerk(g_pressEPerk);
				if (!off) g_api->SetSetting("presse.off", 1.0f);
				SKSE::log::info("{} PRESS-E perk off ({} downed companion(s)): DeD handles the activation (L5).", kTag, n);
			}
		} else if (off) {
			if (!pc->HasPerk(g_pressEPerk)) pc->AddPerk(g_pressEPerk);
			g_api->SetSetting("presse.off", 0.0f);
			SKSE::log::info("{} PRESS-E perk back on: no companion is down (L5).", kTag);
		}
	}

	// L2 call hooks (Acheron's call sites). Written only when the byte at the site is a CALL for this runtime.
	struct DetectHook
	{
		static std::uint8_t* thunk(RE::Actor* a_viewer, RE::Actor* a_target, std::int32_t& a_detect, std::uint8_t& a4, std::uint8_t& a5,
			std::uint32_t& a6, RE::NiPoint3& a_pos, float& a8, float& a9, float& a10)
		{
			if (AnyUnseen() && ((a_target && Unseen(a_target->GetFormID())) || (a_viewer && Unseen(a_viewer->GetFormID())))) {
				a_detect = -1000;
				return nullptr;
			}
			return func(a_viewer, a_target, a_detect, a4, a5, a6, a_pos, a8, a9, a10);
		}
		static inline REL::Relocation<decltype(thunk)> func;
	};

	// S374 AA8: a restore-health effect landing on a downed actor - counted (someone else's, the potion DeD gave them,
	// Press E's) or refused (their own: potions, spells, scrolls, enchantments, by any engine path)
	std::unordered_map<std::uint32_t, float> g_healLanded;   // game thread: actor -> when a counted heal landed

	bool RestoresHealth(RE::MagicItem* a_item)
	{
		for (auto* e : a_item->effects) {
			const auto* b = e ? e->baseEffect : nullptr;
			if (b && !b->IsDetrimental() && b->data.primaryAV == RE::ActorValue::kHealth && e->effectItem.magnitude > 0.0f &&   // S381 AE7: a real amount
				(b->GetArchetype() == RE::EffectSetting::Archetype::kValueModifier || b->GetArchetype() == RE::EffectSetting::Archetype::kPeakValueModifier))
				return true;
		}
		return false;
	}

	struct MagicHitHook
	{
		static bool thunk(RE::MagicTarget* a_target, RE::MagicTarget::AddTargetData* a_data)
		{
			if (a_target && a_data && a_data->magicItem && g_api && Active() && a_data->magicItem->GetSpellType() != RE::MagicSystem::SpellType::kAbility) {
				auto* obj = a_target->GetTargetStatsObject();
				auto* t = obj ? obj->As<RE::Actor>() : nullptr;
				if (t && !t->IsDead() && g_api->GetPhase(t->GetFormID()) == DeDDowned::Phase::Downed && RestoresHealth(a_data->magicItem)) {
					const auto id = t->GetFormID();
					const auto item = a_data->magicItem->GetFormID();
					const bool given = (g_api->GivenPotion && g_api->GivenPotion(id) == item) || (g_pressEPotion && item == g_pressEPotion->GetFormID()) ||
									   LocalGivenPotion(id, 120.0f) == item;
					if (a_data->caster == t && !given) {
						if (DiagBudget(id))
							SKSE::log::info("{} BLOCKED-SELF-HEAL {}: {} (their own heal while downed) (AA8).", kTag, Name(t), a_data->magicItem->GetFullName());
						return false;
					}
					// S381 AE7 (a tester's log: an attacker's on-hit utility spell stood the player up 14 ms after the down;
					// user: "Enemy spells should not count"): a heal from someone fighting the downed actor is no rescue
					auto* healer = a_data->caster ? a_data->caster->As<RE::Actor>() : nullptr;
					const bool partyT = t->IsPlayerRef() || IsCompanion(t);
					bool enemy = false;
					if (healer && healer != t) {
						const auto hct = healer->IsInCombat() ? healer->GetActorRuntimeData().currentCombatTarget.get() : RE::NiPointer<RE::Actor>();
						enemy = healer->IsHostileToActor(t) || WouldAttack(healer, t) || (hct && hct.get() == t) ||
								(partyT && IsFoe(healer->GetFormID())) || g_api->GetAggressor(id) == healer->GetFormID();
					}
					if (enemy) {
						if (DiagBudget(id))
							SKSE::log::info("{} HEAL not counted for {}: {} from {} (an enemy's spell) (AE7).", kTag, Name(t),
								a_data->magicItem->GetFullName(), Name(healer));
					} else {
						g_healLanded[id] = Now();
						SKSE::log::info("{} HEAL-LANDED {}: {} from {} (counted) (AA8).", kTag, Name(t), a_data->magicItem->GetFullName(),
							healer ? Name(healer) : std::string("none"));
					}
				}
			}
			if (AnyUnseen() && a_target && a_data && a_data->magicItem) {
				auto* obj = a_target->GetTargetStatsObject();
				auto* t = obj ? obj->As<RE::Actor>() : nullptr;
				if (t && !t->IsDead() && Unseen(t->GetFormID()) && g_api && g_api->GetPhase(t->GetFormID()) == DeDDowned::Phase::Downed &&
					a_data->magicItem->GetSpellType() != RE::MagicSystem::SpellType::kAbility) {
					auto* caster = a_data->caster;
					const bool party = t->IsPlayerRef() || IsCompanion(t);
					const bool deliberate = caster && caster->IsPlayerRef() && !party;   // D-L1: the player's own spell on a downed enemy
					if (caster != t && !deliberate) {
						for (auto* e : a_data->magicItem->effects) {
							if (e && e->baseEffect && e->baseEffect->IsDetrimental()) {
								if (DiagBudget(t->GetFormID()))
									SKSE::log::info("{} BLOCKED-SPELL {} on downed {} (by {}) (L2b).", kTag, a_data->magicItem->GetFullName(), Name(t),
										caster ? Name(caster->As<RE::Actor>()) : std::string("none"));
								return false;
							}
						}
					}
				}
			}
			return func(a_target, a_data);
		}
		static inline REL::Relocation<decltype(thunk)> func;
	};

	template <class T>
	void CallHook(const char* a_name, REL::RelocationID a_id, std::size_t a_se, std::size_t a_ae)
	{
		if (REL::Module::IsVR()) {   // S453 (PR #4, unitek1): the VR call-site offsets are not known
			SKSE::log::warn("{} HOOK {} skipped on VR: call-site offset is unverified (S453).", kTag, a_name);
			return;
		}
		REL::Relocation<std::uintptr_t> at{ a_id, REL::VariantOffset(a_se, a_ae, a_se) };
		const auto op = *reinterpret_cast<const std::uint8_t*>(at.address());
		if (op != 0xE8) {
			SKSE::log::warn("{} HOOK {} skipped: byte 0x{:02X} at the call site is not a CALL on this runtime (L2).", kTag, a_name, op);
			return;
		}
		T::func = SKSE::GetTrampoline().write_call<5>(at.address(), T::thunk);
		SKSE::log::info("{} HOOK {} installed (call site).", kTag, a_name);
	}

	// ---- S363 M3 / M4 / M6 / M7 (test 6; Acheron's model: Defeat.cpp, EventSink.cpp, GameForms.h) ----
	// M3: the hand-back. The engine's essential bleedout on the player is what LoreRim Respawn waits on (10 s, then
	// `if (!player.IsBleedingOut()) return`). When DeD owns the player's fall, DeD takes the player out of it in time.
	struct Handback
	{
		bool  on = false;
		bool  forced = false;
		float started = 0.0f;
	} g_handback;

	bool InHandback(std::uint32_t a_id) { return a_id == 0x14 && g_handback.on; }

	// M4: the vanilla bleedout idles (Acheron: process->PlayIdle(victim, BleedoutStart)); the graph event is the
	// fallback (no process / no idle) and stays the player's pose (DeD's crawl and controls are built on it).
	RE::TESIdleForm* g_bleedStart = nullptr;   // Skyrim.esm 0x00013ECC
	RE::TESIdleForm* g_bleedStop = nullptr;    // Skyrim.esm 0x00013ECE

	// ---- S582 (S567 of the coming version, brought here: somebody tied while down lay back down a second later). Tied with
	// Baka's rope they stay in the tied pose. For DeD they stay Downed: timers, protection and turns are the same.
	struct StandState
	{
		int           step = 0;        // 0 out of the bleedout, 1 default state (the bound idle), 2 hold the spot, 3 standing
		float         at = 0.0f, checkAt = 0.0f;
		int           again = 0;       // how often it was started over
		RE::NiPoint3  spot{};
	};
	std::unordered_map<std::uint32_t, StandState> g_stand;      // game thread
	std::unordered_set<std::uint32_t>             g_standIds;   // the same ids, for the graph's callback thread
	std::shared_mutex                             g_standIdMx;

	bool Standing(std::uint32_t a_id)
	{
		std::shared_lock lk(g_standIdMx);
		return g_standIds.contains(a_id);
	}

	void StandAgain(std::uint32_t a_id)
	{
		SKSE::GetTaskInterface()->AddTask([a_id]() {
			if (const auto it = g_stand.find(a_id); it != g_stand.end() && it->second.step == 3) {
				it->second.step = 0;
				it->second.at = Now();
			}
		});
	}

	void PlayBleedout(RE::Actor* a_actor, bool a_start)
	{
		if (a_start && Standing(a_actor->GetFormID())) {   // S582: never laid down while tied
			StandAgain(a_actor->GetFormID());
			return;
		}
		auto* idle = a_start ? g_bleedStart : g_bleedStop;
		auto* proc = a_actor->GetActorRuntimeData().currentProcess;
		if (!a_actor->IsPlayerRef() && idle && proc && a_actor->Is3DLoaded())
			proc->PlayIdle(a_actor, idle, a_start ? nullptr : a_actor);
		else
			a_actor->NotifyAnimationGraph(a_start ? "BleedOutStart" : "BleedOutStop");
	}

	// S363 N1 (test 7: the player held in an animation-only pose while the engine said "alive" stood up every ~2 s - the
	// bleedout graph does not hold an actor the engine calls alive; Ronja, in the engine's own bleedout, never cycled):
	// the downed player lies in the engine's real bleedout state, set directly (not through a lethal blow, so the
	// bleedout event LoreRim Respawn waits on should not fire). Safety: if that event fires anyway, N1 is off for the
	// session (BleedoutSink) and M3's hand-back runs.
	bool  g_n1On = false;
	bool  g_n1Unsafe = false;
	float g_n1At = 0.0f;

	void PlayerBleedout(bool a_on)
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!pc || pc->IsDead()) return;
		if (a_on) {
			if (g_n1Unsafe || g_n1On) return;
			g_n1On = true;
			g_n1At = Now();
			pc->SetLifeState(RE::ACTOR_LIFE_STATE::kBleedout);
			SKSE::log::info("{} PLAYER-BLEEDOUT on (engine state, no event) (N1).", kTag);
		} else if (g_n1On) {
			g_n1On = false;
			if (pc->AsActorState()->IsBleedingOut()) pc->SetLifeState(RE::ACTOR_LIFE_STATE::kAlive);
			SKSE::log::info("{} PLAYER-BLEEDOUT off (N1).", kTag);
		}
	}

	// ---- S363 P2 (belt): the player's own life state is bleedout while downed, written straight into the actor state -
	// not through SetLifeState, which sends the bleedout event LoreRim Respawn waits on (test 8). The engine then sets
	// iState to bleedout itself, as it does for Ronja. P3 (suspenders): every frame the graph's iState is written to the
	// bleedout value read from the graph (iState_NPCBleedout), the life state is put back if anything changed it, and
	// both are paused while a scene or a victor's animated turn needs the player. Safety: a player bleedout event right
	// after P2 writes the state turns P2 off for the session (the hand-back then runs, as M3).
	bool          g_rawHold = false;
	bool          g_wasFirstPerson = false;   // S369 Y3: the view the player had at the down (given back after the wake-up)
	bool          g_rawUnsafe = false;
	bool          g_rawPaused = false;
	float         g_rawAt = 0.0f;
	std::int32_t  g_iStateBleedout = -1;

	void PlayerPose(bool a_on)
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		auto* st = pc ? pc->AsActorState() : nullptr;
		if (!pc || !st || pc->IsDead()) return;
		if (a_on) {
			if (g_rawUnsafe) {
				SKSE::log::info("{} PLAYER-POSE: P2 is off for this session (the bleedout event fired before) - graph pose only.", kTag);
				return;
			}
			// S369 Y3 belt (users: first person dead after a defeat, third person fine; a block brought it back): the
			// player lies down in THIRD person, as the engine's own bleedout does, so the first-person graph never
			// takes the bleedout behaviour. The POV switch stays off while down (PlayerControls); the view comes back
			// after the wake-up.
			if (auto* cam = RE::PlayerCamera::GetSingleton()) {
				if (cam->IsInFirstPerson()) g_wasFirstPerson = true;
				cam->ForceThirdPerson();
			}
			g_rawHold = true;
			g_rawPaused = false;
			g_rawAt = Now();
			// S397 (testers: TFC and photo modes never opened while down; a tester's build without this write opened them):
			// the engine refuses a free camera while the player's own life state is bleedout. With "Free camera while down"
			// on, the state is not written: DeD's graph hold (P3, every frame) keeps the player in the bleedout pose, the
			// raw hold keeps the movement keys, and the down itself is DeD's record - the encounter runs on it as before.
			const bool freeCam = Setting("camera.free") >= 0.5f;
			if (!freeCam) st->actorState1.lifeState = RE::ACTOR_LIFE_STATE::kBleedout;
			std::int32_t v = -1;
			if (pc->GetGraphVariableInt("iState_NPCBleedout", v)) g_iStateBleedout = v;
			SKSE::log::info("{} PLAYER-POSE on: {}, graph iState {} (P2 / P3{}).", kTag,
				freeCam ? "graph hold only - the engine state stays alive so a free camera can open" : "engine state bleedout (written, no event)",
				g_iStateBleedout, freeCam ? ", S397 free camera" : "");
		} else if (g_rawHold) {
			g_rawHold = false;
			g_rawPaused = false;
			if (st->IsBleedingOut()) st->actorState1.lifeState = RE::ACTOR_LIFE_STATE::kAlive;
			SKSE::log::info("{} PLAYER-POSE off: engine state alive (P2).", kTag);
		}
	}

	// S363 T1 (test 11b: after the fade the player was stuck in a third-person camera, no camera switch, no DeD menu,
	// only forward / back): P2 writes the life state directly, and the engine changes the player CAMERA state only
	// inside SetLifeState. Writing the state back to alive left the camera in its bleedout state (earlier tests hid it:
	// the fade moved the party into another worldspace, and the cell load reset the camera). Put it back to third person.
	void ResetBleedoutCamera(const char* a_why)
	{
		auto* cam = RE::PlayerCamera::GetSingleton();
		if (!cam || REL::Module::IsVR()) return;
		if (!cam->IsCurrentState(RE::CameraStates::kBleedout, RE::CameraStates::kVRBleedout)) return;
		auto& st = cam->GetRuntimeData().cameraStates[RE::CameraStates::kThirdPerson];
		if (!st) return;
		cam->SetState(st.get());
		SKSE::log::info("{} CAMERA: out of the bleedout camera state -> third person ({}) (T1).", kTag, a_why);
	}

	// ---- S369 Y3: the player's animation graphs one by one. The player has two (third person and first person,
	// told apart by the project name). pc->SetGraphVariableInt writes BOTH; P3's per-frame bleedout iState therefore
	// reached the first-person graph, which has no iState generator of its own and kept the bleedout behaviour after
	// the stand-up (first person dead until a block re-wrote iState). Writes now go to the active graph only.
	RE::BSTSmartPointer<RE::BSAnimationGraphManager> GraphsOf(RE::Actor* a_actor)
	{
		RE::BSTSmartPointer<RE::BSAnimationGraphManager> mgr;
		if (a_actor) a_actor->GetAnimationGraphManager(mgr);
		return mgr;
	}

	bool IsFirstPersonGraph(const RE::BShkbAnimationGraph* a_g)
	{
		const char* n = a_g ? a_g->projectName.c_str() : nullptr;
		return n && (std::strstr(n, "FirstPerson") || std::strstr(n, "firstperson") || std::strstr(n, "1stPerson"));
	}

	void SetActiveGraphInt(RE::Actor* a_actor, const char* a_var, std::int32_t a_v)
	{
		auto mgr = GraphsOf(a_actor);
		if (!mgr || mgr->graphs.empty()) return;
		const auto i = mgr->GetRuntimeData().activeGraph;
		if (i < mgr->graphs.size() && mgr->graphs[i]) mgr->graphs[i]->SetGraphVariableInt(a_var, a_v);
	}

	void SetActiveGraphFloat(RE::Actor* a_actor, const char* a_var, float a_v)
	{
		auto mgr = GraphsOf(a_actor);
		if (!mgr || mgr->graphs.empty()) return;
		const auto i = mgr->GetRuntimeData().activeGraph;
		if (i < mgr->graphs.size() && mgr->graphs[i]) mgr->graphs[i]->SetGraphVariableFloat(a_var, a_v);
	}

	// "3P 0, 1P 5" - every graph's iState, for the audit lines
	std::string GraphStates(RE::Actor* a_actor)
	{
		auto mgr = GraphsOf(a_actor);
		if (!mgr) return "no graphs";
		std::string out;
		for (std::uint32_t i = 0; i < mgr->graphs.size(); ++i) {
			const auto& g = mgr->graphs[i];
			if (!g) continue;
			int v = -1;
			g->GetGraphVariableInt("iState", v);
			out += std::format("{}{} iState {}{}", out.empty() ? "" : ", ", IsFirstPersonGraph(g.get()) ? "1P" : "3P", v,
				i == mgr->GetRuntimeData().activeGraph ? " (active)" : "");
		}
		return out.empty() ? "no graphs" : out;
	}

	// the cure: a graph still holding the bleedout iState while the player is not down gets the third-person graph's
	// engine-computed value (0 when that one is stuck too). Returns how many graphs it fixed.
	int CleanPlayerGraphs(const char* a_why)
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!pc || g_iStateBleedout < 0 || g_api->GetPhase(0x14) == DeDDowned::Phase::Downed) return 0;
		auto mgr = GraphsOf(pc);
		if (!mgr) return 0;
		int normal = 0;
		for (const auto& g : mgr->graphs) {
			int v = -1;
			if (g && !IsFirstPersonGraph(g.get()) && g->GetGraphVariableInt("iState", v) && v != g_iStateBleedout && v >= 0) normal = v;
		}
		int fixed = 0;
		for (const auto& g : mgr->graphs) {
			int v = -1;
			if (!g || !g->GetGraphVariableInt("iState", v) || v != g_iStateBleedout) continue;
			g->SetGraphVariableInt("iState", normal);
			++fixed;
			SKSE::log::info("{} GRAPH {} ({}): iState {} -> {} - out of the bleedout behaviour ({}) (Y3).", kTag,
				IsFirstPersonGraph(g.get()) ? "first person" : "third person", g->projectName.c_str(), v, normal, a_why);
		}
		return fixed;
	}

	// N1b: replayed inside the graph's own callback (Acheron's way) - no stand-up frames
	void PlayBleedoutNow(RE::Actor* a_actor)
	{
		if (Standing(a_actor->GetFormID())) return;   // S582
		auto* proc = a_actor->GetActorRuntimeData().currentProcess;
		if (g_bleedStart && proc && a_actor->Is3DLoaded())
			proc->PlayIdle(a_actor, g_bleedStart, a_actor);
		else {
			const auto h = a_actor->GetHandle();
			SKSE::GetTaskInterface()->AddTask([h]() {
				if (auto a = h.get()) a->NotifyAnimationGraph("BleedOutStart");
			});
		}
	}

	// M6: put back at once (Acheron's MTState sink): the graph reports MTState when the actor is back in normal
	// movement; a downed actor DeD holds goes straight back into the bleedout idle.
	std::unordered_map<std::uint32_t, float> g_reposeLog;   // under g_reposeMx (N1b: the graph's callback thread too)
	std::mutex                               g_reposeMx;

	// S377 AC2 (second test run: T06 Ronja, T07-T10 you - a re-down 1.5-2 s after DeD stood the actor up; from then the
	// graph left bleedout every 2.05 s, the same-frame re-pose replayed the fall each time and the fall's root motion slid
	// the actor ~125 units back, 9 times in 18 s): (c) a down inside a get-up waits with its bleedout start until 2.5 s
	// after the stand-up; (a) each re-pose writes the bleedout iState (NPCs; P3 does it for the player every frame);
	// (b) the same-frame re-pose is counted: after 3 in 10 s DeD logs the graph once and holds the actor where it lies.
	std::unordered_map<std::uint32_t, float> g_upAt;   // under g_reposeMx: when DeD last stood the actor up
	struct ReposeLoop
	{
		int   n = 0;
		float first = 0.0f;
		float last = -100.0f;   // S534
		bool  anchored = false;
	};
	std::unordered_map<std::uint32_t, ReposeLoop>     g_reposeLoop;   // under g_reposeMx
	std::vector<std::pair<std::uint32_t, float>>      g_posePending;  // game thread: the actor, when its bleedout start plays
	std::unordered_map<std::uint32_t, RE::NiPoint3>   g_anchor;       // game thread: where an anchored actor is held
	// S534 (the [S531] test: "the down was being set and broken several times in a row"): the second time the graph leaves
	// bleedout within 4 s, DeD lets it settle and plays ONE bleedout start 0.6 s later, instead of a fall per event.
	std::unordered_map<std::uint32_t, float>          g_poseSettle;   // under g_reposeMx: settling until

	bool Settling(std::uint32_t a_id)
	{
		std::lock_guard lk(g_reposeMx);
		const auto it = g_poseSettle.find(a_id);
		if (it == g_poseSettle.end()) return false;
		if (Now() > it->second) {
			g_poseSettle.erase(it);
			return false;
		}
		return true;
	}

	void HoldBleedoutVars(RE::Actor* a_actor)
	{
		if (!a_actor || a_actor->IsPlayerRef() || Standing(a_actor->GetFormID())) return;   // the player: P3 (active graph only, never first person); S582
		std::int32_t v = -1;
		if (a_actor->GetGraphVariableInt("iState_NPCBleedout", v) && v >= 0) a_actor->SetGraphVariableInt("iState", v);
	}

	bool TurnAnimates(std::uint32_t a_id);   // below (S363 flow)

	// ---- S432 "Tie up" with a way out (docs/specs/ded-naked-defeat-takeover-spec.md section 9). A victor's outcome: Baka
	// plays the tying and reports it done; from there the player's bonds are DeD's. The bond itself is DeDService's
	// restraint "baka_tie" (saved, its own game-time limit, the downed timer waits, ended by Baka's Untie and by Panic
	// Reset); this state is what goes with it: how loose the knots are, the pose, the input, one open question to the AI.
	struct TieState
	{
		bool          on = false;
		bool          waiting = false;     // the victors have had their turns; only the bonds hold the player
		bool          grabbed = false;     // grabbed again once already
		std::uint32_t regrabBy = 0;        // the victor whose queued tie is the second grab
		float         loose = 0.0f;        // 0 tight .. 1 free
		float         endDay = 0.0f;       // game days passed when the knots give (0 = unknown, after a load)
		float         upSince = 0.0f;
		int           uses = 0;
		int           poseStep = 0;        // 0 sheathe, 1 default state, 2 the bound pose, 3 posed
		float         poseAt = 0.0f, poseOkAt = 0.0f;
		int           poseFails = 0;
		bool          poseFailed = false;  // the bound pose does not hold: DeD's downed pose is used instead
		int           side = 0, pulls = 0;
		float         pullAt = 0.0f, nextTry = 0.0f, hintAt = -100.0f;
		bool          asking = false, askFree = false;
		std::uint32_t asker = 0;
		float         askedAt = 0.0f, noticedAt = -100.0f;
		RE::NiPoint3  spot{};              // S443: where the bound pose took hold
		bool          spotSet = false;
		float         ctlLogAt = -100.0f, lostLogAt = -100.0f;
		int           hudLoose = -2;       // S443: what the bound prompt shows (-1 hidden, -2 never sent)
		std::string   hudWarn;             // S444b: the sale line it shows
		bool          selfTry = false;     // S530: the knots work loose by themselves now (no bar, or a free camera)
		int           lazySteps = 0;       // S530 Lazy Escape: presses so far
		int           hudReady = -1;       // S530: what the one button shows (0 wait, 1 press)
	} g_tie;
	std::atomic<bool>                 g_tieRepose{ false };   // the graph left the bound pose (its callback thread)

	// S444: the bound stretch - the victors' extra turns while the player lies bound, then the wait before the fade
	struct BoundStretch
	{
		bool                                    started = false;   // the extra turns were handed out
		int                                     granted = 0;       // extra turns in all (3..6); added to the encounter's turn limit
		std::unordered_map<std::uint32_t, int>  asks;              // victor -> extra turns still theirs
		float                                   waited = 0.0f;     // seconds bound since the last turn (pauses not counted)
		float                                   lastAt = 0.0f;
		bool                                    logged = false;
	} g_bound;

	// S444b: a sale waiting for its time - the victor tied the target first and said so
	struct Sale
	{
		std::uint32_t victor = 0, target = 0;
		std::string   action;              // sell / enslave
		bool          tied = false;        // the target has been bound for it
		float         waited = 0.0f;       // seconds since (game running)
		float         since = 0.0f;        // when it was promised
	};
	std::vector<Sale> g_sales;
	float             g_saleLast = 0.0f;

	float SaleLeft(std::uint32_t a_target)   // seconds left, -1 = none
	{
		for (const auto& x : g_sales)
			if (x.target == a_target && x.tied) return std::max(0.0f, std::clamp(Setting("tie.sellwait"), 1.0f, 10.0f) * 60.0f - x.waited);
		return -1.0f;
	}
	std::unordered_map<std::uint32_t, std::string> g_saleOut;   // S456: a companion handed over for a sale (their encounter key), until Baka reports
	std::unordered_set<std::uint32_t> g_tieGiven;             // tied once this encounter already

	bool TiedByDeD(std::uint32_t a_id)
	{
		if (!g_api || !g_api->IsRestrained(a_id)) return false;
		char src[64]{};
		g_api->GetRestrainedSource(a_id, src, sizeof(src));
		return std::string_view(src) == "baka_tie";
	}

	// the bound pose owns the player's body (a scene or an animated turn still comes first)
	bool TiePose(std::uint32_t a_id)
	{
		return a_id == 0x14 && g_tie.on && !g_tie.poseFailed && g_api && g_api->GetPhase(0x14) == DeDDowned::Phase::Downed;
	}

	// ---- S443 (user's 0.6.5 test: "I found myself not knowing what to do once tied ... on-screen visual prompts would be
	// useful"): the bound prompt, DeD's HUD view downed.bound (Magelight/DeD/views/downed/bound), shown while you are bound
	// and can struggle. The keys are the ones mapped to Strafe Left / Right.
	std::string KeyName(std::uint32_t a_dik)
	{
		static const char* row1 = "QWERTYUIOP";   // 0x10-0x19
		static const char* row2 = "ASDFGHJKL";    // 0x1E-0x26
		static const char* row3 = "ZXCVBNM";      // 0x2C-0x32
		if (a_dik >= 0x10 && a_dik <= 0x19) return std::string(1, row1[a_dik - 0x10]);
		if (a_dik >= 0x1E && a_dik <= 0x26) return std::string(1, row2[a_dik - 0x1E]);
		if (a_dik >= 0x2C && a_dik <= 0x32) return std::string(1, row3[a_dik - 0x2C]);
		if (a_dik >= 0x02 && a_dik <= 0x0B) return std::string(1, "1234567890"[a_dik - 0x02]);
		switch (a_dik) {
		case 0xCB: return "LEFT";    // the page draws an arrow
		case 0xCD: return "RIGHT";
		case 0xC8: return "UP";
		case 0xD0: return "DOWN";
		default: return {};
		}
	}

	std::pair<std::string, std::string> TieKeyCaps()
	{
		std::string l = "STRAFE L", r = "STRAFE R";
		if (auto* map = RE::ControlMap::GetSingleton()) {
			if (auto n = KeyName(map->GetMappedKey("Strafe Left", RE::INPUT_DEVICE::kKeyboard)); !n.empty()) l = n;
			if (auto n = KeyName(map->GetMappedKey("Strafe Right", RE::INPUT_DEVICE::kKeyboard)); !n.empty()) r = n;
		}
		return { l, r };
	}

	std::string TieKeys()
	{
		const auto [l, r] = TieKeyCaps();
		auto word = [](const std::string& k) { return k == "LEFT" ? std::string("Left arrow") : k == "RIGHT" ? std::string("Right arrow") : k; };
		return word(l) + " and " + word(r);
	}

	// S443 (user: "images of the keys you need to press, ideally with them flashing"): the page draws the two keycaps and
	// lights them in turn; the side the player presses lights too (dedBoundPress)
	void TieHudPress(int a_side)
	{
		if (g_tie.hudLoose < 0 || !g_ui || !g_ui->InvokeView) return;
		g_ui->InvokeView("downed", "bound", std::format("window.dedBoundPress && window.dedBoundPress({})", a_side).c_str());
	}

	// a_loose < 0 hides it
	int TieBarMode() { return static_cast<int>(Setting("tie.bar") + 0.5f); }   // S530: 0 off, 1 tap in turn, 2 Lazy Escape

	void TieHud(float a_loose)
	{
		const bool lazy = TieBarMode() == 2;   // S530
		const int ready = lazy && a_loose >= 0.0f ? (Now() >= g_tie.nextTry ? 1 : 0) : -1;
		const int pct = a_loose < 0.0f ? -1 : static_cast<int>(a_loose * 100.0f + 0.5f);
		std::string warn;   // S444b
		if (pct >= 0)
			if (const float left = SaleLeft(0x14); left >= 0.0f)
				warn = std::format("They mean to sell you - {}:{:02d}", static_cast<int>(left) / 60, static_cast<int>(left) % 60);   // draft (register 135)
		if ((pct == g_tie.hudLoose && warn == g_tie.hudWarn && ready == g_tie.hudReady) || !g_ui || !g_ui->InvokeView) return;
		const bool first = g_tie.hudLoose < 0 && pct >= 0;
		g_tie.hudLoose = pct;
		g_tie.hudWarn = warn;
		g_tie.hudReady = ready;
		std::string js;
		if (pct < 0) {
			js = "window.dedBound && window.dedBound(null)";
		} else {
			const auto [kl, kr] = TieKeyCaps();
			nlohmann::json j{ { "title", "Bound" },   // draft (register 134)
				{ "left", kl }, { "right", kr },
				{ "hint", lazy ? "One press for each break (or the left stick)" : "Tap in turn to work the knots (or the left stick)" },   // drafts (register 134 / 192)
				{ "lazy", lazy }, { "ready", ready == 1 }, { "step", g_tie.lazySteps },   // S530
				{ "meter", std::format("Knots {}% loose", pct) },   // draft (register 134)
				{ "warn", warn },   // S444b
				{ "loose", pct } };
			js = "window.dedBound && window.dedBound(" + j.dump() + ")";
		}
		const bool ok = g_ui->InvokeView("downed", "bound", js.c_str());
		if (first || pct < 0)
			SKSE::log::info("{} TIE prompt {} ({}) (S443).", kTag, pct < 0 ? "hidden" : "shown", ok ? "sent to the view" : "no DeD view - Magelight or DeDService missing");
	}

	// S443 (user's 0.6.5 test: bound, then able to get up and kill the victor; the log: Devious Devices NG's UpdateControls
	// every ~8 s): while bound the player is alive for the pose, so DeD's control lock is the only thing that holds them -
	// it is put back every frame. Looking, the menus and DeD's own raw input (the struggle, held Jump) stay.
	void TieHoldControls(const char* a_what = "TIE", const char* a_tag = "S443")
	{
		auto* map = RE::ControlMap::GetSingleton();
		auto* cam = RE::PlayerCamera::GetSingleton();
		if (!map) return;
		using F = RE::UserEvents::USER_EVENT_FLAG;
		const bool freeCam = cam && cam->IsInFreeCameraMode();   // AE8: a free camera flies on the movement input
		std::string back;
		const std::pair<F, const char*> flags[] = { { F::kMovement, "movement" }, { F::kFighting, "fighting" }, { F::kActivate, "activate" },
			{ F::kJumping, "jumping" }, { F::kSneaking, "sneaking" } };
		for (const auto& [f, n] : flags) {
			if (f == F::kMovement && freeCam) continue;
			if (!map->AreControlsEnabled(f)) continue;
			map->ToggleControls(f, false, false);
			back += back.empty() ? n : std::string(", ") + n;
		}
		if (!back.empty() && Now() - g_tie.ctlLogAt > 5.0f) {
			g_tie.ctlLogAt = Now();
			SKSE::log::info("{} {} controls re-held: {} had been turned back on by something else ({}).", kTag, a_what, back, a_tag);
		}
	}

	void TieOff(const char* a_why)
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		const bool was = g_tie.on;
		if (was && pc && g_tie.poseStep >= 2 && !InScene(pc) && !TurnAnimates(0x14)) pc->NotifyAnimationGraph("IdleForceDefaultState");
		g_tie.on = false;
		g_tie.waiting = false;
		g_tie.poseStep = 0;
		g_tie.pulls = 0;
		g_tie.spotSet = false;
		TieHud(-1.0f);   // S443
		const bool held = TiedByDeD(0x14);
		if (held) g_api->SetRestrained(0x14, false, "baka_tie", 0.0f);
		if (was || held) SKSE::log::info("{} TIE off: {} (S432).", kTag, a_why);
	}

	void TiePoseHold(RE::PlayerCharacter* a_pc)
	{
		const float now = Now();
		if (g_tie.poseStep == 3 && !g_tieRepose && now - g_tie.poseOkAt >= 1.0f) {   // S443: polled too - the callback missed it
			const auto* st = a_pc->AsActorState();
			const bool drawn = st && st->IsWeaponDrawn();
			const float moved = g_tie.spotSet ? a_pc->GetPosition().GetDistance(g_tie.spot) : 0.0f;
			if (drawn || moved > 60.0f) {
				g_tieRepose = true;
				if (now - g_tie.lostLogAt > 2.0f) {
					g_tie.lostLogAt = now;
					SKSE::log::info("{} TIE pose check: {} - the bound pose is put back (S443).", kTag,
						drawn ? std::string("a weapon is out") : std::format("moved {:.0f} units", moved));
				}
			}
		}
		if (g_tie.poseStep == 3) {
			if (!g_tieRepose.exchange(false) || now - g_tie.poseOkAt < 1.0f) return;
			if (now - g_tie.poseOkAt > 30.0f) g_tie.poseFails = 0;
			++g_tie.poseFails;
			SKSE::log::info("{} TIE pose lost ({}): asked again (S432).", kTag, g_tie.poseFails);
			g_tie.poseStep = 0;   // S443: from the sheathe step - a drawn weapon makes the graph refuse the pose
			g_tie.poseAt = now + 0.1f;
		}
		if (now < g_tie.poseAt) return;
		if (g_tie.poseFails >= 4) {
			g_tie.poseFailed = true;
			SKSE::log::warn("{} TIE pose: Babo_Captured_A1 does not hold on the player - the downed pose is used instead (S432).", kTag);
			return;
		}
		if (g_tie.poseStep == 0) {
			const bool drawn = a_pc->AsActorState() && a_pc->AsActorState()->IsWeaponDrawn();
			if (drawn) a_pc->DrawWeaponMagicHands(false);   // the graph refuses idles with a weapon drawn
			g_tie.poseAt = now + (drawn ? 1.2f : 0.1f);
			g_tie.poseStep = 1;
		} else if (g_tie.poseStep == 1) {
			a_pc->NotifyAnimationGraph("IdleForceDefaultState");
			g_tie.poseAt = now + 0.25f;
			g_tie.poseStep = 2;
		} else {
			const bool ok = a_pc->NotifyAnimationGraph("Babo_Captured_A1");
			g_tieRepose = false;
			g_tie.poseOkAt = now;
			if (ok) {
				g_tie.poseStep = 3;
				if (!g_tie.spotSet) {   // S443
					g_tie.spot = a_pc->GetPosition();
					g_tie.spotSet = true;
				}
				SKSE::log::info("{} TIE pose on (Babo_Captured_A1) (S432).", kTag);
			} else {
				++g_tie.poseFails;
				g_tie.poseStep = 1;
				g_tie.poseAt = now + 1.0f;
				SKSE::log::info("{} TIE pose refused by the graph ({}) (S432).", kTag, g_tie.poseFails);
			}
		}
	}

	// S432: a child anywhere near - no tying
	bool ChildNear(RE::PlayerCharacter* a_pc)
	{
		bool found = false;
		if (auto* pl = RE::ProcessLists::GetSingleton(); pl && a_pc)
			pl->ForEachHighActor([&](RE::Actor* a) {
				if (a && !a->IsDead() && a->IsChild() && a->GetDistance(a_pc) < 4096.0f) {
					found = true;
					return RE::BSContainer::ForEachResult::kStop;
				}
				return RE::BSContainer::ForEachResult::kContinue;
			});
		return found;
	}

	struct ReposeTry
	{
		int   n = 0;
		float first = 0.0f;
		float yieldUntil = 0.0f;
	};
	std::unordered_map<std::uint32_t, ReposeTry> g_reposeTry;   // S369 Y2 (under g_reposeMx)

	void ReposeIfHeld(std::uint32_t a_id, const char* a_why, bool a_now = false)
	{
		if (TurnAnimates(a_id)) return;   // S363 flow: the struggle / chokedown / Baka's outcome has the victim
		if (TiePose(a_id)) {   // S432: bound - the bound pose is put back, never the bleedout
			if (a_now) g_tieRepose = true;
			return;
		}
		if (Standing(a_id)) return;   // S582: StandFrame keeps the tied pose
		auto* a = RE::TESForm::LookupByID<RE::Actor>(a_id);
		if (!a || a->IsDead() || !Active() || g_api->GetPhase(a_id) != DeDDowned::Phase::Downed || InHandback(a_id) || InScene(a)) return;
		if (BakaBusy(a_id)) return;   // S519g (a)
		{
			std::lock_guard lk(g_mx);
			if (!g_posed.contains(a_id)) return;
		}
		if (Settling(a_id)) return;   // S534
		// S369 Y2 (user log: a companion Baka handed down mid-struggle was re-posed every second for 30 s - the "perpetual
		// Baka animation" - her graph held in the struggle pair's last frame): try plain, then IdleForceDefaultState
		// first, then a stagger to break a held pose; after 9 tries in 20 s DeD yields for 20 s and logs what it sees.
		if (!a_now) {
			int n = 0;
			{
				std::lock_guard lk(g_reposeMx);
				auto& t = g_reposeTry[a_id];
				const float now = Now();
				if (now < t.yieldUntil) return;
				if (now - t.first > 20.0f) {
					t.n = 0;
					t.first = now;
				}
				n = ++t.n;
				if (n >= 9) {
					t.n = 0;
					t.first = now;
					t.yieldUntil = now + 20.0f;
				}
			}
			if (n >= 9) {
				bool ib = false;
				a->GetGraphVariableBool("IsBleedingOut", ib);
				std::int32_t is = -1;
				a->GetGraphVariableInt("iState", is);
				SKSE::log::info("{} REPOSE yields 20 s on {}: 9 tries did not hold (graph IsBleedingOut {}, iState {}, life {}, in combat {}, "
								"AI driven package {:08X}) (Y2).", kTag, Name(a), ib, is,
					a->AsActorState() ? static_cast<int>(a->AsActorState()->GetLifeState()) : -1, a->IsInCombat(),
					a->GetCurrentPackage() ? a->GetCurrentPackage()->GetFormID() : 0);
				return;
			}
			if (n >= 6) a->NotifyAnimationGraph("staggerStart");
			if (n >= 3) a->NotifyAnimationGraph("IdleForceDefaultState");
		}
		bool loopLog = false, settle = false;
		if (a_now) {   // S377 AC2 (b): count the same-frame re-poses (Y2's cap above counts only the slower path)
			std::lock_guard lk(g_reposeMx);
			auto& l = g_reposeLoop[a_id];
			const float now = Now();
			if (now - l.first > 10.0f) {
				l.n = 0;
				l.first = now;
			}
			if (++l.n >= 3 && !l.anchored) {
				l.anchored = true;
				loopLog = true;
			}
			if (l.n >= 2 && now - l.last < 4.0f) {   // S534
				settle = true;
				g_poseSettle[a_id] = now + 1.2f;
			}
			l.last = now;
		}
		if (loopLog) {
			bool ib = false;
			a->GetGraphVariableBool("IsBleedingOut", ib);
			std::int32_t is = -1, nb = -1;
			a->GetGraphVariableInt("iState", is);
			a->GetGraphVariableInt("iState_NPCBleedout", nb);
			const auto pos = a->GetPosition();
			SKSE::log::info("{} REPOSE-LOOP {}: 3 same-frame re-poses in 10 s - graph IsBleedingOut {}, iState {} (bleedout {}), life {}, "
							"package {:08X}, at ({:.0f}, {:.0f}) -> held where it lies from now (AC2).", kTag, Name(a), ib, is, nb,
				a->AsActorState() ? static_cast<int>(a->AsActorState()->GetLifeState()) : -1,
				a->GetCurrentPackage() ? a->GetCurrentPackage()->GetFormID() : 0, pos.x, pos.y);
			const auto h = a->GetHandle();
			SKSE::GetTaskInterface()->AddTask([h, a_id]() {
				if (auto x = h.get()) g_anchor[a_id] = x->GetPosition();
			});
		}
		if (settle) {   // S534: one bleedout start once the graph is quiet (the waiting list is the game thread's)
			SKSE::log::info("{} REPOSE-SETTLE {}: the graph left bleedout again within 4 s ({}) -> one bleedout start in 0.6 s, no fall per event (S534).",
				kTag, Name(a), a_why);
			SKSE::GetTaskInterface()->AddTask([a_id]() {
				std::erase_if(g_posePending, [&](const auto& p) { return p.first == a_id; });
				g_posePending.emplace_back(a_id, Now() + 0.6f);
			});
			return;
		}
		HoldBleedoutVars(a);   // S377 AC2 (a)
		if (a_now) PlayBleedoutNow(a);   // S363 N1b
		else PlayBleedout(a, true);
		std::lock_guard lk(g_reposeMx);
		if (Now() - g_reposeLog[a_id] > 1.0f) {
			g_reposeLog[a_id] = Now();
			SKSE::log::info("{} REPOSE {}: the graph left bleedout ({}) -> BleedoutStart again{} (M6).", kTag, Name(a), a_why,
				a_now ? " in the same frame (N1b)" : "");
		}
	}

	struct GraphSink : RE::BSTEventSink<RE::BSAnimationGraphEvent>
	{
		RE::BSEventNotifyControl ProcessEvent(const RE::BSAnimationGraphEvent* a_ev, RE::BSTEventSource<RE::BSAnimationGraphEvent>*) override
		{
			if (!a_ev || !a_ev->holder || a_ev->tag != "MTState") return RE::BSEventNotifyControl::kContinue;
			const auto* a = a_ev->holder->As<RE::Actor>();
			if (!a) return RE::BSEventNotifyControl::kContinue;
			const auto id = a->GetFormID();
			if (Unseen(id)) ReposeIfHeld(id, "MTState", true);   // S363 N1b: inside the callback, as Acheron does
			return RE::BSEventNotifyControl::kContinue;
		}
	};
	GraphSink g_graphSink;

	// M7: hold still (Acheron's blank package, D-L3 / D-M3): DeD_DownedHoldPackage (DeD_Framework.esp 0x807, the vanilla
	// DoNothing template) as a PapyrusUtil package override, then EvaluatePackage once the call has run.
	RE::TESPackage* g_holdPackage = nullptr;
	bool            g_papyrusUtil = false;

	struct EvaluateAfter : RE::BSScript::IStackCallbackFunctor
	{
		explicit EvaluateAfter(RE::Actor* a_actor) : actor(a_actor->GetHandle()) {}
		void operator()(RE::BSScript::Variable) override
		{
			const auto h = actor;
			SKSE::GetTaskInterface()->AddTask([h]() {
				if (auto a = h.get()) a->EvaluatePackage();
			});
		}
		void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&) override {}
		RE::ActorHandle actor;
	};

	void HoldPackage(RE::Actor* a_actor, bool a_on)
	{
		static bool warned = false;
		if (!g_holdPackage || !g_papyrusUtil) {
			if (!warned) {
				warned = true;
				SKSE::log::warn("{} HOLD-PACKAGE skipped: {} (M7).", kTag, !g_holdPackage ? "no DeD_DownedHoldPackage (an older DeD_Framework.esp)" : "no PapyrusUtil");
			}
			return;
		}
		auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		if (!vm) return;
		RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb{ new EvaluateAfter(a_actor) };
		RE::Actor* who = a_actor;
		RE::TESPackage* pkg = g_holdPackage;
		bool ok = false;
		if (a_on) {
			auto* args = RE::MakeFunctionArguments(std::move(who), std::move(pkg), std::int32_t(31), std::int32_t(1));
			ok = vm->DispatchStaticCall("ActorUtil", "AddPackageOverride", args, cb);
			delete args;
		} else {
			auto* args = RE::MakeFunctionArguments(std::move(who), std::move(pkg));
			ok = vm->DispatchStaticCall("ActorUtil", "RemovePackageOverride", args, cb);
			delete args;
		}
		SKSE::log::info("{} HOLD-PACKAGE {} {}{} (M7).", kTag, Name(a_actor), a_on ? "on" : "off", ok ? "" : " - the PapyrusUtil call FAILED");
	}

	// S363 N4b: the vanilla DefaultSandboxCurrentLocation1024 (Skyrim.esm 0x000BFB6B, the Sandbox template, near self,
	// radius 1024, no conditions) keeps a victor who left with the loot at its hideout.
	RE::TESPackage* g_sandboxPackage = nullptr;

	void SandboxPackage(RE::Actor* a_actor, bool a_on)
	{
		if (!g_sandboxPackage || !g_papyrusUtil || !a_actor) return;
		auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		if (!vm) return;
		RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb{ new EvaluateAfter(a_actor) };
		RE::Actor* who = a_actor;
		RE::TESPackage* pkg = g_sandboxPackage;
		bool ok = false;
		if (a_on) {
			auto* args = RE::MakeFunctionArguments(std::move(who), std::move(pkg), std::int32_t(31), std::int32_t(0));
			ok = vm->DispatchStaticCall("ActorUtil", "AddPackageOverride", args, cb);
			delete args;
		} else {
			auto* args = RE::MakeFunctionArguments(std::move(who), std::move(pkg));
			ok = vm->DispatchStaticCall("ActorUtil", "RemovePackageOverride", args, cb);
			delete args;
		}
		SKSE::log::info("{} SANDBOX-PACKAGE {} {}{} (N4b).", kTag, Name(a_actor), a_on ? "on" : "off", ok ? "" : " - the PapyrusUtil call FAILED");
	}

	// ---- S582: the tied pose, held (its state is above PlayBleedout) ----
	bool BakaPresent();             // below
	std::unordered_map<std::uint32_t, float> g_ropeAt;   // S567: tied just now (game thread); Baka plays its pose itself then

	// S567 (the run of 2026-12-23: Baka's tied pose lasted a second, then DeD put them back into the bleedout pose; without
	// Baka there was no tied pose at all): Baka's captured pose, or the game's own kneeling captive
	const char* RopePose() { return BakaPresent() ? "Babo_Captured_A1" : "IdleBoundKneesStart"; }

	void StandBegin(RE::Actor* a)
	{
		const auto id = a->GetFormID();
		if (g_stand.contains(id)) return;
		{
			std::unique_lock lk(g_standIdMx);
			g_standIds.insert(id);
		}
		const auto tied = g_ropeAt.find(id);
		const bool adopt = BakaPresent() && tied != g_ropeAt.end() && Now() - tied->second < 4.0f;
		g_stand[id].step = adopt ? 4 : 0;
		g_stand[id].at = Now() + (adopt ? 3.0f : 0.0f);
		std::erase_if(g_posePending, [&](const auto& p) { return p.first == id; });
		g_anchor.erase(id);
		g_api->SetSetting(std::format("stand.{:08X}", id).c_str(), 1.0f);   // the package outlives a save: known after a load too
		HoldPackage(a, true);
		SKSE::log::info("{} ROPE {}: tied - held in the tied pose {}{} (S567).", kTag, Name(a), RopePose(), adopt ? ", which Baka is playing" : "");
	}

	void StandEnd(RE::Actor* a, const char* a_why)
	{
		const auto id = a->GetFormID();
		const auto key = std::format("stand.{:08X}", id);
		const bool was = g_stand.erase(id) > 0;
		{
			std::unique_lock lk(g_standIdMx);
			g_standIds.erase(id);
		}
		if (!was && g_api->GetSetting(key.c_str(), 0.0f) == 0.0f) return;
		g_api->SetSetting(key.c_str(), 0.0f);
		if (!(IsCompanion(a) && g_api->GetPhase(id) == DeDDowned::Phase::Downed)) HoldPackage(a, false);   // S582: a companion still down keeps it
		if (!a->IsDead() && a->Is3DLoaded()) a->NotifyAnimationGraph("IdleForceDefaultState");   // S567: out of the tied pose
		SKSE::log::info("{} ROPE-END {}: {} (S567).", kTag, Name(a), a_why);
	}

	// is this downed person tied? asked once a second, and at once when somebody was tied
	bool StandCheck(RE::Actor* a)
	{
		const auto id = a->GetFormID();
		if (a->IsPlayerRef() || a->IsDead() || g_api->GetPhase(id) != DeDDowned::Phase::Downed) return false;
		const bool on = Standing(id), want = TiedByDeD(id) && IsHumanoid(a);
		if (want && !on) StandBegin(a);
		else if (!want && on) {
			StandEnd(a, "untied, down again");
			PlayBleedout(a, true);
		}
		return want;
	}

	void StandFrame()
	{
		const float now = Now();
		std::vector<std::uint32_t> gone;
		for (auto& [id, s] : g_stand) {
			auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
			if (!a || a->IsDead() || g_api->GetPhase(id) != DeDDowned::Phase::Downed) {
				gone.push_back(id);
				continue;
			}
			if (!a->Is3DLoaded()) continue;
			auto* st = a->AsActorState();
			if (InScene(a) || TurnAnimates(id) || BakaBusy(id)) {   // they need the body; the hold starts over after them
				s.step = 0;
				s.at = now + 0.6f;
				continue;
			}
			if (now < s.at) {
				if (s.step == 3 && a->GetPosition().GetDistance(s.spot) > 10.0f) a->SetPosition(s.spot, true);
				continue;
			}
			switch (s.step) {
			case 4: {   // S567: Baka played its tied pose on them; if it took, it is only kept from here on
				bool lay = false;
				a->GetGraphVariableBool("IsBleedingOut", lay);
				s.at = now;
				s.step = 0;
				if (!lay) {
					if (st && st->IsBleedingOut()) st->actorState1.lifeState = RE::ACTOR_LIFE_STATE::kAlive;
					s.spot = a->GetPosition();
					s.step = 3;
					s.at = now + 1.0f;
				}
				SKSE::log::info("{} ROPE {}: Baka's tied pose {} (S567).", kTag, Name(a), lay ? "did not take, DeD plays it" : "holds");
				break;
			}
			case 0: {
				bool lay = false;
				a->GetGraphVariableBool("IsBleedingOut", lay);
				if (st && st->IsBleedingOut()) {
					st->actorState1.lifeState = RE::ACTOR_LIFE_STATE::kAlive;
					lay = true;
				}
				if (lay) PlayBleedout(a, false);
				if (st && st->IsWeaponDrawn()) a->DrawWeaponMagicHands(false);   // a drawn weapon makes the graph refuse the idle
				s.step = 1;
				s.at = now + (lay ? 1.9f : 0.8f);
				break;
			}
			case 1:
				a->NotifyAnimationGraph("IdleForceDefaultState");
				s.step = 2;
				s.at = now + 0.7f;
				break;
			case 2:
				{
					const char* pose = RopePose();
					bool ok = a->NotifyAnimationGraph(pose);
					if (!ok && !BakaPresent()) {
						auto* idle = RE::TESForm::LookupByID<RE::TESIdleForm>(0x0A19E4);   // IdleBoundKneesStart
						auto* proc = a->GetActorRuntimeData().currentProcess;
						ok = idle && proc && proc->PlayIdle(a, idle, nullptr);
					}
					SKSE::log::info("{} ROPE pose {} on {}: {} (S567).", kTag, pose, Name(a), ok ? "taken" : "REFUSED");
				}
				s.spot = a->GetPosition();
				s.step = 3;
				s.at = now + 1.0f;
				SKSE::log::info("{} ROPE held {} at ({:.0f}, {:.0f}), started over {} times (S559).", kTag, Name(a), s.spot.x, s.spot.y, s.again);
				break;
			default: {
				s.at = now + 1.0f;
				bool lay = false;
				a->GetGraphVariableBool("IsBleedingOut", lay);
				if (!lay && !(st && (st->IsBleedingOut() || st->IsWeaponDrawn()))) break;
				++s.again;
				if (s.again <= 5 || s.again % 20 == 0)
					SKSE::log::info("{} ROPE lost {} (lying {}, life {}, weapon out {}): started over, {} times now (S559).", kTag, Name(a), lay,
						st ? static_cast<int>(st->GetLifeState()) : -1, st && st->IsWeaponDrawn(), s.again);
				s.step = 0;
				s.at = now + (s.again > 5 ? 5.0f : 0.0f);
			}
			}
		}
		for (const auto id : gone) {
			if (auto* a = RE::TESForm::LookupByID<RE::Actor>(id)) StandEnd(a, a->IsDead() ? "dead" : "no longer down");
			else {
				g_stand.erase(id);
				std::unique_lock lk(g_standIdMx);
				g_standIds.erase(id);
			}
		}
	}

	// S363 L2 (test 5: StopCombat + StartCombat every 1.5 s reset the mage's whole combat - "confused"): the engine drops
	// an undetected target by itself; this only nudges an attacker still on a pacified target 3 s after the down, at
	// most once per 10 s. Returns true when a nudge was queued (the caller skips this combat update).
	bool Retarget(RE::Actor* a_attacker, RE::Actor* a_downed)
	{
		const auto aid = a_attacker->GetFormID();
		const auto did = a_downed->GetFormID();
		float since = 1.0e9f;
		{
			std::lock_guard lk(g_mx);
			if (const auto it = g_downAt.find(did); it != g_downAt.end()) since = Now() - it->second;
		}
		// S511 (the [REV-284] + S509 test: bandits went back to swinging at downed companions a few times while others still
		// fought): 1 s after the down (was 3 s), at most once per 4 s per attacker (was 10 s); after a COMBAT-END (nobody up to
		// fight) the next try waits 10 s as before. Only the attacker's target changes: anyone standing stays a valid target.
		if (since < 1.0f) return false;
		{
			std::lock_guard lk(g_retargetMx);
			auto& at = g_retargetAt[aid];
			if (Now() - at < 4.0f) return false;
			at = Now();
		}
		SKSE::GetTaskInterface()->AddTask([aid, did]() {
			auto* a = RE::TESForm::LookupByID<RE::Actor>(aid);
			if (!a || a->IsDead() || !g_api) return;
			// S363 G3: only the attacker's real opponents - the player, the player's companions, and anyone fighting it
			// (test 2: with the party down it was turned on a fox and never took the player back)
			RE::Actor* best = nullptr;
			float bestD = 1.0e9f;
			auto* pc = RE::PlayerCharacter::GetSingleton();
			auto consider = [&](RE::Actor* x) {
				if (!x || x == a || x->IsDead() || !x->Is3DLoaded() || g_api->IsPacified(x->GetFormID()) || !a->IsHostileToActor(x)) return;
				const auto xt = x->GetActorRuntimeData().currentCombatTarget.get();
				if (!(x == pc || IsCompanion(x) || (xt && xt.get() == a))) return;
				const float d = x->GetDistance(a) - (x == pc ? 1024.0f : 0.0f);   // the player is preferred
				if (d < bestD) {
					bestD = d;
					best = x;
				}
			};
			consider(pc);
			if (auto* pl = RE::ProcessLists::GetSingleton())
				pl->ForEachHighActor([&](RE::Actor* x) {
					consider(x);
					return RE::BSContainer::ForEachResult::kContinue;
				});
			a->StopCombat();
			if (best) {
				a->StartCombat(best);
				SKSE::log::info("{} NUDGE {}: still on {:08X} (pacified) -> fights {} (L2, S511).", kTag, Name(a), did, Name(best));
			} else {
				{
					std::lock_guard lk(g_retargetMx);
					g_retargetAt[aid] = Now() + 6.0f;   // S511: the old 10 s wait after nobody was left
				}
				SKSE::log::info("{} COMBAT-END {}: {:08X} is down and nobody else is left to fight (F11).", kTag, Name(a), did);
			}
		});
		return true;
	}

	bool IsReviving(std::uint32_t a_id);   // below (S363 R2)

	// S376 AB3 (user log 15:05:45: the player went down, both bandits lost their only target, Ronja had not been fighting
	// them - nobody fought anybody until a late nudge at +8 s and detection at +37 s): the moment a party member goes
	// down, every enemy whose target was them (or that hit them in the last 5 s) is turned ONCE onto the nearest
	// companion still up, and that companion onto it. The L2 late nudge stays as the net (its 10 s clock starts now).
	void Handover(RE::Actor* a_downed)
	{
		auto* pl = RE::ProcessLists::GetSingleton();
		if (!a_downed || !pl) return;
		const auto did = a_downed->GetFormID();
		std::vector<RE::Actor*> enemies, comps;
		pl->ForEachHighActor([&](RE::Actor* a) {
			if (!a || a == a_downed || a->IsDead() || a->IsPlayerRef()) return RE::BSContainer::ForEachResult::kContinue;
			if (IsCompanion(a)) {
				if (g_api->GetPhase(a->GetFormID()) == DeDDowned::Phase::None && !InScene(a) && a->GetDistance(a_downed) <= 4096.0f) comps.push_back(a);
				return RE::BSContainer::ForEachResult::kContinue;
			}
			bool on = false;
			if (a->IsInCombat())
				if (const auto ct = a->GetActorRuntimeData().currentCombatTarget.get(); ct && ct->GetFormID() == did) on = true;
			if (!on) {
				std::lock_guard lk(g_hitMx);
				if (const auto it = g_lastHit.find(did); it != g_lastHit.end() && it->second.by == a->GetFormID() && Now() - it->second.at < 5.0f) on = true;
			}
			if (on && g_api->GetPhase(a->GetFormID()) == DeDDowned::Phase::None) enemies.push_back(a);
			return RE::BSContainer::ForEachResult::kContinue;
		});
		if (enemies.empty() || comps.empty()) return;
		for (auto* e : enemies) {
			RE::Actor* best = nullptr;
			float bd = 1.0e9f;
			for (auto* c : comps)
				if (const float d = c->GetDistance(e); d < bd) {
					bd = d;
					best = c;
				}
			if (!best) continue;
			e->StopCombat();
			e->StartCombat(best);
			const auto bt = best->IsInCombat() ? best->GetActorRuntimeData().currentCombatTarget.get() : RE::NiPointer<RE::Actor>();
			if (!bt || bt->IsDead() || g_api->IsPacified(bt->GetFormID())) best->StartCombat(e);
			{
				std::lock_guard lk(g_retargetMx);
				g_retargetAt[e->GetFormID()] = Now();
			}
			SKSE::log::info("{} HANDOVER {}: was on the downed {} -> fights {} (and {} fights back) (AB3).", kTag, Name(e), Name(a_downed), Name(best), Name(best));
		}
	}

	struct UpdateCombatNPC
	{
		static void thunk(RE::Actor* a_this)
		{
			if (Active() && a_this && IsReviving(a_this->GetFormID())) {   // S363 R2: a reviver ignores the fight
				if (a_this->IsInCombat()) a_this->StopCombat();
				return;
			}
			if (Active() && a_this && a_this->IsInCombat()) {
				if (g_api->IsPacified(a_this->GetFormID())) {
					a_this->StopCombat();
					return;
				}
				auto target = a_this->GetActorRuntimeData().currentCombatTarget.get();
				// S363 F11 / L2: never end the whole fight over one downed target; the engine moves on (undetected), a late
				// nudge if it does not
				if (target && g_api->IsPacified(target->GetFormID()) && Retarget(a_this, target.get())) return;
				if (target && (target->IsPlayerRef() || IsCompanion(target.get())) && !IsCompanion(a_this) && !IsBrawl(target.get(), a_this) &&
					NoteFoe(a_this->GetFormID()))   // S381 AE1
					SKSE::log::info("{} ROSTER {}: on the fight roster (its combat target is {}) (AE1).", kTag, Name(a_this), Name(target.get()));
				TraceTarget(a_this, target ? target->GetFormID() : 0);   // S363 L6
			}
			func(a_this);
		}
		static inline REL::Relocation<decltype(thunk)> func;
	};

	// ---- S343 (D-A59): a Recovering NPC's health stays at 28% of its maximum, so injured-animation packs that trigger
	// under 30% health (Injured Animations Dynamic Replacer SE) show the injured look. No DeD animations, no OAR config.
	void HoldInjured()
	{
		std::vector<std::uint32_t> ids;
		{
			std::lock_guard lk(g_mx);
			ids.assign(g_recovering.begin(), g_recovering.end());
		}
		for (const auto id : ids) {
			auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
			if (!a || a->IsDead() || !a->Is3DLoaded() || g_api->GetPhase(id) != DeDDowned::Phase::Recovering) continue;
			auto* av = a->AsActorValueOwner();
			const float max = av->GetPermanentActorValue(RE::ActorValue::kHealth);
			const float cur = av->GetActorValue(RE::ActorValue::kHealth);
			if (max > 0.0f && cur > max * 0.29f) av->DamageActorValue(RE::ActorValue::kHealth, cur - max * 0.28f);
		}
	}

	// ---- S345 (user, D-A60): healing a Downed actor above 30% health recovers them (a companion -> Recovering; the
	// player -> back in the fight, D-A38). Natural regeneration must not do it: each second a gain no bigger than twice
	// what the actor's own HealRate could give (+0.5% of max) is clamped back to the 1-point floor; a bigger gain is
	// a real heal (spell, potion) and is kept.
	void PoseDown(RE::Actor* a_actor);   // below
	void RescueNarrate(RE::PlayerCharacter* a_pc);   // below (S363 F8)
	bool HealingActive(RE::Actor* a_actor, std::uint32_t a_givenPotion);   // below (S363 F8 / H2)
	std::unordered_map<std::uint32_t, float> g_regenLog;   // S363 H2: actor -> last NO-REGEN line (game thread)

	// S363 (diagnostic, test 6: the 6 s watch ended before Ronja stood): for the whole down, every 2 s - the graph's
	// bleedout variable, the life state, health and how far the actor is from where it went down.
	std::unordered_map<std::uint32_t, std::pair<RE::NiPoint3, float>> g_downPos;   // where / when it went down (game thread)
	std::unordered_map<std::uint32_t, float> g_downWatchAt;

	void DownWatchLog(RE::Actor* a_actor, bool a_inBleed, bool a_hasVar)
	{
		const auto id = a_actor->GetFormID();
		auto& at = g_downWatchAt[id];
		if (Now() - at < 2.0f) return;
		at = Now();
		const auto it = g_downPos.find(id);
		const float moved = it != g_downPos.end() ? a_actor->GetPosition().GetDistance(it->second.first) : -1.0f;
		const float since = it != g_downPos.end() ? Now() - it->second.second : -1.0f;
		SKSE::log::info("{} DOWN-WATCH {} +{:.0f}s graph bleedout={} life={} hp={:.1f} moved {:.0f} units.", kTag, Name(a_actor), since,
			a_hasVar ? (a_inBleed ? "yes" : "NO") : "n/a", a_actor->AsActorState() ? static_cast<int>(a_actor->AsActorState()->GetLifeState()) : -1,
			Health(a_actor), moved);
	}

	std::unordered_map<std::uint32_t, float> g_standAt;   // S582: when somebody was last asked for a rope

	void WatchDowned(float a_dt)
	{
		std::vector<std::uint32_t> ids;
		{
			std::lock_guard lk(g_mx);
			ids.assign(g_posed.begin(), g_posed.end());
			for (const auto& [id, at] : g_downAt)   // S363 F12: also the module's downs that were never posed
				if (!g_posed.contains(id)) ids.push_back(id);
		}
		for (const auto id : ids) {
			auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
			if (!a || a->IsDead() || !a->Is3DLoaded() || g_api->GetPhase(id) != DeDDowned::Phase::Downed) continue;
			bool posed = false;
			{
				std::lock_guard lk(g_mx);
				posed = g_posed.contains(id);
			}
			if (!posed) {   // S363 F12: DeD holds them Downed, so they lie down (never up and pacified)
				PoseDown(a);
				SKSE::log::info("{} REPOSE {}: Downed in DeD but not posed (life {}) -> pose on (F12).", kTag, Name(a),
					a->AsActorState() ? static_cast<int>(a->AsActorState()->GetLifeState()) : -1);
			}
			if (Now() - g_standAt[id] >= 1.0f) {   // S582
				g_standAt[id] = Now();
				StandCheck(a);
			}
			if (Standing(id)) {
				DownWatchLog(a, false, true);
				continue;
			}
			// S363 M5: health (regeneration, heals, the 30% stand-up) is held every frame now (HoldDownedFrame).
			// S363 M6 second net: the graph's own variable says whether they lie in bleedout.
			bool inBleed = true;
			const bool hasVar = a->GetGraphVariableBool("IsBleedingOut", inBleed);
			if (hasVar && !inBleed) ReposeIfHeld(id, "IsBleedingOut false");
			if (!a->IsPlayerRef() && !Settling(id) && !TurnAnimates(id) && !InScene(a) && !BakaBusy(id) && a->AsActorState() && !a->AsActorState()->IsBleedingOut()) {   // S519g (a)
				a->AsActorState()->actorState1.lifeState = RE::ACTOR_LIFE_STATE::kBleedout;   // S363 flow / P2 for NPCs
				PlayBleedout(a, true);
				SKSE::log::info("{} NPC-POSE re-held {}: back in the engine's bleedout state (flow / P2).", kTag, Name(a));
			}
			DownWatchLog(a, inBleed, hasVar);
		}
	}



	// ---- S348 (A4 leg 4c, spec 19.4, D-A54 / D-A63): the player's "after" and "Wounded until you sleep" ----
	// The player's down ends here (no Recovering for the player): fade out; game time moves on by "Time passed
	// afterwards" (set on the calendar, not as sleep or wait); the player is moved back along their own recent path
	// to a spot away from the victors (ground they really stood on); a SkyrimNet direct narration (trigger
	// ded_downed_after) says what happened; the player is up (phase None, controls back); with "Wounded until you
	// sleep" on: -20% maximum health and stamina and half health / stamina regeneration until the next sleep
	// (permanent actor-value modifiers, the applied amounts kept in DeDService's save data so sleep removes exactly
	// them); fade in.
	struct TrailPoint
	{
		RE::NiPoint3 pos;
		RE::TESObjectCELL* cell = nullptr;
		RE::TESWorldSpace* world = nullptr;
	};
	std::deque<TrailPoint> g_trail;   // the player's position once a second while up (last 90 s)
	struct After
	{
		int   stage = 0;              // 0 idle, 1 fading out, 2 done (faded in), 3 waiting for the player's scene (S359),
									  // 4 lingering before the fade, 5 black (S363 T2)
		float started = 0.0f;
		bool  interacted = false;
		std::vector<std::uint32_t> victors;
		std::vector<std::uint32_t> held;   // S363 K1: downed companions kept down (and scene-held) until the black
		float reportAt = 0.0f;             // S363 K3: when the robbery report shows (after the fade-in)
		float blackAt = 0.0f;              // S363 T2: when the screen went black
		std::string narration;             // S363 T2: sent once vision returns
		std::vector<std::uint32_t> woke;   // S363 U2: the companions who came round with the player
		float wakeAt = 0.0f;               // S363 U2: when the wake-up is spoken (a companion) or thought (the player)
	} g_after;

	bool AfterActive() { return g_after.stage == 1 || g_after.stage == 3 || g_after.stage == 4 || g_after.stage == 5 || g_after.stage == 6; }   // S363 T2; S391 6 = asking
	bool AfterActiveFwd() { return AfterActive(); }   // S374
	bool PlayerRawHeld() { return g_rawHold; }        // S374

	// S363 K3 / K4: what the victors took in this encounter (the report on waking) and the thief quest
	struct RobRec
	{
		std::uint32_t robber = 0, victim = 0;
		std::int32_t  gold = 0;
		std::string   item;
	};
	std::vector<RobRec>     g_robLog;
	float                   g_robLate = 0.0f;   // S363 V1b: an encounter ended without the fade - report once the player is clear
	std::vector<std::string> g_robReport;   // S363 N3: the last robbery report (the panel's "Robbed" view)
	std::vector<bool>        g_robSub;      // S394: a line about where the robber is (shown under the robbery)
	std::unordered_set<int> g_thiefShow;           // thief slots whose objective shows with the report
	RE::TESQuest*           g_thiefQuest = nullptr;   // DeD_DownedThieves, DeD_Framework.esp 0x806
	void AfterReportTick();
	void ThiefTick();
	std::string NameOf(RE::Actor* a);   // below (S363 U2)
	void ScheduleRestore(const char* a_why, bool a_full = true);   // below (S369 W1)
	void PanicSweep();                                             // below (S369 Y5)
	void RestoreTick();                        // below (S369 W1)

	void PapyrusFade(bool a_out)
	{
		auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		if (!vm) return;
		RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
		auto* args = RE::MakeFunctionArguments(std::move(a_out), true, 0.0f, 2.0f);   // S363 T2: a slower fade both ways
		vm->DispatchStaticCall("Game", "FadeOutGame", args, cb);
		delete args;
	}

	// S363 U4 (test 12: the fade felt like two fades - Game.FadeOutGame(true) lifts on its own once complete, then
	// FadeOutGame(false) faded up from black again): image-space modifiers, the way vanilla's continuous sequences do it.
	// The vision goes (the Helgen blackout + the fade to black), a steady black hold, then the Helgen wake-up from black.
	// Without the forms: the old Papyrus fade.
	RE::TESImageSpaceModifier* g_imBlackout = nullptr;   // MQ101BlackOutImod 0x0B6301
	RE::TESImageSpaceModifier* g_imFade = nullptr;       // FadeToBlackImod 0x0F756D
	RE::TESImageSpaceModifier* g_imHold = nullptr;       // FadeToBlackHoldImod 0x0F756E
	RE::TESImageSpaceModifier* g_imBack = nullptr;       // FadeToBlackBackImod 0x0F756F
	RE::TESImageSpaceModifier* g_imWake = nullptr;       // MQ101FadeUpFromBlackImod 0x0591A3
	struct PassOutState
	{
		int   phase = 0;          // 0 none, 1 the vision going, 2 the black hold, 3 waking
		bool  papyrus = false;    // the fallback fade is in use
		float since = 0.0f;
		float holdAt = 0.0f;
	} g_po;

	void ImodOn(RE::TESImageSpaceModifier* a_im) { if (a_im) RE::ImageSpaceModifierInstanceForm::Trigger(a_im, 1.0f, nullptr); }
	void ImodOff(RE::TESImageSpaceModifier* a_im) { if (a_im) RE::ImageSpaceModifierInstanceForm::Stop(a_im); }

	void PassOut()
	{
		if (!g_imFade || !g_imHold || (!g_imWake && !g_imBack)) {
			g_po = { 0, true, Now(), 0.0f };
			PapyrusFade(true);
			SKSE::log::info("{} PASS-OUT: image-space forms missing - the Papyrus fade instead (U4).", kTag);
			return;
		}
		ImodOn(g_imBlackout);
		ImodOn(g_imFade);
		const float d = g_imFade->data.duration;
		g_po = { 1, false, Now(), Now() + (d > 0.3f ? std::min(d, 4.0f) - 0.1f : 2.0f) };
		SKSE::log::info("{} PASS-OUT: the vision goes (blackout {} {:.1f} s, fade to black {:.1f} s; the hold at +{:.1f} s) (U4).", kTag,
			g_imBlackout ? "on" : "missing", g_imBlackout ? g_imBlackout->data.duration : 0.0f, d, g_po.holdAt - g_po.since);
	}

	void WakeUp()
	{
		if (g_po.papyrus || g_po.phase == 0) {
			g_po = {};
			PapyrusFade(false);
			SKSE::log::info("{} PASS-OUT: vision returns (Papyrus fade) (U4).", kTag);
			return;
		}
		auto* up = g_imWake ? g_imWake : g_imBack;
		ImodOn(up);   // starts in black: no gap between the hold and the wake-up
		ImodOff(g_imHold);
		ImodOff(g_imFade);
		ImodOff(g_imBlackout);
		g_po.phase = 3;
		g_po.since = Now();
		SKSE::log::info("{} PASS-OUT: vision returns ({}, {:.1f} s) (U4).", kTag, up == g_imWake ? "the Helgen wake-up" : "fade back from black",
			up->data.duration);
	}

	bool PassedOut() { return g_po.papyrus || g_po.phase == 2; }   // the screen is black: the moves may happen

	void PassOutFrame()   // every frame (U4)
	{
		if (g_po.phase == 1 && Now() >= g_po.holdAt) {
			ImodOn(g_imHold);   // on before the fade ends, so the black never lifts
			ImodOff(g_imFade);
			g_po.phase = 2;
			g_po.since = Now();
			SKSE::log::info("{} PASS-OUT: black, held (U4).", kTag);
		} else if (g_po.phase == 2 && Now() - g_po.since > 90.0f) {   // fail-safe: never left black
			ImodOff(g_imHold);
			ImodOff(g_imBlackout);
			g_po = {};
			SKSE::log::info("{} PASS-OUT: black for 90 s with no wake-up - lifted (U4 fail-safe).", kTag);
		} else if (g_po.phase == 3 && Now() - g_po.since > 15.0f) {
			g_po = {};
		}
	}

	// S363 V3: a SkyrimNet direct_narration (the originator speaks to the target), behind its "Spoken lines" switch
	bool Speak(const char* a_key, const std::string& a_line, RE::Actor* a_from, RE::Actor* a_to, const char* a_tag)
	{
		if (!a_from || !PublicRegisterEvent) return false;
		if (g_testQuiet) {
			SKSE::log::info("{} TEST quiet: speak {} not sent.", kTag, a_key);
			return true;
		}
		if (Setting(a_key) < 0.5f) {
			SKSE::log::info("{} SPEAK {} off ({}): {} stays quiet (V3).", kTag, a_key, a_tag, Name(a_from));
			return false;
		}
		PublicRegisterEvent("direct_narration", a_line.c_str(), a_from->GetFormID(), a_to ? a_to->GetFormID() : 0, nullptr, 0);
		SKSE::log::info("{} SPEAK {}: {} -> {} ({}, direct_narration).", kTag, a_key, Name(a_from), a_to ? Name(a_to) : std::string("everyone"), a_tag);
		return true;
	}

	// S374 AA7: an encounter beat = ONE event of a DeD type that a pack trigger voices (interrupt: false, a shared
	// cooldown so beats close together are covered by the next line); behind the beat's "Spoken lines" switch
	float g_lastBeatAt = -1.0e9f;
	bool Beat(const char* a_key, const char* a_type, const std::string& a_line, RE::Actor* a_from, RE::Actor* a_to, const char* a_tag)
	{
		if (!a_from || !PublicRegisterEvent) return false;
		if (g_testQuiet) {
			g_lastBeatAt = Now() - 10.0f;   // the fade does not wait on a line that was never sent
			SKSE::log::info("{} TEST quiet: beat {} not sent.", kTag, a_type);
			return true;
		}
		if (a_key && Setting(a_key) < 0.5f) {
			SKSE::log::info("{} BEAT {} off ({}): {} stays quiet (AA7).", kTag, a_key, a_tag, Name(a_from));
			return false;
		}
		PublicRegisterEvent(a_type, a_line.c_str(), a_from->GetFormID(), a_to ? a_to->GetFormID() : 0, nullptr, 0);
		g_lastBeatAt = Now();
		SKSE::log::info("{} BEAT {}: {} -> {} ({}, one event, non-interrupting) (AA7).", kTag, a_type, Name(a_from), a_to ? Name(a_to) : std::string("everyone"), a_tag);
		return true;
	}

	void PapyrusNotify(const char* a_msg)
	{
		auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		if (!vm) return;
		RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
		auto* args = RE::MakeFunctionArguments(RE::BSFixedString(a_msg));
		vm->DispatchStaticCall("Debug", "Notification", args, cb);
		delete args;
	}

	void PassTime(float a_hours)
	{
		auto* cal = RE::Calendar::GetSingleton();
		if (!cal || a_hours <= 0.0f || !cal->gameHour || !cal->gameDaysPassed) return;
		float hour = cal->gameHour->value + a_hours;
		cal->gameDaysPassed->value += a_hours / 24.0f;
		while (hour >= 24.0f) {
			hour -= 24.0f;
			if (cal->gameDay) cal->gameDay->value += 1.0f;
		}
		cal->gameHour->value = hour;
	}

	// S351 (D-A69): the "Wounded" ability in DeD_Framework.esp (SPEL 0x805: HealRateMult / StaminaRateMult -50, shown in
	// Active Effects); the -20% maximum health / stamina stays an exact actor-value modifier applied with it.
	RE::SpellItem* WoundSpell()
	{
		auto* dh = RE::TESDataHandler::GetSingleton();
		return dh ? dh->LookupForm<RE::SpellItem>(0x805, "DeD_Framework.esp") : nullptr;
	}

	void ApplyWound(RE::PlayerCharacter* a_pc)
	{
		if (Setting("after.wounded") < 0.5f || g_api->GetSetting("wound.on", 0.0f) >= 0.5f) return;
		auto* av = a_pc->AsActorValueOwner();
		using AV = RE::ActorValue;
		using M = RE::ACTOR_VALUE_MODIFIER;
		const float hp = av->GetPermanentActorValue(AV::kHealth) * 0.2f;
		const float sp = av->GetPermanentActorValue(AV::kStamina) * 0.2f;
		// S389 (a tester's log, 20:12:41 and 20:14:18: the interruption's get-up applied the -24 cut at 6 health, the
		// engine saw -24 damage, queued the kill, and the player died two seconds after DeD reported them up): the cut
		// to the maximum also takes the same amount from the current health. Health is lifted above the cut FIRST, here,
		// whoever calls - no caller order can kill any more.
		if (const float cur = av->GetActorValue(AV::kHealth); cur < hp + 10.0f) {
			av->RestoreActorValue(AV::kHealth, hp + 10.0f - cur);
			SKSE::log::info("{} WOUNDED: health {:.1f} lifted to {:.1f} before the -{:.0f} cut (it must never kill, S389).", kTag, cur,
				av->GetActorValue(AV::kHealth), hp);
		}
		av->ModActorValue(M::kPermanent, AV::kHealth, -hp);
		av->ModActorValue(M::kPermanent, AV::kStamina, -sp);
		g_api->SetSetting("wound.hp", hp);
		g_api->SetSetting("wound.sp", sp);
		g_api->SetSetting("wound.hr", 0.0f);
		g_api->SetSetting("wound.sr", 0.0f);
		g_api->SetSetting("wound.on", 1.0f);
		auto* spell = WoundSpell();
		if (spell) a_pc->AddSpell(spell);
		PapyrusNotify("You are badly hurt. Rest and sleep to recover.");
		SKSE::log::info("{} WOUNDED until you sleep: -{:.0f} max health, -{:.0f} max stamina, Wounded effect {}.", kTag, hp, sp,
			spell ? "added (regeneration halved)" : "MISSING (DeD_Framework.esp without SPEL 0x805)");
	}

	// on load: the spell matches the saved state; a S348 wound (regeneration as actor-value modifiers) moves to the spell
	void SyncWound(const char* a_why)
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		auto* spell = WoundSpell();
		if (!pc || !g_api) return;
		const bool on = g_api->GetSetting("wound.on", 0.0f) >= 0.5f;
		if (on && spell && !pc->HasSpell(spell)) {
			auto* av = pc->AsActorValueOwner();
			using AV = RE::ActorValue;
			using M = RE::ACTOR_VALUE_MODIFIER;
			av->ModActorValue(M::kPermanent, AV::kHealRate, g_api->GetSetting("wound.hr", 0.0f));
			av->ModActorValue(M::kPermanent, AV::kStaminaRate, g_api->GetSetting("wound.sr", 0.0f));
			g_api->SetSetting("wound.hr", 0.0f);
			g_api->SetSetting("wound.sr", 0.0f);
			pc->AddSpell(spell);
			SKSE::log::info("{} WOUNDED ({}): the Wounded effect added to match the save.", kTag, a_why);
		} else if (!on && spell && pc->HasSpell(spell)) {
			pc->RemoveSpell(spell);
			SKSE::log::info("{} WOUNDED ({}): a leftover Wounded effect removed.", kTag, a_why);
		}
	}

	void ClearWound(const char* a_why)
	{
		if (!g_api || g_api->GetSetting("wound.on", 0.0f) < 0.5f) return;
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!pc) return;
		auto* av = pc->AsActorValueOwner();
		using AV = RE::ActorValue;
		using M = RE::ACTOR_VALUE_MODIFIER;
		av->ModActorValue(M::kPermanent, AV::kHealth, g_api->GetSetting("wound.hp", 0.0f));
		av->ModActorValue(M::kPermanent, AV::kStamina, g_api->GetSetting("wound.sp", 0.0f));
		av->ModActorValue(M::kPermanent, AV::kHealRate, g_api->GetSetting("wound.hr", 0.0f));
		av->ModActorValue(M::kPermanent, AV::kStaminaRate, g_api->GetSetting("wound.sr", 0.0f));
		for (const char* k : { "wound.hp", "wound.sp", "wound.hr", "wound.sr", "wound.on" }) g_api->SetSetting(k, 0.0f);
		if (auto* spell = WoundSpell(); spell && pc->HasSpell(spell)) pc->RemoveSpell(spell);   // S351
		PapyrusNotify("You feel recovered.");
		SKSE::log::info("{} WOUNDED cleared ({}).", kTag, a_why);
	}

	// S394 (your test: the fade came while Ronja's scene still ran - turn 3 ended on its time cap, the last turn, so the
	// encounter ended and the "after" faded and moved the party): the player, or a companion of the party defeat, in a
	// scene keeps the "after" waiting.
	RE::Actor* PartySceneActor();   // below (S394: needs the encounter)

	void StartAfter(bool a_interacted, const std::vector<std::uint32_t>& a_victors)
	{
		if (AfterActive()) return;
		TieOff("the \"after\" begins");   // S432
		// S389: the Downed timer could run out during the linger - the player was "seen again" and a bandit took them
		// as a combat target a second before the fade. It waits until the wake-up ends the down.
		if (g_api && g_api->HoldTimer) g_api->HoldTimer(0x14, true);
		if (auto* sa = PartySceneActor()) {   // S359: never fade / move mid-scene; S394: a companion's scene too
			g_after = { 3, Now(), a_interacted, a_victors };
			SKSE::log::info("{} AFTER waits: {} is in a scene (S394).", kTag, Name(sa));
			return;
		}
		// S363 T2 (user: the fade came before the bandit had finished talking): after an encounter the moment lingers
		if (a_interacted && Setting("after.linger") > 0.0f) {
			g_after = { 4, Now(), a_interacted, a_victors };
			SKSE::log::info("{} AFTER: lingering {:.0f} s before the fade (T2).", kTag, Setting("after.linger"));
			return;
		}
		g_after = { 1, Now(), a_interacted, a_victors };
		PassOut();   // S363 U4
		SKSE::log::info("{} AFTER: fade out ({}).", kTag, a_interacted ? "after the encounter" : "nobody stayed");
	}

	// ---- S363 N4 (test 7: the thief stayed beside the party and answered Ronja through SkyrimNet): while the screen is
	// black, every victor goes to the nearest hideout map marker (cave, camp, fort, ruin, mine, shack, tower) 6,000 to
	// 40,000 units from the player. A thief gets the vanilla sandbox package there (N4b) until its hold ends, and two
	// of its own kind if the hideout's location is cleared (N4c, only from a leveled base, never a named NPC).
	bool IsHideout(RE::MARKER_TYPE a_t)
	{
		using M = RE::MARKER_TYPE;
		switch (a_t) {
		case M::kCave: case M::kCamp: case M::kFort: case M::kNordicRuin: case M::kDwemerRuin: case M::kMine:
		case M::kShack: case M::kImperialTower: case M::kNordicTower:
			return true;
		default:
			return false;
		}
	}

	bool IsHeldThief(RE::Actor* a_actor)
	{
		if (!g_thiefQuest || !a_actor) return false;
		for (std::uint32_t i = 0; i < 4; ++i)
			if (g_thiefQuest->GetAliasedRef(i).get().get() == a_actor) return true;
		return false;
	}

	void VictorsLeave(RE::PlayerCharacter* a_pc)
	{
		if (g_after.victors.empty()) return;
		auto* cell = a_pc->GetParentCell();
		if (!a_pc->GetWorldspace() || (cell && cell->IsInteriorCell())) {
			SKSE::log::info("{} LEAVE skipped: the party is in an interior (no map markers) (N4).", kTag);
			return;
		}
		const auto here = a_pc->GetPosition();
		RE::TESObjectREFR* best = nullptr;
		float bestD = 1.0e30f;
		int bestType = 0;
		for (const auto& h : a_pc->GetPlayerRuntimeData().currentMapMarkers) {
			const auto r = h.get();
			if (!r) continue;
			auto* mm = r->extraList.GetByType<RE::ExtraMapMarker>();
			if (!mm || !mm->mapData || !IsHideout(mm->mapData->type.get())) continue;
			const float d = r->GetPosition().GetDistance(here);
			if (d < 6000.0f || d > 40000.0f || d >= bestD) continue;
			best = r.get();
			bestD = d;
			bestType = static_cast<int>(mm->mapData->type.get());
		}
		if (!best) {
			SKSE::log::info("{} LEAVE: no hideout marker 6,000-40,000 units away - the victors stay (N4).", kTag);
			return;
		}
		auto* mm = best->extraList.GetByType<RE::ExtraMapMarker>();
		const char* mn = mm && mm->mapData ? mm->mapData->locationName.GetFullName() : nullptr;
		const std::string markName = (mn && *mn) ? mn : "?";
		for (const auto v : g_after.victors) {
			auto* a = RE::TESForm::LookupByID<RE::Actor>(v);
			if (!a || a->IsDead() || g_api->GetPhase(v) != DeDDowned::Phase::None) continue;
			a->StopCombat();
			a->MoveTo(best);
			const bool thief = IsHeldThief(a);
			if (thief) SandboxPackage(a, true);   // N4b
			SKSE::log::info("{} LEAVE {} -> {} (type {}, {:.0f} units){} (N4).", kTag, Name(a), markName, bestType, bestD,
				thief ? ", with the loot" : "");
			if (!thief) continue;
			auto* loc = best->GetCurrentLocation();   // N4c
			auto* lc = a->extraList.GetByType<RE::ExtraLeveledCreature>();
			auto* base = lc ? static_cast<RE::TESBoundObject*>(lc->originalBase) : nullptr;
			if (loc && loc->IsCleared() && base) {
				int n = 0;
				for (int k = 0; k < 2; ++k)
					if (best->PlaceObjectAtMe(base, false)) ++n;
				SKSE::log::info("{} GANG +{} at {} (cleared) with {} (N4c).", kTag, n, markName, Name(a));
			} else {
				SKSE::log::info("{} GANG none at {} ({}) (N4c).", kTag, markName,
					!loc ? "no location on the marker" : !loc->IsCleared() ? "not cleared" : "no leveled base");
			}
		}
	}

	// ---- S363 O4 (user: a victor at home stays and the party is removed; the edge cases E1-E4, E11, E12) ----
	RE::BGSKeyword* Kw(RE::FormID a_id) { return RE::TESForm::LookupByID<RE::BGSKeyword>(a_id); }

	// S363 R1 (test 10b: "Highreach Castle" is in Become High King of Skyrim's own worldspace AAHighreachCity; the map
	// marker list holds every worldspace's markers and raw coordinates overlap): a marker counts only in the player's
	// worldspace or its parent. A persistent marker reports no worldspace (its cell is not "exterior"): the test is the
	// worldspace's persistent cell.
	// S523: a worldspace under this one (or above it) that keeps its own land has its own coordinates - a distance to it
	// means nothing. S511 also let in "uses the parent's map", and Highreach (Become High King) has exactly that flag: the
	// party woke there, the place read as 14,303 units away. Markarth has no land flag but is laid out on Tamriel's grid.
	bool SeparateLand(RE::TESWorldSpace* a_w, RE::TESWorldSpace* a_ws)
	{
		if (!a_w || !a_ws || a_w == a_ws) return false;
		auto* child = a_w->parentWorld == a_ws ? a_w : (a_ws->parentWorld == a_w ? a_ws : nullptr);
		return child && child->GetFormID() != 0x16D71 && !child->parentUseFlags.any(RE::TESWorldSpace::ParentUseFlag::kUseLandData);
	}

	bool InWorld(RE::TESObjectREFR* a_ref, RE::TESWorldSpace* a_ws)
	{
		if (!a_ref || !a_ws) return false;
		if (auto* w = a_ref->GetWorldspace()) return w == a_ws || w == a_ws->parentWorld || (w->parentWorld && w->parentWorld == a_ws);
		auto* c = a_ref->GetParentCell();
		if (!c) c = a_ref->GetSaveParentCell();
		return c && (c == a_ws->persistentCell || (a_ws->parentWorld && c == a_ws->parentWorld->persistentCell));
	}

	bool LocHasAny(RE::BGSLocation* a_loc, std::initializer_list<RE::FormID> a_kws)
	{
		for (int depth = 0; a_loc && depth < 4; ++depth, a_loc = a_loc->parentLoc)
			for (const auto id : a_kws)
				if (auto* k = Kw(id); k && a_loc->HasKeyword(k)) return true;
		return false;
	}

	// a lair a victor lives in (E2): bandit / Forsworn camp, warlock / vampire lair, hagraven nest, giant camp, dungeon,
	// animal den, dragon lair, draugr crypt, Falmer hive, Dwemer ruin, military camp / fort
	constexpr std::initializer_list<RE::FormID> kLairKw = { 0x130DF, 0x130EE, 0x130EC, 0x130EB, 0x130E6, 0x130E5, 0x130DB, 0x130DE,
		0x130E0, 0x130E2, 0x130E4, 0x130E3, 0x130E8, 0x130E7 };
	// never a hideout (E3): military camp / fort, city, town, settlement, Orc stronghold, habitation, inn, player house,
	// castle, jail, guild
	constexpr std::initializer_list<RE::FormID> kNoHideoutKw = { 0x130E8, 0x130E7, 0x13168, 0x13166, 0x13167, 0x130E9, 0x39793,
		0x1CB87, 0xFC1A3, 0x1CD57, 0x1CD59, 0x1CD5A };

	std::string g_partyLeaveWhy;   // set at the encounter's start (E12)

	bool QuestHeld(RE::Actor* a_actor)
	{
		auto* x = a_actor ? a_actor->extraList.GetByType<RE::ExtraAliasInstanceArray>() : nullptr;
		if (!x) return false;
		RE::BSReadLockGuard lk(x->lock);
		for (const auto* d : x->aliases)
			if (d && d->quest && d->quest != g_thiefQuest) return true;   // DeD's own thief hold does not count
		return false;
	}

	// S381: which quest holds the actor (its editor ID, else its form ID), for the log; "" = none
	std::string QuestHeldBy(RE::Actor* a_actor)
	{
		auto* x = a_actor ? a_actor->extraList.GetByType<RE::ExtraAliasInstanceArray>() : nullptr;
		if (!x) return {};
		RE::BSReadLockGuard lk(x->lock);
		for (const auto* d : x->aliases)
			if (d && d->quest && d->quest != g_thiefQuest) {
				const char* id = d->quest->GetFormEditorID();
				return (id && *id) ? std::string(id) : std::format("{:08X}", d->quest->GetFormID());
			}
		return {};
	}

	// E3: the victor's own kind of hideout, by faction -> location keyword
	RE::FormID KindKeyword(RE::Actor* a_actor)
	{
		const auto in = [&](RE::TESFaction* f) { return f && a_actor->IsInFaction(f); };
		const auto byId = [](RE::FormID id) { return RE::TESForm::LookupByID<RE::TESFaction>(id); };
		auto* dh = RE::TESDataHandler::GetSingleton();
		if (in(byId(0x0001BCC0))) return 0x130DF;                       // BanditFaction -> bandit camp
		if (in(byId(0x00043599))) return 0x130EE;                       // ForswornFaction -> Forsworn camp
		if (in(byId(0x00026724)) || in(byId(0x00034B74))) return 0x130EC;   // Warlock / Necromancer -> warlock lair
		if (in(byId(0x00027242)) || in(dh ? dh->LookupForm<RE::TESFaction>(0x003376, "Dawnguard.esm") : nullptr)) return 0x130EB;   // vampires
		return 0x130DB;                                                 // anyone else -> a dungeon
	}

	struct Hideout
	{
		RE::TESObjectREFR* marker = nullptr;
		RE::BGSLocation*   loc = nullptr;
		float              d = 0.0f;
		const char*        tier = "own kind";   // S363 R2
	};

	// S363 P4 (test 9: "no hideout of its kind" though dungeons surround Whiterun - the location scan compared the world
	// marker's worldspace, which persistent markers do not report): candidates are the player's own map markers (same
	// worldspace, as N4 used), each matched to its location by world-marker handle or by name.
	std::string Lower(std::string a_s);   // below

	RE::BGSLocation* MarkerLocation(RE::TESObjectREFR* a_marker, const char* a_name)
	{
		static std::unordered_map<std::uint32_t, RE::BGSLocation*> byHandle;
		static std::unordered_map<std::string, RE::BGSLocation*>   byName;
		static bool built = false;
		if (!built) {
			built = true;
			if (auto* dh = RE::TESDataHandler::GetSingleton())
				for (auto* loc : dh->GetFormArray<RE::BGSLocation>()) {
					if (!loc) continue;
					if (const auto h = loc->worldLocMarker.native_handle()) byHandle.try_emplace(h, loc);
					if (const char* n = loc->GetFullName(); n && *n) byName.try_emplace(Lower(n), loc);
				}
			SKSE::log::info("{} LOCATIONS indexed: {} by world marker, {} by name (P4).", kTag, byHandle.size(), byName.size());
		}
		if (a_marker)
			if (const auto it = byHandle.find(a_marker->GetHandle().native_handle()); it != byHandle.end()) return it->second;
		if (a_name && *a_name)
			if (const auto it = byName.find(Lower(a_name)); it != byName.end()) return it->second;
		return nullptr;
	}

	std::string PlaceName(RE::TESObjectREFR* a_ref, RE::BGSLocation* a_loc);   // below

	Hideout FindHideout(RE::FormID a_kind, RE::PlayerCharacter* a_pc)
	{
		Hideout h;
		auto* kw = Kw(a_kind);
		if (!kw) return h;
		const auto here = a_pc->GetPosition();
		float best = 1.0e30f;
		int markers = 0, located = 0, kind = 0, excluded = 0, range = 0, world = 0;
		auto* ws = a_pc->GetWorldspace();
		for (const auto& hd : a_pc->GetPlayerRuntimeData().currentMapMarkers) {
			const auto r = hd.get();
			if (!r) continue;
			auto* mm = r->extraList.GetByType<RE::ExtraMapMarker>();
			if (!mm || !mm->mapData) continue;
			++markers;
			if (!InWorld(r.get(), ws) || SeparateLand(r->GetWorldspace(), ws)) continue;   // S363 R1; S523: no hideout on a separate map
			++world;
			auto* loc = MarkerLocation(r.get(), mm->mapData->locationName.GetFullName());
			if (!loc) continue;
			++located;
			if (!loc->HasKeyword(kw)) continue;
			++kind;
			if (LocHasAny(loc, kNoHideoutKw)) {
				++excluded;
				continue;
			}
			const float d = r->GetPosition().GetDistance(here);
			if (d < 6000.0f || d > 40000.0f) {
				++range;
				continue;
			}
			if (d < best) {
				best = d;
				h = { r.get(), loc, d };
			}
		}
		SKSE::log::info("{} HIDEOUT search ({:08X}): {} markers, {} in this worldspace, {} with a location, {} of the kind, {} excluded, {} out of range -> {} (P4 / R1).",
			kTag, a_kind, markers, world, located, kind, excluded, range, h.marker ? PlaceName(h.marker, h.loc) : std::string("none"));
		return h;
	}

	// E1: the exterior side of the location the party is in (its world location marker, walking up the parents)
	RE::TESObjectREFR* LocationExterior(RE::BGSLocation* a_loc)
	{
		for (int depth = 0; a_loc && depth < 5; ++depth, a_loc = a_loc->parentLoc) {
			const auto ref = a_loc->worldLocMarker.get();
			if (ref && ref->GetParentCell() && !ref->GetParentCell()->IsInteriorCell()) return ref.get();
		}
		return nullptr;
	}

	// E2 / E3 / E4 / E12: a safe map marker (city, town, settlement, farm, stable, mill, docks, lighthouse, shrine)
	// S363 P5 (test 9: the party woke at Highreach Castle with Whiterun and its stables much closer - the old 4,000-unit
	// minimum skipped them): the NEAREST safe place, any distance, at least 2,500 units from every victor; only when the
	// party went down inside a city or town is a place 3,000+ units out chosen (wake outside it).
	RE::TESObjectREFR* NearestSafeMarker(RE::PlayerCharacter* a_pc, float a_max)
	{
		using M = RE::MARKER_TYPE;
		const auto here = a_pc->GetPosition();
		const float minD = LocHasAny(a_pc->GetCurrentLocation(), { 0x13168, 0x13166 }) ? 3000.0f : 0.0f;
		std::vector<RE::NiPoint3> victorsAt;
		for (const auto v : g_after.victors)
			if (auto* a = RE::TESForm::LookupByID<RE::Actor>(v); a && !a->IsDead()) victorsAt.push_back(a->GetPosition());
		RE::TESObjectREFR* best = nullptr;
		float bestD = 1.0e30f;
		auto* ws = a_pc->GetWorldspace();
		// S511 (the user: "HighReach is in another map entirely ... constantly being picked over farms or other safe spots"):
		// InWorld lets in a child worldspace of this one; one that keeps its own land and map (a mod's separate map that only
		// names Tamriel as its parent) has its own coordinates, so its distance from here means nothing - skipped. Every
		// candidate of a safe kind is logged with why it was passed over, the 8 nearest.
		struct Cand { float d; std::string name, why; };
		std::vector<Cand> cands;
		int otherMap = 0;
		for (const auto& h : a_pc->GetPlayerRuntimeData().currentMapMarkers) {
			const auto r = h.get();
			if (!r || !InWorld(r.get(), ws)) continue;   // S363 R1
			auto* mm = r->extraList.GetByType<RE::ExtraMapMarker>();
			if (!mm || !mm->mapData) continue;
			const auto t = mm->mapData->type.get();
			if (t != M::kCity && t != M::kTown && t != M::kSettlement && t != M::kFarm && t != M::kStable && t != M::kWoodMill &&
				t != M::kWheatMill && t != M::kDocks && t != M::kLighthouse && t != M::kShrine) continue;
			if (auto* w = r->GetWorldspace(); w && ws && w != ws) {
				if (SeparateLand(w, ws)) {   // S523
					++otherMap;
					SKSE::log::info("{} SAFE skip: {} - in worldspace {:08X}, a separate map (S511 / S523).", kTag,
						PlaceName(r.get(), nullptr), w->GetFormID());
					continue;
				}
			}
			const auto at = r->GetPosition();
			const float d = at.GetDistance(here);
			std::string why;
			if (d < minD) why = std::format("inside {:.0f} units (the party went down in a town)", minD);
			else if (d > a_max) why = std::format("past {:.0f} units", a_max);
			else {
				float nearV = 1.0e30f;
				for (const auto& v : victorsAt) nearV = std::min(nearV, v.GetDistance(at));
				if (nearV < 6000.0f) why = std::format("a victor {:.0f} units from it (needs 6000)", nearV);   // S363 R3: the victors stay - wake well clear of them
			}
			cands.push_back({ d, PlaceName(r.get(), nullptr), why });
			if (!why.empty() || d >= bestD) continue;
			best = r.get();
			bestD = d;
		}
		std::sort(cands.begin(), cands.end(), [](const Cand& x, const Cand& y) { return x.d < y.d; });
		std::string list;
		for (std::size_t i = 0; i < cands.size() && i < 8; ++i)
			list += std::format("{}{} {:.0f} u{}", i ? "; " : "", cands[i].name, cands[i].d, cands[i].why.empty() ? " ok" : " - " + cands[i].why);
		SKSE::log::info("{} SAFE candidates ({} of a safe kind, {} on a separate map): {} (S511).", kTag, cands.size(), otherMap,
			list.empty() ? "none" : list);
		if (best) SKSE::log::info("{} SAFE place: {} at {:.0f} units{} (P5).", kTag, PlaceName(best, nullptr), bestD, minD > 0.0f ? " (outside the town)" : "");
		return best;
	}

	std::string PlaceName(RE::TESObjectREFR* a_ref, RE::BGSLocation* a_loc)
	{
		auto* mm = a_ref ? a_ref->extraList.GetByType<RE::ExtraMapMarker>() : nullptr;
		const char* n = mm && mm->mapData ? mm->mapData->locationName.GetFullName() : nullptr;
		if ((!n || !*n) && a_loc) n = a_loc->GetFullName();
		return (n && *n) ? n : "?";
	}

	struct AfterPlace
	{
		bool               moveParty = true;
		RE::TESObjectREFR* dest = nullptr;   // the party goes here (null: the short move back along the trail)
	};

	AfterPlace PlaceAfter(RE::PlayerCharacter* a_pc)
	{
		AfterPlace p;
		if (SpecialPlace(a_pc)) {   // E11 with "stay alive": nobody moves
			p.moveParty = false;
			SKSE::log::info("{} AFTER-PLACE: a special place - nobody moves (E11).", kTag);
			return p;
		}
		std::string why = g_partyLeaveWhy;
		auto* cell = a_pc->GetParentCell();
		const bool interior = cell && cell->IsInteriorCell();
		auto* loc = a_pc->GetCurrentLocation();
		if (why.empty() && interior) why = "E1: inside their dungeon";
		if (why.empty() && LocHasAny(loc, kLairKw)) why = "E2: at their place";
		std::vector<RE::Actor*> victors;
		for (const auto v : g_after.victors)
			if (auto* a = RE::TESForm::LookupByID<RE::Actor>(v); a && !a->IsDead() && g_api->GetPhase(v) == DeDDowned::Phase::None) victors.push_back(a);
		if (why.empty())
			for (auto* a : victors)
				if (QuestHeld(a) || a->IsEssential() || a->IsCommandedActor() || (a->GetActorBase() && a->GetActorBase()->IsUnique())) {
					why = std::format("E4: {} must not be moved", Name(a));
					break;
				}
		std::vector<std::pair<RE::Actor*, Hideout>> moves;
		if (why.empty()) {
			for (auto* a : victors) {
				const auto own = KindKeyword(a);   // S363 R2: own kind -> a bandit crew -> any dungeon
				auto h = FindHideout(own, a_pc);
				if (!h.marker && own != 0x130DF) {
					h = FindHideout(0x130DF, a_pc);
					h.tier = "joins a bandit crew";
				}
				if (!h.marker && own != 0x130DB) {
					h = FindHideout(0x130DB, a_pc);
					h.tier = "a dungeon";
				}
				if (!h.marker) {
					why = std::format("E3: no hideout of {}'s kind 6,000-40,000 units away", Name(a));
					break;
				}
				moves.emplace_back(a, h);
			}
			if (why.empty() && moves.empty()) why = "nobody to move away (creatures, or the victors are gone)";
		}
		if (!why.empty()) {
			p.dest = interior ? LocationExterior(loc) : NearestSafeMarker(a_pc, 45000.0f);   // S363 P5; S523: was 30000 (Whiterun Stables stood at 30216)
			SKSE::log::info("{} PARTY-LEAVES ({}) -> {} (O4).", kTag, why,
				p.dest ? PlaceName(p.dest, interior ? loc : nullptr) : std::string("the trail (no place found)"));
			return p;
		}
		for (auto& [a, h] : moves) {
			a->StopCombat();
			a->MoveTo(h.marker);
			const bool thief = IsHeldThief(a);
			if (thief) SandboxPackage(a, true);   // N4b
			SKSE::log::info("{} LEAVE {} -> {} ({:.0f} units, {}){} (O4 / E3 / R2).", kTag, Name(a), PlaceName(h.marker, h.loc), h.d, h.tier,
				thief ? ", with the loot" : "");
			auto* lc = a->extraList.GetByType<RE::ExtraLeveledCreature>();   // N4c
			auto* base = lc ? static_cast<RE::TESBoundObject*>(lc->originalBase) : nullptr;
			if (thief && h.loc && h.loc->IsCleared() && base) {
				int n = 0;
				for (int k = 0; k < 2; ++k)
					if (h.marker->PlaceObjectAtMe(base, false)) ++n;
				SKSE::log::info("{} GANG +{} at {} (cleared) with {} (N4c).", kTag, n, PlaceName(h.marker, h.loc), Name(a));
			}
		}
		return p;
	}

	// ---- S391 (a tester: "Would it be possible to make so there is not auto teleport but asks player?"): after.move -
	// 0 where you fell, 1 asked while the screen is black (the game's own message box), 2 somewhere safer (as before).
	bool              g_afterStay = false;
	std::atomic<int>  g_afterAnswer{ -1 };
	float             g_afterAskedAt = 0.0f;

	bool              g_afterViaChoice = false;   // S491: asked on DeDService's choice page (the answer is polled there)
	constexpr const char* kComeToTag = "downed.cometo";

	struct ComeToAnswer : RE::IMessageBoxCallback
	{
		void Run(std::uint8_t a_button) override { g_afterAnswer = a_button; }
	};

	// S491 (the user: popups too narrow, options cut off): the Framework's choice page first (styled as the DeD menu;
	// Escape = "Somewhere safer", as no answer always was); the game's own message box when DeDService is older.
	bool AskWhereToComeTo()
	{
		g_afterAnswer = -1;
		g_afterViaChoice = DeDChoice::Ask(kComeToTag, "", "Everything goes dark. Where do you come to?",   // draft (register 120)
			"Where I fell|Somewhere safer", 1);
		if (g_afterViaChoice) {
			SKSE::log::info("{} AFTER: the where-you-come-to ask sent to the DeD choice page (S491).", kTag);
			return true;
		}
		SKSE::log::info("{} AFTER: no DeD choice page (DeDService older) - the game's message box asks (S491).", kTag);
		auto* fm = RE::MessageDataFactoryManager::GetSingleton();
		auto* is = RE::InterfaceStrings::GetSingleton();
		const auto* cr = fm && is ? fm->GetCreator<RE::MessageBoxData>(is->messageBoxData) : nullptr;
		auto* mb = cr ? cr->Create() : nullptr;
		if (!mb) return false;
		g_afterAnswer = -1;
		mb->callback = RE::BSTSmartPointer<RE::IMessageBoxCallback>(new ComeToAnswer());
		mb->bodyText = "Everything goes dark. Where do you come to?";   // draft (register 120)
		mb->buttonText.push_back("Where I fell");
		mb->buttonText.push_back("Somewhere safer");
		RE::MessageBoxMenu::QueueMessage(mb);
		return true;
	}

	void FinishAfter()
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!pc) return;
		ClearRoster();   // S374: the party defeat is over
		g_afterGuardUntil = Now() + 12.0f;   // S363 K5 (covers Wounded below and the first seconds up)
		auto place = PlaceAfter(pc);   // S363 O4 (replaces N4's VictorsLeave)
		if (g_afterStay) {   // S391: the party comes to where it fell; S392: unseen for 2 minutes (the wake grace)
			place.dest = nullptr;
			place.moveParty = false;
			g_wakeGraceUntil = Now() + 3.0f + 120.0f;   // the 3 s of black, then 2 minutes
			SKSE::log::info("{} AFTER-PLACE: where you fell (Where you come to) - unseen for 2 minutes, until you draw a weapon "
							"or strike (S392).", kTag);
		}
		// move back along the trail to a spot away from every victor, in the same cell / worldspace
		std::vector<RE::Actor*> victors;
		for (const auto v : g_after.victors)
			if (auto* a = RE::TESForm::LookupByID<RE::Actor>(v)) victors.push_back(a);
		const auto here = pc->GetPosition();
		const TrailPoint* pick = nullptr;
		for (const auto& t : g_trail) {   // oldest first
			if (t.cell != pc->GetParentCell() && (!t.world || t.world != pc->GetWorldspace())) continue;
			bool clear = true;
			for (auto* a : victors)
				if (a->GetPosition().GetDistance(t.pos) < 800.0f) clear = false;
			if (clear && t.pos.GetDistance(here) > 300.0f) {
				pick = &t;
				break;
			}
		}
		if (place.dest || !place.moveParty) pick = nullptr;
		if (place.dest) pc->MoveTo(place.dest);   // S363 O4: the party leaves
		else if (pick) pc->SetPosition(pick->pos, true);
		const float hours = Setting("after.hours");
		PassTime(hours);
		const char* n = pc->GetDisplayFullName();
		const std::string name = (n && *n) ? n : "The player";
		std::string with;   // S363 U2: the companions who come round too
		g_after.woke.clear();
		for (const auto id : g_after.held)
			if (auto* c = RE::TESForm::LookupByID<RE::Actor>(id); c && !c->IsDead()) {
				g_after.woke.push_back(id);
				with += (with.empty() ? "" : " and ") + NameOf(c);
			}
		std::string text = g_after.interacted ?
			std::format("Some time later {} comes to, {}, {}: bruised, aching and shaken. {}", name,
				with.empty() ? std::string("alone") : "beside " + with, g_afterStay ? "where they fell" : "a short way from where they fell",
				g_afterStay ? "The ones who beat them have lost interest, for now." : "The ones who beat them are gone.") :
			std::format("{} drags themselves away while no one is watching and passes out in cover, coming to {} later, hurt but alive.", name,
				hours >= 1.5f ? std::format("about {:.0f} hours", hours) : std::string("about an hour"));
		g_after.narration = text;   // S363 T2: sent once vision returns
		// S363 J4 (test 4: up at 0.1 health, then Wounded's -20% maximum took it to -45 -> the engine's essential bleedout ->
		// LoreRim Respawn): heal first (half of the maximum), then Wounded, then never below 30% of the new maximum.
		{
			auto* av = pc->AsActorValueOwner();
			const float max0 = av->GetPermanentActorValue(RE::ActorValue::kHealth);
			const float cur0 = av->GetActorValue(RE::ActorValue::kHealth);
			if (cur0 < max0 * 0.5f) av->RestoreActorValue(RE::ActorValue::kHealth, max0 * 0.5f - cur0);
			ApplyWound(pc);
			const float max1 = av->GetPermanentActorValue(RE::ActorValue::kHealth);
			const float cur1 = av->GetActorValue(RE::ActorValue::kHealth);
			if (cur1 < max1 * 0.3f) av->RestoreActorValue(RE::ActorValue::kHealth, max1 * 0.3f - cur1);
			SKSE::log::info("{} AFTER health: {:.0f} -> {:.0f} / {:.0f} (healed before Wounded, J4).", kTag, cur0,
				av->GetActorValue(RE::ActorValue::kHealth), max1);
		}
		// S363 K1: the companions who stayed down through the encounter come round beside the player, in the black
		{
			int n = 0;
			for (const auto id : g_after.held) {
				auto* c = RE::TESForm::LookupByID<RE::Actor>(id);
				if (c && !c->IsDead()) {
					const float ang = pc->GetAngleZ() + 2.4f + 0.9f * static_cast<float>(n++);
					RE::NiPoint3 at = pc->GetPosition();
					at.x += 110.0f * std::sin(ang);
					at.y += 110.0f * std::cos(ang);
					const bool same = c->GetParentCell() == pc->GetParentCell() || (c->GetWorldspace() && c->GetWorldspace() == pc->GetWorldspace());
					if (place.dest) c->MoveTo(place.dest);   // S363 O4: with the player
					else if (!place.moveParty) {}            // E11: nobody moves
					else if (same) c->SetPosition(at, true);
					else c->MoveTo(pc);
					auto* av = c->AsActorValueOwner();
					const float max = av->GetPermanentActorValue(RE::ActorValue::kHealth);
					const float cur = av->GetActorValue(RE::ActorValue::kHealth);
					if (cur < max * 0.3f) av->RestoreActorValue(RE::ActorValue::kHealth, max * 0.3f - cur);
					g_api->Recover(id, true);
					SKSE::log::info("{} AFTER companion {}: moved beside you ({}), up at {:.0f} / {:.0f} health (K1).", kTag, Name(c),
						same ? "same space" : "MoveTo", av->GetActorValue(RE::ActorValue::kHealth), max);
				}
				g_api->ScenePacifyEnd(id);
			}
			g_after.held.clear();
		}
		g_api->Recover(pc->GetFormID(), true);
		g_after.stage = 5;   // S363 T2: black for 3 s, then the fade-in, the narration and the report
		g_after.blackAt = Now();
		SKSE::log::info("{} AFTER: moved {} ({:.0f} units), {:.0f} h passed, up again - black for 3 s (T2).", kTag,
			place.dest ? "to a new place (O4)" : pick ? "back along your path" : "nowhere", pick ? pick->pos.GetDistance(here) : 0.0f, hours);
	}

	// S363 U2 (test 12: SkyrimNet stored the wake-up but nobody spoke; only a direct_narration's originator answers
	// out loud): a companion who came round with the player speaks to them; with none, the player has a thought.
	void WakeSpeech(RE::PlayerCharacter* a_pc)
	{
		RE::Actor* by = nullptr;
		for (const auto id : g_after.woke)
			if (auto* c = RE::TESForm::LookupByID<RE::Actor>(id); c && !c->IsDead() && g_api->GetPhase(id) == DeDDowned::Phase::None) {
				by = c;
				break;
			}
		g_after.woke.clear();
		if (by) {
			Speak("speak.wake", std::format("{} comes round beside {} and checks on them.", NameOf(by), NameOf(a_pc)), by, a_pc, "the wake-up, U2");   // draft (register 97)
			return;
		}
		if (Setting("speak.wakethought") < 0.5f) {
			SKSE::log::info("{} SPEAK speak.wakethought off: no thought on waking (V3).", kTag);
			return;
		}
		auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		bool sent = false;
		if (vm) {
			RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
			auto* args = RE::MakeFunctionArguments();
			sent = vm->DispatchStaticCall("SkyrimNetApi", "TriggerPlayerThought", args, cb);
			delete args;
		}
		SKSE::log::info("{} WAKE-UP thought: no companion came round - SkyrimNetApi.TriggerPlayerThought {} (U2).", kTag, sent ? "sent" : "NOT sent (no VM / no SkyrimNet)");
	}

	void UpdateAfter(RE::PlayerCharacter* a_pc)
	{
		AfterReportTick();   // S363 K3
		ThiefTick();         // S363 K4
		if ((g_after.stage == 0 || g_after.stage == 2) && !g_after.held.empty()) {   // S363 K1 fail-safe: never left held
			for (const auto id : g_after.held) {
				g_api->Recover(id, true);
				g_api->ScenePacifyEnd(id);
			}
			SKSE::log::info("{} AFTER: {} held companion(s) released without the fade (K1 fail-safe).", kTag, g_after.held.size());
			g_after.held.clear();
		}
		if (g_after.stage == 3) {   // S359: waiting for the party's scenes to end (15 min at most; S394 companions too)
			if (!PartySceneActor() || Now() - g_after.started > 900.0f) {
				const auto waited = g_after;
				g_after.stage = 0;
				StartAfter(waited.interacted, waited.victors);
				g_after.held = waited.held;   // S363 K1
			}
			return;
		}
		if (g_after.stage == 4) {   // S363 T2: the linger
			if (auto* sa = PartySceneActor(); sa && Now() - g_after.started < 900.0f) {   // S394: a scene still runs - the linger waits
				static float logAt = -100.0f;
				if (Now() - logAt > 30.0f) {
					logAt = Now();
					SKSE::log::info("{} AFTER linger waits: {} is still in a scene (S394).", kTag, Name(sa));
				}
				g_after.started = std::max(g_after.started, Now() - Setting("after.linger") + 1.0f);
				return;
			}
			if (Now() - g_after.started >= Setting("after.linger")) {
				g_after.stage = 1;
				g_after.started = Now();
				PassOut();   // S363 U4
				SKSE::log::info("{} AFTER: fade out (after the encounter).", kTag);
			}
			return;
		}
		if (g_after.stage == 1) {
			if (Now() - g_after.started >= 2.5f && PassedOut()) {   // T2 / U4: only once the screen is black
				const int mode = static_cast<int>(Setting("after.move") + 0.5f);   // S391
				if (mode == 1 && g_after.interacted && AskWhereToComeTo()) {
					g_after.stage = 6;
					g_afterAskedAt = Now();
					SKSE::log::info("{} AFTER: asked where you come to (Where you come to: ask) (S391).", kTag);
					return;
				}
				g_afterStay = mode == 0 && g_after.interacted;
				FinishAfter();
			}
			return;
		}
		if (g_after.stage == 6) {   // S391: the answer (the game is paused while the box is open)
			if (g_afterViaChoice && g_afterAnswer.load() < 0) {   // S491: the choice page's answer (-9 = not yet)
				const int got = DeDChoice::Answer(kComeToTag);
				if (got != -9) g_afterAnswer = got < 0 ? 1 : got;
			}
			const int ans = g_afterAnswer.load();
			if (ans < 0 && Now() - g_afterAskedAt < 120.0f) return;
			g_afterStay = ans == 0;
			SKSE::log::info("{} AFTER: you come to {} ({}) (S391).", kTag, g_afterStay ? "where you fell" : "somewhere safer",
				ans < 0 ? "no answer in 2 minutes" : "your answer");
			g_after.stage = 1;
			FinishAfter();
			return;
		}
		if (g_after.stage == 5) {   // S363 T2: the black
			if (Now() - g_after.blackAt >= 3.0f) {
				WakeUp();   // S363 U4
				ScheduleRestore("the wake-up");   // S369 W1
				if (PublicRegisterEvent && !g_after.narration.empty())
					PublicRegisterEvent("ded_downed_after", g_after.narration.c_str(), a_pc->GetFormID(), 0, nullptr, 0);
				g_after.narration.clear();
				g_after.stage = 2;
				g_after.reportAt = Now() + 3.5f;   // K3: once the screen is clear
				g_after.wakeAt = Now() + 1.0f;     // U2: once the history event is in
				SKSE::log::info("{} AFTER: fade in, narration sent (T2).", kTag);
			}
			return;
		}
		if (g_after.wakeAt > 0.0f && Now() >= g_after.wakeAt) {   // S363 U2
			g_after.wakeAt = 0.0f;
			WakeSpeech(a_pc);
		}
		// the trail: once a second while the player is up
		if (g_api->GetPhase(a_pc->GetFormID()) == DeDDowned::Phase::None && a_pc->GetParentCell()) {
			g_trail.push_back({ a_pc->GetPosition(), a_pc->GetParentCell(), a_pc->GetWorldspace() });
			while (g_trail.size() > 90) g_trail.pop_front();
		}
	}

	struct SleepSink : RE::BSTEventSink<RE::TESSleepStopEvent>
	{
		RE::BSEventNotifyControl ProcessEvent(const RE::TESSleepStopEvent*, RE::BSTEventSource<RE::TESSleepStopEvent>*) override
		{
			ClearWound("slept");
			return RE::BSEventNotifyControl::kContinue;
		}
	};
	SleepSink g_sleepSink;


	// ---- S349 (A4 leg 4d): robbery (spec 9), threats (7.2), restraints (spec 8), the assault reset (D-A53) ----
	std::string NameOf(RE::Actor* a)
	{
		const char* n = a ? a->GetDisplayFullName() : nullptr;
		return (n && *n) ? n : "someone";
	}

	void Narrate(const char* a_type, const std::string& a_text, RE::Actor* a_from, RE::Actor* a_to)
	{
		if (g_testQuiet) {
			SKSE::log::info("{} TEST quiet: event {} not sent.", kTag, a_type);
			return;
		}
		if (PublicRegisterEvent) PublicRegisterEvent(a_type, a_text.c_str(), a_from ? a_from->GetFormID() : 0, a_to ? a_to->GetFormID() : 0, nullptr, 0);
	}

	// restraint keywords: built-in defaults (Devious Devices heavy bondage) plus SKSE/Plugins/DeDDowned_RestraintKeywords.json
	struct Keywords
	{
		bool loaded = false;
		std::vector<RE::BGSKeyword*> restraint;   // worn -> Restrained
		std::vector<RE::BGSKeyword*> locked;      // Devious Devices: only their keys remove them
		std::vector<RE::BGSKeyword*> give;        // given through Give restraints -> equipped
	} g_kw;

	void LoadKeywords()
	{
		if (g_kw.loaded) return;
		g_kw.loaded = true;
		std::vector<std::string> res{ "zad_DeviousHeavyBondage", "zad_DeviousArmbinder", "zad_DeviousArmbinderElbow", "zad_DeviousYoke",
			"zad_DeviousYokeBB", "zad_DeviousStraitJacket", "zad_DeviousPetSuit" };
		std::vector<std::string> lock{ "zad_Lockable", "zad_InventoryDevice" };
		std::vector<std::string> give{ "zad_InventoryDevice" };
		std::ifstream f("Data/SKSE/Plugins/DeDDowned_RestraintKeywords.json");
		if (f) {
			const auto j = nlohmann::json::parse(f, nullptr, false);
			auto add = [&](const char* k, std::vector<std::string>& v) {
				if (j.is_object() && j.contains(k) && j[k].is_array())
					for (const auto& e : j[k]) if (e.is_string()) v.push_back(e.get<std::string>());
			};
			add("restraint", res);
			add("locked", lock);
			add("give", give);
		}
		auto resolve = [](const std::vector<std::string>& a_names, std::vector<RE::BGSKeyword*>& a_out) {
			for (const auto& n : a_names)
				if (auto* kw = RE::TESForm::LookupByEditorID<RE::BGSKeyword>(n); kw && std::find(a_out.begin(), a_out.end(), kw) == a_out.end()) a_out.push_back(kw);
		};
		resolve(res, g_kw.restraint);
		resolve(lock, g_kw.locked);
		resolve(give, g_kw.give);
		SKSE::log::info("{} RESTRAINT keywords: {} restraint, {} locked, {} give (data file {}).", kTag, g_kw.restraint.size(),
			g_kw.locked.size(), g_kw.give.size(), f ? "read" : "absent");
	}

	bool HasAny(RE::TESBoundObject* a_obj, const std::vector<RE::BGSKeyword*>& a_kws)
	{
		auto* kf = a_obj ? a_obj->As<RE::BGSKeywordForm>() : nullptr;
		if (!kf) return false;
		for (auto* k : a_kws) if (kf->HasKeyword(k)) return true;
		return false;
	}

	// worn restraint items -> Restrained (source "items"); none left -> freed (only the "items" source)
	void CheckRestraints(RE::Actor* a)
	{
		if (!a || a->IsDead()) return;
		LoadKeywords();
		bool worn = false;
		for (auto& [obj, data] : a->GetInventory())
			if (data.second && data.second->IsWorn() && HasAny(obj, g_kw.restraint)) worn = true;
		const auto id = a->GetFormID();
		char src[32]{};
		g_api->GetRestrainedSource(id, src, sizeof(src));
		if (worn && !g_api->IsRestrained(id)) {
			g_api->SetRestrained(id, true, "items", 0.0f);
			SKSE::log::info("{} RESTRAINED {}: wears a restraint (spec 8).", kTag, Name(a));
		} else if (!worn && g_api->IsRestrained(id) && std::string_view(src) == "items") {
			g_api->SetRestrained(id, false, "items", 0.0f);
			SKSE::log::info("{} FREED {}: no restraint worn any more.", kTag, Name(a));
		}
	}

	std::uint32_t g_giveTarget = 0;   // Give restraints: the container menu is open on this actor

	void OpenGive(RE::Actor* a)
	{
		auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		if (!vm || !a) return;
		auto* policy = vm->GetObjectHandlePolicy();
		const auto handle = policy ? policy->GetHandleForObject(static_cast<RE::VMTypeID>(RE::Actor::FORMTYPE), a) : 0;
		if (!handle) return;
		g_giveTarget = a->GetFormID();
		RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
		auto* args = RE::MakeFunctionArguments(true);
		vm->DispatchMethodCall2(handle, "Actor", "OpenInventory", args, cb);
		delete args;
		SKSE::log::info("{} GIVE restraints: inventory exchange opened on {}.", kTag, Name(a));
	}

	void AfterGive()
	{
		auto* a = RE::TESForm::LookupByID<RE::Actor>(g_giveTarget);
		g_giveTarget = 0;
		if (!a || a->IsDead()) return;
		LoadKeywords();
		std::vector<RE::TESBoundObject*> put;
		for (auto& [obj, data] : a->GetInventory())
			if (data.first > 0 && !(data.second && data.second->IsWorn()) && (HasAny(obj, g_kw.restraint) || HasAny(obj, g_kw.give))) put.push_back(obj);
		auto* em = RE::ActorEquipManager::GetSingleton();
		for (auto* o : put) em->EquipObject(a, o, nullptr, 1, nullptr, true, true);
		SKSE::log::info("{} GIVE restraints: {} restraint item(s) equipped on {}.", kTag, put.size(), Name(a));
		const auto id = a->GetFormID();
		SKSE::GetTaskInterface()->AddTask([id]() {
			if (auto* t = RE::TESForm::LookupByID<RE::Actor>(id)) CheckRestraints(t);
		});
	}

	void FreeRestraints(RE::Actor* a)
	{
		if (!a) return;
		LoadKeywords();
		char src[32]{};
		g_api->GetRestrainedSource(a->GetFormID(), src, sizeof(src));
		std::vector<RE::TESBoundObject*> off;
		int locked = 0;
		for (auto& [obj, data] : a->GetInventory()) {
			if (!(data.second && data.second->IsWorn()) || !HasAny(obj, g_kw.restraint)) continue;
			if (HasAny(obj, g_kw.locked)) ++locked;
			else off.push_back(obj);
		}
		auto* em = RE::ActorEquipManager::GetSingleton();
		for (auto* o : off) em->UnequipObject(a, o, nullptr, 1, nullptr, true, true);
		if (locked == 0) g_api->SetRestrained(a->GetFormID(), false, src, 0.0f);
		SKSE::log::info("{} FREE {} (source {}): {} restraint(s) taken off, {} locked device(s) stay on{}.", kTag, Name(a),
			src[0] ? src : "none", off.size(), locked, locked ? " (Devious Devices: their keys are needed; DD unlock comes later, D-A22)" : "");
		if (locked) PapyrusNotify(std::format("{} still wears locked devices. Only their keys open them.", NameOf(a)).c_str());
		if (!off.empty() || locked == 0)
			Narrate("ded_downed_freed", std::format("{} frees {} from their restraints.", NameOf(RE::PlayerCharacter::GetSingleton()), NameOf(a)),
				RE::PlayerCharacter::GetSingleton(), a);
	}

	// ---- S363 K3 / K4 (user: robbed -> a popup on waking: what, who, roughly where; the thief must not despawn; a map
	// marker on the thief). A robber is forced into a free alias of DeD_DownedThieves (DeD_Framework.esp 0x806): an
	// aliased reference is persistent, so a spawned thief survives its cell resetting. What it took is kept in the
	// save's DeD settings (thief.<slot>.*) so the hold ends once everything is back (the thief looted, pickpocketed) or
	// after 30 game days. The objective (the map marker) shows with the report; DeD_MCM shows / completes it.
	std::int32_t CountOf(RE::TESObjectREFR* a_ref, RE::TESBoundObject* a_obj)
	{
		if (!a_ref || !a_obj) return 0;
		const auto counts = a_ref->GetInventoryCounts([a_obj](RE::TESBoundObject& o) { return &o == a_obj; });
		const auto it = counts.find(a_obj);
		return it != counts.end() ? it->second : 0;
	}

	void SendModEventNum(const char* a_name, RE::TESForm* a_sender, const std::string& a_str, float a_num)
	{
		if (auto* src = SKSE::GetModCallbackEventSource()) {
			SKSE::ModCallbackEvent ev{ RE::BSFixedString(a_name), RE::BSFixedString(a_str.c_str()), a_num, a_sender };
			src->SendEvent(&ev);
		}
	}

	constexpr int kThiefSlots = 4;
	float g_thiefPending[kThiefSlots] = {};   // a release sent to DeD_MCM (the alias clears there)

	float ThiefGet(int a_slot, const std::string& a_key) { return g_api->GetSetting(std::format("thief.{}.{}", a_slot, a_key).c_str(), 0.0f); }
	void  ThiefSet(int a_slot, const std::string& a_key, float a_v) { g_api->SetSetting(std::format("thief.{}.{}", a_slot, a_key).c_str(), a_v); }
	void  ThiefClear(int a_slot)
	{
		if (ThiefGet(a_slot, "day") != 0.0f) ThiefSet(a_slot, "day", 0.0f);
		if (ThiefGet(a_slot, "gbase") != 0.0f) ThiefSet(a_slot, "gbase", 0.0f);
		for (int k = 0; k < 3; ++k)
			for (const char* f : { "hi", "lo", "base" })
				if (ThiefGet(a_slot, std::format("it{}{}", k, f)) != 0.0f) ThiefSet(a_slot, std::format("it{}{}", k, f), 0.0f);
	}

	void ThiefRelease(int a_slot, RE::Actor* a_thief, const char* a_how, const char* a_why);   // below (S363 E13)

	void ThiefHold(RE::Actor* a_thief, std::int32_t a_gold0, RE::TESBoundObject* a_item, std::int32_t a_item0)
	{
		auto* q = g_thiefQuest;
		if (!q || !a_thief) {
			SKSE::log::info("{} THIEF-HELD skipped for {}: no DeD_DownedThieves quest (an older DeD_Framework.esp?).", kTag, Name(a_thief));
			return;
		}
		if (!q->IsRunning()) SKSE::log::info("{} THIEF quest started: {}.", kTag, q->Start() ? "ok" : "FAILED");
		int slot = -1;
		for (int i = 0; i < kThiefSlots && slot < 0; ++i)
			if (q->GetAliasedRef(i).get().get() == a_thief) slot = i;
		const bool fresh = slot < 0;
		for (int i = 0; i < kThiefSlots && slot < 0; ++i)
			if (!q->GetAliasedRef(i).get() && Now() - g_thiefPending[i] > 30.0f) slot = i;
		if (slot < 0) {   // S363 E13 (user: the oldest one is released and its recovery quest fails)
			int oldest = -1;
			float od = 1.0e30f;
			for (int i = 0; i < kThiefSlots; ++i)
				if (const float d = ThiefGet(i, "day"); d > 0.0f && d < od) {
					od = d;
					oldest = i;
				}
			if (oldest < 0) {
				SKSE::log::info("{} THIEF-HELD none free for {}: all {} slots hold a thief.", kTag, Name(a_thief), kThiefSlots);
				return;
			}
			const auto old = q->GetAliasedRef(static_cast<std::uint32_t>(oldest)).get();
			ThiefRelease(oldest, old ? old->As<RE::Actor>() : nullptr, "failed", "E13: the oldest hold made room for a new thief - its recovery failed");
			g_thiefPending[oldest] = 0.0f;   // reused at once: the alias is forced natively below, DeD_MCM only fails the objective
			slot = oldest;
		}
		if (fresh) {
			ThiefClear(slot);
			q->ForceRefIntoAlias(static_cast<std::uint32_t>(slot), a_thief);
			ThiefSet(slot, "gbase", static_cast<float>(a_gold0));
			const auto* cal = RE::Calendar::GetSingleton();
			ThiefSet(slot, "day", (cal ? cal->GetDaysPassed() : 0.0f) + 1.0f);   // + 1: 0 means an empty slot
		}
		if (a_item) {
			const auto id = a_item->GetFormID();
			for (int k = 0; k < 3; ++k) {
				if (ThiefGet(slot, std::format("it{}hi", k)) != 0.0f || ThiefGet(slot, std::format("it{}lo", k)) != 0.0f) continue;
				ThiefSet(slot, std::format("it{}hi", k), static_cast<float>(id >> 16));
				ThiefSet(slot, std::format("it{}lo", k), static_cast<float>(id & 0xFFFF));
				ThiefSet(slot, std::format("it{}base", k), static_cast<float>(a_item0));
				break;
			}
		}
		g_thiefShow.insert(slot);
		const bool held = q->GetAliasedRef(slot).get().get() == a_thief;
		SKSE::log::info("{} THIEF-HELD {} (alias {}){}: purse before {}, item {:08X} (had {}) (K4).", kTag, Name(a_thief), slot,
			held ? "" : " - FORCE FAILED", a_gold0, a_item ? a_item->GetFormID() : 0, a_item0);
	}

	void ThiefRelease(int a_slot, RE::Actor* a_thief, const char* a_how, const char* a_why)
	{
		ThiefClear(a_slot);
		g_thiefPending[a_slot] = Now();
		g_thiefShow.erase(a_slot);
		SendModEventNum("DeD_ThiefRelease", a_thief, a_how, static_cast<float>(a_slot));
		if (a_thief && !a_thief->IsDead()) SandboxPackage(a_thief, false);   // S363 N4b
		SKSE::log::info("{} THIEF-RELEASED {} (alias {}): {} (K4).", kTag, Name(a_thief), a_slot, a_why);
	}

	void ThiefTick()
	{
		static float last = 0.0f;
		if (Now() - last < 5.0f) return;
		last = Now();
		auto* q = g_thiefQuest;
		if (!q || !q->IsRunning()) return;
		auto* gold = RE::TESForm::LookupByID<RE::TESBoundObject>(0xF);
		const auto* cal = RE::Calendar::GetSingleton();
		const float today = (cal ? cal->GetDaysPassed() : 0.0f) + 1.0f;
		for (int i = 0; i < kThiefSlots; ++i) {
			if (Now() - g_thiefPending[i] < 30.0f) continue;
			const auto ref = q->GetAliasedRef(static_cast<std::uint32_t>(i)).get();
			auto* a = ref ? ref->As<RE::Actor>() : nullptr;
			const float day = ThiefGet(i, "day");
			if (day == 0.0f) {
				if (a) ThiefRelease(i, a, "expired", "held without a record");
				continue;
			}
			if (!a) {
				ThiefClear(i);
				SKSE::log::info("{} THIEF-RELEASED (alias {}): the alias is empty - the thief is gone (K4).", kTag, i);
				continue;
			}
			bool back = CountOf(a, gold) <= static_cast<std::int32_t>(ThiefGet(i, "gbase"));
			for (int k = 0; k < 3 && back; ++k) {
				const auto hi = static_cast<std::uint32_t>(ThiefGet(i, std::format("it{}hi", k)));
				const auto lo = static_cast<std::uint32_t>(ThiefGet(i, std::format("it{}lo", k)));
				if (!hi && !lo) continue;
				auto* obj = RE::TESForm::LookupByID<RE::TESBoundObject>((hi << 16) | lo);
				if (obj && CountOf(a, obj) > static_cast<std::int32_t>(ThiefGet(i, std::format("it{}base", k)))) back = false;
			}
			if (back) ThiefRelease(i, a, "done", "everything taken is back");
			else if (today - day > 30.0f) ThiefRelease(i, a, "expired", "30 game days passed");
		}
	}

	std::string JoinAnd(const std::vector<std::string>& a_parts)
	{
		std::string out;
		for (std::size_t i = 0; i < a_parts.size(); ++i) {
			if (i) out += (i + 1 == a_parts.size()) ? " and " : ", ";
			out += a_parts[i];
		}
		return out;
	}

	// "near <map marker>, to the <direction> of here" / "in <cell>" (empty: nothing to say)
	std::string WhereIs(RE::Actor* a_who, RE::PlayerCharacter* a_pc)
	{
		if (!a_who || !a_pc) return {};
		auto* cell = a_who->GetParentCell();
		if (cell && cell->IsInteriorCell()) {
			const char* n = cell->GetFullName();
			return (n && *n) ? std::format("in {}", n) : std::string();
		}
		if (a_who->GetWorldspace() != a_pc->GetWorldspace()) return {};
		const auto at = a_who->GetPosition();
		std::string mark;
		float best = 1e30f;
		auto* ws = a_pc->GetWorldspace();
		for (const auto& h : a_pc->GetPlayerRuntimeData().currentMapMarkers) {
			const auto r = h.get();
			if (!r || !InWorld(r.get(), ws)) continue;   // S363 R1
			auto* mm = r->extraList.GetByType<RE::ExtraMapMarker>();
			const char* n = mm && mm->mapData ? mm->mapData->locationName.GetFullName() : nullptr;
			if (!n || !*n) continue;
			const float d = r->GetPosition().GetDistance(at);
			if (d < best) {
				best = d;
				mark = n;
			}
		}
		static const char* kDir[8] = { "north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west" };
		const auto me = a_pc->GetPosition();
		const float deg = std::atan2(at.x - me.x, at.y - me.y) * 57.29578f;
		const int idx = (static_cast<int>(std::lround(deg / 45.0f)) % 8 + 8) % 8;
		if (mark.empty()) return std::format("to the {} of here", kDir[idx]);
		return std::format("near {}, to the {} of here", mark, kDir[idx]);
	}

	void AfterReportTick()
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		const bool due = g_after.stage == 2 && g_after.reportAt > 0.0f && Now() >= g_after.reportAt;
		// S363 V1b (test 13: the encounter broke off mid-struggle after a robbery - no fade, so no report): the report
		// comes once the player is up, out of combat, and no encounter or "after" is running
		const bool late = !due && g_robLate > 0.0f && Now() >= g_robLate && pc && !AfterActive() && !g_encounter.load() &&
						  g_api->GetPhase(pc->GetFormID()) == DeDDowned::Phase::None && !pc->IsInCombat() && !InScene(pc);
		if (!due && !late) return;
		g_after.reportAt = 0.0f;
		g_robLate = 0.0f;
		if (late && !g_robLog.empty())
			SKSE::log::info("{} ROBBERY-REPORT: the encounter ended without the fade - the report now, out of combat (V1b fallback).", kTag);
		if (!pc || g_robLog.empty()) {
			g_robLog.clear();
			g_thiefShow.clear();
			return;
		}
		std::vector<std::uint32_t> robbers;
		for (const auto& r : g_robLog)
			if (std::find(robbers.begin(), robbers.end(), r.robber) == robbers.end()) robbers.push_back(r.robber);
		std::vector<std::string> out;   // S363 N3: the lines, for the panel (and the message box fallback)
		std::vector<bool>        sub;   // S394: the place lines
		for (const auto rid : robbers) {
			auto* robber = RE::TESForm::LookupByID<RE::Actor>(rid);
			const std::string rn = NameOf(robber);
			std::vector<std::uint32_t> victims;
			for (const auto& r : g_robLog)
				if (r.robber == rid && std::find(victims.begin(), victims.end(), r.victim) == victims.end()) victims.push_back(r.victim);
			bool first = true;
			for (const auto vid : victims) {
				std::int32_t g = 0;
				std::vector<std::string> what;
				for (const auto& r : g_robLog)
					if (r.robber == rid && r.victim == vid) {
						g += r.gold;
						if (!r.item.empty()) what.push_back(r.item);
					}
				if (g > 0) what.insert(what.begin(), std::format("{} gold", g));
				if (what.empty()) continue;
				const bool you = vid == pc->GetFormID();
				const std::string from = you ? std::string("you") : NameOf(RE::TESForm::LookupByID<RE::Actor>(vid));
				out.push_back(first ? std::format("While you were down, {} took {} from {}.", rn, JoinAnd(what), from) :
									  std::format("{} also took {} from {}.", rn, JoinAnd(what), from));
				first = false;
			}
			if (first || !robber) continue;
			// S363 N6: measured after N4's move; close by says so
			const bool sameSpace = robber->GetParentCell() == pc->GetParentCell() ||
								   (robber->GetWorldspace() && robber->GetWorldspace() == pc->GetWorldspace());
			const float d = sameSpace ? robber->GetPosition().GetDistance(pc->GetPosition()) : 1.0e9f;
			if (d < 3000.0f) {
				const auto at = robber->GetPosition(), me = pc->GetPosition();
				static const char* kDir[8] = { "north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west" };
				const float deg = std::atan2(at.x - me.x, at.y - me.y) * 57.29578f;
				const int idx = (static_cast<int>(std::lround(deg / 45.0f)) % 8 + 8) % 8;
				out.push_back(std::format("{} is close by, to the {}.", rn, kDir[idx]));
				sub.resize(out.size() - 1, false); sub.push_back(true);
			} else if (const auto where = WhereIs(robber, pc); !where.empty()) {
				out.push_back(std::format("{} was last seen {}.", rn, where));
				sub.resize(out.size() - 1, false); sub.push_back(true);
			}
			if (IsHeldThief(robber)) {
				out.push_back(std::format("{} is marked on your map.", rn));
				sub.resize(out.size() - 1, false); sub.push_back(true);
			}
		}
		std::string text;
		for (const auto& l : out) text += (text.empty() ? "" : "\n") + l;
		sub.resize(out.size(), false);
		g_robReport = out;
		g_robSub = sub;
		bool panel = false;
		if (!out.empty() && g_ui && g_ui->PanelAvailable && g_ui->PanelAvailable() && g_ui->OpenPanelAt)
			panel = g_ui->OpenPanelAt("downed", "robbed", "robbed", 0x14, 0, true);
		if (!out.empty() && !panel) RE::DebugMessageBox(text.c_str());
		const auto lines = out.size();
		SKSE::log::info("{} ROBBERY-REPORT {} line(s) via {}: {} (K3 / N3).", kTag, lines, panel ? "the DeD panel" : "the message box", text);
		if (g_thiefQuest) {
			for (const int slot : g_thiefShow) {
				const auto ref = g_thiefQuest->GetAliasedRef(static_cast<std::uint32_t>(slot)).get();
				SendModEventNum("DeD_ThiefShow", ref.get(), "", static_cast<float>(slot));
				SKSE::log::info("{} THIEF objective {} shown (map marker on {}) (D-K6).", kTag, slot, Name(ref ? ref->As<RE::Actor>() : nullptr));
			}
		}
		g_robLog.clear();
		g_thiefShow.clear();
	}

	// spec 9: gold (up to "Most gold taken", rolled between half and all of it) and one item, moved to the robber
	// ---- S377 the defeat history (user: "a defeat history tab in the menu that tracks who defeated you last and what was
	// done to you when you were defeated. This can help answer questions like 'who put this makeup on me??'"): one record
	// per party defeat of yours - when, where, who beat you, who of your side lay beaten too, each thing a victor did and
	// to whom, how it ended. The last 20 are kept in the save (DeDDowned's own SKSE record). Texts: drafts (register 106).
	std::vector<nlohmann::json> g_history;   // oldest first; under g_histMx
	bool                        g_histOpen = false;
	int                         g_histView = -1;   // the record the panel shows (-1: the list)
	std::mutex                  g_histMx;
	constexpr std::size_t       kHistoryMax = 20;

	std::string HistWho(RE::Actor* a) { return !a ? std::string("someone") : a->IsPlayerRef() ? std::string("you") : NameOf(a); }

	std::string HistCap(std::string a_s)
	{
		if (!a_s.empty() && a_s[0] >= 'a' && a_s[0] <= 'z') a_s[0] = static_cast<char>(a_s[0] - 'a' + 'A');
		return a_s;
	}

	std::string HistJoin(const nlohmann::json& a_arr)
	{
		std::vector<std::string> v;
		if (a_arr.is_array())
			for (const auto& x : a_arr)
				if (x.is_string() && !x.get<std::string>().empty()) v.push_back(x.get<std::string>());
		std::string out;
		for (std::size_t i = 0; i < v.size(); ++i) out += (i == 0 ? "" : i + 1 == v.size() ? " and " : ", ") + v[i];
		return out;
	}

	void HistAddUnique(const char* a_field, const std::string& a_name)
	{
		std::lock_guard lk(g_histMx);
		if (!g_histOpen || g_history.empty() || a_name.empty()) return;
		auto& arr = g_history.back()[a_field];
		for (const auto& x : arr)
			if (x.is_string() && x.get<std::string>() == a_name) return;
		arr.push_back(a_name);
	}

	void HistOpen(RE::Actor* a_by)
	{
		if (g_testQuiet) return;   // the Downed test keeps no history
		{
			std::lock_guard lk(g_histMx);
			if (!g_histOpen || g_history.empty()) {
				auto* pc = RE::PlayerCharacter::GetSingleton();
				char buf[160]{};
				if (auto* cal = RE::Calendar::GetSingleton()) cal->GetTimeDateString(buf, sizeof(buf), true);
				std::string where;
				if (pc) {
					if (auto* loc = pc->GetCurrentLocation(); loc && loc->GetName() && *loc->GetName()) where = loc->GetName();
					else if (auto* cell = pc->GetParentCell(); cell && cell->GetName() && *cell->GetName()) where = cell->GetName();
				}
				if (where.empty()) where = "somewhere in the wilds";   // draft (register 106)
				g_history.push_back({ { "when", std::string(buf) }, { "where", where }, { "by", nlohmann::json::array() },
					{ "beaten", nlohmann::json::array() }, { "acts", nlohmann::json::array() }, { "end", "" } });
				while (g_history.size() > kHistoryMax) g_history.erase(g_history.begin());
				g_histOpen = true;
				SKSE::log::info("{} HISTORY open: {} at {} (S377).", kTag, buf, where);
			}
		}
		if (a_by && !a_by->IsPlayerRef()) HistAddUnique("by", NameOf(a_by));
	}

	void HistAct(const std::string& a_text)
	{
		std::lock_guard lk(g_histMx);
		if (!g_histOpen || g_history.empty() || a_text.empty()) return;
		g_history.back()["acts"].push_back(HistCap(a_text));
		SKSE::log::info("{} HISTORY: {} (S377).", kTag, a_text);
	}

	void HistEnd(const std::string& a_text)
	{
		std::lock_guard lk(g_histMx);
		if (!g_histOpen || g_history.empty()) return;
		if (g_history.back().value("end", std::string{}).empty()) g_history.back()["end"] = a_text;
	}

	void HistClose(const char* a_why)
	{
		std::lock_guard lk(g_histMx);
		if (!g_histOpen) return;
		g_histOpen = false;
		SKSE::log::info("{} HISTORY closed ({}) (S377).", kTag, a_why);
	}

	constexpr std::uint32_t kHistRecord = 0x48495354;   // HIST

	void HistSave(SKSE::SerializationInterface* a_intfc)
	{
		std::string s;
		{
			std::lock_guard lk(g_histMx);
			s = utf8safe::Dump(nlohmann::json(g_history));
		}
		if (!a_intfc->OpenRecord(kHistRecord, 1)) return;
		const auto n = static_cast<std::uint32_t>(s.size());
		a_intfc->WriteRecordData(n);
		if (n) a_intfc->WriteRecordData(s.data(), n);
	}

	void HistLoad(SKSE::SerializationInterface* a_intfc)
	{
		std::uint32_t type = 0, ver = 0, len = 0;
		while (a_intfc->GetNextRecordInfo(type, ver, len)) {
			if (type != kHistRecord || ver != 1) continue;
			std::uint32_t n = 0;
			if (!a_intfc->ReadRecordData(n)) break;
			std::string s(n, '\0');
			if (n && a_intfc->ReadRecordData(s.data(), n) != n) break;
			const auto j = nlohmann::json::parse(s, nullptr, false);
			std::lock_guard lk(g_histMx);
			g_history.clear();
			if (j.is_array())
				for (const auto& r : j)
					if (r.is_object()) g_history.push_back(r);
			g_histOpen = false;
			g_histView = -1;
			SKSE::log::info("{} HISTORY loaded: {} defeat(s) (S377).", kTag, g_history.size());
		}
	}

	void HistRevert(SKSE::SerializationInterface*)
	{
		std::lock_guard lk(g_histMx);
		g_history.clear();
		g_histOpen = false;
		g_histView = -1;
	}

	std::string Rob(RE::Actor* a_robber, RE::Actor* a_victim)
	{
		auto* gold = RE::TESForm::LookupByID<RE::TESBoundObject>(0xF);
		LoadKeywords();
		// S383 (user: "companions should not have their equipped items stolen (that option should only exist for the player)")
		const bool takeEquipped = Setting("robbery.equipped") >= 0.5f && a_victim && a_victim->IsPlayerRef();
		const bool weapons = Setting("robbery.weapons") >= 0.5f, armour = Setting("robbery.armour") >= 0.5f, misc = Setting("robbery.misc") >= 0.5f;
		std::int32_t have = 0;
		std::vector<std::pair<std::int32_t, RE::TESBoundObject*>> pool;
		for (auto& [obj, data] : a_victim->GetInventory()) {
			if (!obj || data.first <= 0) continue;
			if (obj == gold) {
				have = data.first;
				continue;
			}
			auto* e = data.second.get();
			if (!e || e->IsQuestObject() || !obj->GetPlayable() || obj->Is(RE::FormType::KeyMaster)) continue;
			if (e->IsWorn() && !takeEquipped) continue;
			if (HasAny(obj, g_kw.restraint) || HasAny(obj, g_kw.locked)) continue;
			const char* n = obj->GetName();
			if (!n || !*n) continue;
			const bool ok = (weapons && obj->IsWeapon()) || (armour && obj->IsArmor()) ||
			                (misc && obj->Is(RE::FormType::Misc, RE::FormType::SoulGem, RE::FormType::AlchemyItem, RE::FormType::Ingredient, RE::FormType::Book));
			if (ok) pool.emplace_back(obj->GetGoldValue(), obj);
		}
		std::int32_t took = 0;
		const std::int32_t robberGold0 = CountOf(a_robber, gold);   // S363 K4: what the thief had before
		RE::TESBoundObject* itemObj = nullptr;
		std::int32_t robberItem0 = 0;
		const float pct = Setting("robbery.gold") / 100.0f;
		if (gold && have > 0 && pct > 0.0f) {
			const auto cap = static_cast<std::int32_t>(have * pct);
			if (cap > 0) {
				took = std::uniform_int_distribution<std::int32_t>(std::max(1, cap / 2), cap)(g_rng);
				a_victim->RemoveItem(gold, took, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, a_robber);
			}
		}
		std::string item;
		if (!pool.empty()) {
			std::sort(pool.begin(), pool.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
			const auto top = std::min<std::size_t>(pool.size(), 3);
			auto* obj = pool[std::uniform_int_distribution<std::size_t>(0, top - 1)(g_rng)].second;
			item = obj->GetName();
			itemObj = obj;
			robberItem0 = CountOf(a_robber, obj);
			a_victim->RemoveItem(obj, 1, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, a_robber);
		}
		const std::string r = NameOf(a_robber), v = NameOf(a_victim);
		std::string line;
		if (took > 0 && !item.empty()) line = std::format("{} took {} gold and {} from {}", r, took, item, v);
		else if (took > 0) line = std::format("{} took {} gold from {}", r, took, v);
		else if (!item.empty()) line = std::format("{} took {} from {}", r, item, v);
		else line = std::format("{} went through {}'s belongings and found nothing worth taking", r, v);
		if (took > 0 || !item.empty()) g_api->AddRobbed(a_victim->GetFormID(), line.c_str());
		{   // S377 the defeat history (draft, register 106)
			const std::string hv = HistWho(a_victim);
			if (took > 0 && !item.empty()) HistAct(std::format("{} took {} gold and {} from {}", r, took, item, hv));
			else if (took > 0) HistAct(std::format("{} took {} gold from {}", r, took, hv));
			else if (!item.empty()) HistAct(std::format("{} took {} from {}", r, item, hv));
			else HistAct(std::format("{} went through {} belongings and found nothing worth taking", r, hv == "you" ? std::string("your") : hv + "'s"));
		}
		if (took > 0 || !item.empty()) {   // S363 K3 / K4
			g_robLog.push_back({ a_robber->GetFormID(), a_victim->GetFormID(), took, item });
			ThiefHold(a_robber, robberGold0, itemObj, robberItem0);
		}
		SKSE::log::info("{} ROBBERY: {} (purse {}, {} item(s) eligible).", kTag, line, have, pool.size());
		return line + ".";
	}

	// D-A53: Baka marks an aggressive scene on a downed / recovering enemy; its end restarts their down
	struct AssaultWatch
	{
		float since = 0.0f;
		bool  seen = false;
	};
	std::unordered_map<std::uint32_t, AssaultWatch> g_assault;

	void UpdateAssaults()
	{
		for (auto it = g_assault.begin(); it != g_assault.end();) {
			auto* a = RE::TESForm::LookupByID<RE::Actor>(it->first);
			const float t = Now() - it->second.since;
			bool drop = !a || a->IsDead() || t > 900.0f;
			if (!drop) {
				if (InScene(a)) {
					it->second.seen = true;
				} else if (it->second.seen) {
					if (g_api->ResetDowned(it->first, "assault"))
						Narrate("ded_downed_assault_reset", std::format("{} is left where they were taken, beaten back down, whatever strength they had regained gone.", NameOf(a)), nullptr, a);
					SKSE::log::info("{} ASSAULT over on {}: back to the start of Downed (D-A53).", kTag, Name(a));
					drop = true;
				} else if (t > 20.0f) {
					SKSE::log::info("{} ASSAULT mark on {} dropped: no scene started.", kTag, Name(a));
					drop = true;
				}
			}
			it = drop ? g_assault.erase(it) : std::next(it);
		}
	}

	// ---- S347 (A4 leg 4b, spec 19.2): the encounter coordinator. When the player is Downed with victorious enemies
	// near, each victor decides (SkyrimNet decision template ded_downed/victor_choice, chat fallback
	// ded_downed_victor_choice) whom to turn to among the downed party and what to do; sexual choices become a group
	// scene (by chance, up to "Most partners") or single turns, run one after another through Baka's scene start
	// (ModEvents DeD_DownedVictorJoin x n + DeD_DownedVictorTurn); the player and the companions in range are scene-
	// pacified for the whole encounter (no timer ends mid-encounter, companions do not rejoin the fight). Robbery and
	// threats are logged and wait for leg 4d. At the end everyone is released; the player's "after" comes in 4c.
	// ---- S351 (spec 20, D-A65..D-A68): what victors may do. Each outcome has a level (Never .. Very often); an outcome
	// at Never or whose module is missing is never offered to the LLM. The decision model returns a probability per
	// offered outcome; "Weighted choices" multiplies them by the levels and rolls (off: the model's top pick). Robbery is
	// its own yes / no question, run before the outcome. "Keep going": after each turn a victor is asked again (with
	// what they already did) until they leave or reach "Most turns per victor".
	struct OutcomeDef
	{
		const char* key;
		const char* setting;
	};
	void HelpPlayerUp(RE::PlayerCharacter* a_pc, RE::Actor* a_helper, const char* a_how);   // S352, below

	// S381 (user: threaten is "an opening line for another act"): "threaten" is no outcome a victor picks any more. It
	// opens another act (out.threaten = how often), and stays an internal turn for the fallbacks and the test.
	const OutcomeDef kOutcomes[] = { { "sex", "out.sex" }, { "strip", "out.strip" },
		{ "tattoo", "out.tattoo" }, { "makeup", "out.makeup" }, { "execute", "out.execute" }, { "tie", "out.tie" }, { "sell", "out.sell" },
		{ "enslave", "out.enslave" }, { "leave", "out.leave" } };   // S371: sell / enslave
	constexpr float kLevelMult[] = { 0.0f, 0.3f, 1.0f, 2.5f, 5.0f };
	// S381 (user: "harden the settings that allow users to determine outcome probability both in AI driven pick mode,
	// and mechanical, user set probability mode"):
	constexpr float kLevelShare[] = { 0.0f, 1.0f, 3.0f, 6.0f, 10.0f };      // the levels alone: each outcome's weight
	constexpr float kLevelFloor[] = { 0.0f, 0.0f, 0.0f, 0.15f, 0.30f };     // the AI decides: the least share at Often / Very often
	constexpr float kOpenChance[] = { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f };     // out.threaten: how often a threat opens the act
	constexpr float kRobChance[] = { 0.0f, 0.15f, 0.35f, 0.6f, 0.85f };     // the levels alone: a robbery
	constexpr float kTieWeight = 0.5f;   // S432 (user: "Make the chance lower")
	int g_threatTurns = 0;   // threat-only turns this encounter (two at most)
	int g_turnsStarted = 0;  // S381: turns started this encounter (encounter.totalturns)
	std::size_t g_turnCounted = static_cast<std::size_t>(-1);   // S388 B5: the last turn counted toward the limit
	const char* const kLevelName[] = { "Never", "Rarely", "Sometimes", "Often", "Very often" };

	bool HasPlugin(const char* a_name)
	{
		auto* dh = RE::TESDataHandler::GetSingleton();
		return dh && (dh->LookupLoadedModByName(a_name) || dh->LookupLoadedLightModByName(a_name));
	}

	// S457 L7 (module separation): another DeD module is asked through DeDService's module registry (its host registered
	// this load), never through its plugin name.
	bool ModuleUp(const char* a_id)
	{
		const bool up = g_api && g_api->RegistryModuleActive && g_api->RegistryModuleActive(a_id);
		static std::unordered_set<std::string> s_logged;   // one line per module per session (S457 sentinel)
		if (s_logged.insert(std::string(a_id) + (up ? "+" : "-")).second)
			SKSE::log::info("[DeDDowned] module '{}' {} in DeDService's registry (S457 L7).", a_id, up ? "active" : "not active");
		return up;
	}

	bool NeedMet(int a_need)
	{
		const bool baka = ModuleUp("baka");
		switch (a_need) {
		case 1: return baka;
		case 2: return baka && (HasPlugin("SexLab.esm") || HasPlugin("OStim.esp"));
		case 3: return ModuleUp("slavetats") && HasPlugin("SlaveTats.esp");   // S457 L7: the SlaveTats module, no Baka
		case 4: return baka && HasPlugin("SimpleSlavery.esp");            // S371
		case 5: return baka && HasPlugin("Follower Slavery Mod.esp");     // S371
		case 6: case 7: case 8:                                            // S448: the other defeat mod is installed
			for (const auto& o : kOtherDefeats) if (o.need == a_need && HasPlugin(o.file)) return true;
			return false;
		case 9: return baka && HasPlugin(kSA);                             // S456: SkyrimNet Slave Auction
		case 10: return NeedMet(4) || NeedMet(9);                          // S456: sell - either auction
		case 11: return NeedMet(5) || NeedMet(9);                          // S456: enslave - FSM or the auction
		default: return true;
		}
	}

	int Level(const char* a_setting) { return std::clamp(static_cast<int>(Setting(a_setting) + 0.5f), 0, 4); }

	// S451 (user: "every encounter lane getting a gender setting option ... applied across all defeat types"; layout B):
	// who with whom. The sex of an actor: DeDService's one answer for every module (S544 PersonSex: SexLab's own setting, the
	// futa row, the game's sex; 2 = either); -1 for a creature (left to the creature settings). The player as the doer is
	// never limited.
	int SexOf(RE::Actor* a_actor)
	{
		if (!a_actor) return -1;
		if (!a_actor->IsPlayerRef() && !IsHumanoid(a_actor)) return -1;
		if (g_api) return g_api->PersonSex(a_actor->GetFormID());
		auto* base = a_actor->GetActorBase();
		return base && base->GetSex() == RE::SEX::kFemale ? 1 : 0;
	}

	int PairIndex(const char* a_lane)
	{
		return DeDPairing::Effective(Setting("pair.all"), Setting(std::format("pair.{}", a_lane).c_str()));
	}

	// an outcome / spoils key ("sex", "sell", "rob" ...) done by a_doer to a_receiver; a key with no lane always passes
	bool PairOk(const char* a_key, std::uint32_t a_doer, std::uint32_t a_receiver)
	{
		const char* lane = DeDPairing::LaneOf(a_key);
		if (!lane || a_doer == 0x14 || !a_receiver) return true;
		const int ds = SexOf(RE::TESForm::LookupByID<RE::Actor>(a_doer));
		const int rs = SexOf(RE::TESForm::LookupByID<RE::Actor>(a_receiver));
		if (ds < 0 || rs < 0) return true;
		return DeDPairing::Allowed(PairIndex(lane), ds, rs);
	}
	bool PairOk(const std::string& a_key, std::uint32_t a_doer, std::uint32_t a_receiver) { return PairOk(a_key.c_str(), a_doer, a_receiver); }

	int NeedOf(const char* a_setting)
	{
		for (const auto& d : kSettings) if (!std::strcmp(d.key, a_setting)) return d.need;
		return 0;
	}

	std::vector<std::string> OfferedOutcomes()
	{
		std::vector<std::string> out;
		for (const auto& o : kOutcomes)
			if ((Level(o.setting) > 0 || !std::strcmp(o.key, "leave")) && NeedMet(NeedOf(o.setting))) out.emplace_back(o.key);
		return out;
	}

	struct VictorChoice
	{
		std::string target;
		std::string top;                                   // the model's own pick
		std::unordered_map<std::string, float> probs;      // per offered outcome (decision) or normalised scores (chat)
		float robP = -1.0f;                                // P(rob as well); -1 = not asked / not answered
		bool  done = false;
		std::unordered_map<std::string, float> tprobs;     // S374 AA11: per target key (decision)
	};
	struct EncTurn
	{
		std::vector<std::uint32_t> victors;
		std::uint32_t              target = 0;
		std::string                action = "sex";   // sex, rob, threaten, strip, tattoo, makeup, execute
		std::uint32_t              robBy = 0;        // S377 AC4 (a): a robbery folded into this turn (the robber, the robbed)
		std::uint32_t              robTarget = 0;
		std::string                sale;             // S444b: this tie comes before a sale ("sell" / "enslave")
		bool                       due = false;      // S444b: the sale itself, its time is up
		bool                       beast = false;    // S515: a creature's turn - its struggle, then a scene; no LLM, no keep going
	};
	bool BakaPresent();   // below (S363 O3)

	// S363 flow S1 (user: a victim who wins a victor's struggle is safe from THAT victor's Baka escalations - the scene,
	// strip, tattoo, makeup, execute; robbery and threats stay; other victors may still try their own struggle)
	bool IsEscalation(const std::string& a_action)
	{
		return a_action == "sex" || a_action == "strip" || a_action == "tattoo" || a_action == "makeup" || a_action == "execute" ||
		       a_action == "tie" ||   // S432
		       a_action == "sell" || a_action == "enslave";   // S371
	}
	std::uint64_t PairKey(std::uint32_t a_victor, std::uint32_t a_victim) { return (static_cast<std::uint64_t>(a_victor) << 32) | a_victim; }

	struct VictorState
	{
		int                               turns = 0;     // outcome turns taken (keep-going cap; robbery not counted)
		std::vector<std::string>          doneLines;     // what they did (keep-going context)
		std::unordered_set<std::uint32_t> robbed;        // targets they already robbed
		std::vector<std::string>          offered;       // the outcomes offered at their last ask
		bool                              robAsked = false;
		bool                              pending = false;   // a keep-going re-ask is out
		float                             askedAt = 0.0f;
		bool                              finished = false;
		std::unordered_set<std::uint32_t> cand;              // S451: the targets this victor may do anything to (who with whom)
		std::uint32_t                     forced = 0;        // S451: the target picked first (the outcomes differ per target)
		bool                              pairNone = false;  // S451: nothing allowed on anyone - not asked
	};
	struct Encounter
	{
		enum class Stage { Idle, Deciding, Running } stage = Stage::Idle;
		bool                                     tried = false;   // once per player down
		std::vector<std::uint32_t>               victors;
		std::vector<std::pair<std::string, std::uint32_t>> targets;   // key -> FormID; the player first
		std::vector<std::uint32_t>               held;            // scene-pacified for the encounter
		std::unordered_map<std::uint32_t, VictorChoice> choices;   // written by SkyrimNet worker threads (g_mx)
		std::unordered_map<std::uint32_t, VictorState>  vs;        // game thread only
		nlohmann::json                           targetsJson = nlohmann::json::array();
		std::string                              location;
		float                                    decideStart = 0.0f;
		std::vector<EncTurn>                     turns;
		std::size_t                              turn = 0;
		float                                    turnStart = 0.0f;
		bool                                     sceneSeen = false;
		std::unordered_set<std::uint32_t>        struggled;     // S363 flow: victims SUBDUED this encounter (lost a struggle) - scenes go straight
		std::unordered_set<std::uint64_t>        blocked;       // S363 flow S1: (victor << 32 | victim) - the victim won that victor's struggle
		std::uint32_t                            curVictor = 0; // the victor who struggles in the running turn
		bool                                     curStruggle = false;
		std::string                              endNow;        // S363 flow: end the running turn (a victim broke free)
		float                                    outcomeDoneAt = 0.0f;   // S377 AC4 (b): Baka reported the outcome done
		bool                                     gloated = false;        // S377 AC4 (c): this turn's one gloat
		bool                                     beatWaits = false;      // S377 AC4: a tattoo / makeup line waits for what was applied
		std::string                              beatPrefix;             // S377 AC4 (a): the folded robbery's line, said with the turn's
		bool                                     running = false;   // a turn is in progress
		bool                                     friendly = false;  // S352 (spec 15): companions after a won fight
		std::uint32_t                            helper = 0;        // the companion who helps the player up
		std::vector<std::uint32_t>               beasts;            // S515: creature victors (one turn each, no LLM)
		std::unordered_set<std::uint64_t>        beastTried;        // S515: (creature << 32 | victim) pairs offered already
	} g_enc;

	RE::Actor* PartySceneActor()
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (pc && InScene(pc)) return pc;
		for (const auto& [key, id] : g_enc.targets)
			if (auto* a = RE::TESForm::LookupByID<RE::Actor>(id); a && !a->IsDead() && IsCompanion(a) && InScene(a)) return a;
		for (const auto id : g_after.held)
			if (auto* a = RE::TESForm::LookupByID<RE::Actor>(id); a && !a->IsDead() && InScene(a)) return a;
		return nullptr;
	}

	bool g_skyrimNet = false;   // FindFunctions() resolved at data load

	std::string Lower(std::string a_s)
	{
		for (auto& c : a_s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		return a_s;
	}

	std::string Trim(const std::string& a_s)
	{
		const auto b = a_s.find_first_not_of(" \t\r\n\"'`");
		if (b == std::string::npos) return {};
		const auto e = a_s.find_last_not_of(" \t\r\n\"'`");
		return a_s.substr(b, e - b + 1);
	}

	// game thread: the context of one victor's ask (offered outcomes, robbery question, keep-going history)
	// S363 E5 / E6: guards take part with reduced likelihoods and never rob; nobody robs in a town or with guards near
	bool GuardsNear(RE::PlayerCharacter* a_pc)
	{
		if (LocHasAny(a_pc->GetCurrentLocation(), { 0x13168, 0x13166 })) return true;   // city, town
		bool nearby = false;
		if (auto* pl = RE::ProcessLists::GetSingleton())
			pl->ForEachHighActor([&](RE::Actor* a) {
				if (a && !a->IsDead() && a->IsGuard() && a->GetDistance(a_pc) < 4000.0f) {
					nearby = true;
					return RE::BSContainer::ForEachResult::kStop;
				}
				return RE::BSContainer::ForEachResult::kContinue;
			});
		return nearby;
	}

	bool NoRobberyHere(std::uint32_t a_victor)
	{
		auto* v = RE::TESForm::LookupByID<RE::Actor>(a_victor);
		auto* pc = RE::PlayerCharacter::GetSingleton();
		const bool guard = v && v->IsGuard();
		const bool nearby = pc && GuardsNear(pc);
		if (guard || nearby)
			SKSE::log::info("{} ROBBERY not asked for {}: {} (E5 / E6).", kTag, Name(v), guard ? "a guard" : "a town or guards near");
		return guard || nearby;
	}

	bool TieAllowed(RE::Actor* a_victor, RE::Actor* a_target)
	{
		return Level("out.tie") > 0 && !g_enc.friendly && a_victor && a_target && !a_victor->IsGuard() && !a_victor->IsChild() && !a_target->IsChild() &&
		       !g_tieGiven.contains(a_target->GetFormID()) && !g_api->IsRestrained(a_target->GetFormID());
	}

	std::string VictorCtx(std::uint32_t a_victor, bool a_again, std::uint32_t a_forced = 0)
	{
		auto& st = g_enc.vs[a_victor];
		st.offered = OfferedOutcomes();
		{   // S363 S1: blocked with every downed target -> no escalation offered
			bool all = !g_enc.targets.empty();
			for (const auto& [key, id] : g_enc.targets)
				if (!g_enc.blocked.contains(PairKey(a_victor, id))) all = false;
			if (all) std::erase_if(st.offered, [](const std::string& k) { return IsEscalation(k); });
		}
		{   // S371 (spec 7.1, R-SL2): sell needs the player among the targets, enslave a downed companion; never a guard,
			// never a friendly encounter
			auto* vic = RE::TESForm::LookupByID<RE::Actor>(a_victor);
			const bool guardV = vic && vic->IsGuard();
			bool hasPlayer = false, hasComp = false;
			for (const auto& [key, id] : g_enc.targets) {
				auto* ta = RE::TESForm::LookupByID<RE::Actor>(id);
				if (!ta) continue;
				if (ta->IsPlayerRef()) hasPlayer = true;
				else if (IsCompanion(ta)) hasComp = true;
			}
			const bool noSell = g_enc.friendly || guardV || !hasPlayer;   // S444b: offered as before - the turn ties first
			const bool keptV = vic && (QuestHeld(vic) || vic->IsEssential() || (vic->GetActorBase() && vic->GetActorBase()->IsUnique()));   // S381 E12 relaxed
			const bool noEnslave = g_enc.friendly || guardV || !hasComp || keptV;
			if (noSell || noEnslave)
				std::erase_if(st.offered, [&](const std::string& k) { return (k == "sell" && noSell) || (k == "enslave" && noEnslave); });
		}
		if (std::find(st.offered.begin(), st.offered.end(), "tie") != st.offered.end()) {   // S432
			auto* vic = RE::TESForm::LookupByID<RE::Actor>(a_victor);
			bool any = false;
			for (const auto& [key, id] : g_enc.targets)
				if (TieAllowed(vic, RE::TESForm::LookupByID<RE::Actor>(id))) any = true;
			const bool child = any && ChildNear(RE::PlayerCharacter::GetSingleton());
			if (!any || child) {
				std::erase(st.offered, std::string("tie"));
				SKSE::log::info("{} TIE not offered to {}: {} (S432).", kTag, Name(vic), child ? "a child is near" : "a guard, a friend, or everyone was bound already");
			}
		}
		if (g_enc.friendly) {   // S352 (spec 15, D-A45): never Execute for a companion acting on the player; Help Up instead of Leave
			std::erase_if(st.offered, [](const std::string& k) { return k == "execute" || k == "leave"; });
			st.offered.insert(st.offered.begin(), "help_up");
			if (Level("out.threaten") > 0) st.offered.emplace_back("threaten");   // S381: a companion may still scold before helping
		}
		st.robAsked = !g_enc.friendly && Level("out.rob") > 0 && st.robbed.size() < g_enc.targets.size() && !NoRobberyHere(a_victor);   // S363 E5 / E6
		// S451 (user: "I'd rather that unavailable options don't reach it at all"): per target, only what who with whom
		// allows this victor to do to them. A target with nothing allowed is left out. When the allowed outcomes differ
		// between the targets left, the AI picks the target first (the same decision without the outcome question), then
		// is asked about that one target with its own outcomes.
		std::unordered_map<std::uint32_t, std::vector<std::string>> by;
		std::unordered_map<std::uint32_t, bool> robBy;
		std::string refused;
		st.cand.clear();
		for (const auto& [key, id] : g_enc.targets) {
			std::vector<std::string> mine;
			bool any = g_enc.friendly;   // a friend's help_up is always there
			for (const auto& k : st.offered) {
				if (!PairOk(k, a_victor, id)) {
					refused += std::format("{}:{} ", key, k);
					continue;
				}
				mine.push_back(k);
				if (k != "leave" && k != "help_up") any = true;
			}
			const bool robOk = PairOk("rob", a_victor, id);
			if (st.robAsked && !robOk) refused += std::format("{}:rob ", key);
			const bool rob = st.robAsked && robOk;
			if (any || rob) {
				st.cand.insert(id);
				by[id] = std::move(mine);
				robBy[id] = rob;
			}
		}
		st.pairNone = st.cand.empty();
		if (a_forced && !st.cand.contains(a_forced)) a_forced = 0;
		st.forced = a_forced;
		bool mixed = false;
		if (!g_enc.friendly && !a_forced && st.cand.size() > 1) {
			const auto first = *st.cand.begin();
			for (const auto id : st.cand)
				if (by[id] != by[first] || robBy[id] != robBy[first]) mixed = true;
		}
		std::vector<std::string> offerKeys = st.offered;
		bool robOffer = st.robAsked;
		if (a_forced) {
			offerKeys = by[a_forced];
			robOffer = robBy[a_forced];
		} else if (mixed) {
			offerKeys.clear();
			robOffer = false;
		} else if (!st.cand.empty()) {
			offerKeys = by[*st.cand.begin()];
			robOffer = robBy[*st.cand.begin()];
		}
		if (!refused.empty() || st.pairNone || mixed || a_forced) {
			const std::string how = st.pairNone ? ", nothing allowed on anyone - not asked" :
			                        a_forced    ? std::format(", asked about {:08X} alone", a_forced) :
			                        mixed       ? std::string(", the outcomes differ - the target is asked first") : std::string();
			SKSE::log::info("{} PAIR {:08X}: not allowed [{}] -> {} target(s) left{} (S451).", kTag, a_victor, refused, st.cand.size(), how);
		}
		nlohmann::json offer = nlohmann::json::object();
		offer["threaten"] = false;   // S381: the prompts still name it
		for (const auto& k : offerKeys) offer[k] = true;
		offer["rob"] = robOffer;
		std::string done;
		for (const auto& l : st.doneLines) done += (done.empty() ? "" : "; ") + l;
		{
			std::lock_guard lk(g_mx);
			g_enc.choices.erase(a_victor);
		}
		nlohmann::json shuffled = g_enc.targetsJson;   // S374 AA11: no fixed "player first"
		if (shuffled.is_array() && !st.cand.empty()) {   // S451: only the targets left (the one picked first, when it was)
			nlohmann::json keep = nlohmann::json::array();
			for (const auto& t : shuffled) {
				const std::uint32_t id = t.contains("id") && t["id"].is_number_unsigned() ? t["id"].get<std::uint32_t>() : 0u;
				if (a_forced ? id == a_forced : st.cand.contains(id)) keep.push_back(t);
			}
			shuffled = keep;
		}
		if (shuffled.is_array() && shuffled.size() > 1) {
			std::vector<nlohmann::json> v(shuffled.begin(), shuffled.end());
			std::shuffle(v.begin(), v.end(), g_rng);
			shuffled = v;
		}
		if (shuffled.is_array())   // S444: the prompt says who lies bound
			for (auto& t : shuffled)
				if (t.contains("id") && t["id"].is_number_unsigned()) t["bound"] = TiedByDeD(t["id"].get<std::uint32_t>());
		return utf8safe::Dump(nlohmann::json{ { "victorId", a_victor }, { "targets", shuffled }, { "location", g_enc.location },
			{ "offer", offer }, { "again", a_again }, { "done", done }, { "targetonly", mixed } });   // S451: targetonly
	}

	void StoreChoice(std::uint32_t a_victor, std::string a_target, std::string a_top, std::unordered_map<std::string, float> a_probs,
		float a_robP, const char* a_how, std::unordered_map<std::string, float> a_tprobs = {})
	{
		a_target = Lower(Trim(a_target));   // hard rule 9: trim before matching
		a_top = Lower(Trim(a_top));
		std::unordered_map<std::string, float> probs;
		std::string list;
		for (auto& [k, v] : a_probs) {
			const auto key = Lower(Trim(k));
			probs[key] = v;
			list += std::format("{} {:.2f} ", key, v);
		}
		SKSE::log::info("{} ENCOUNTER answer {:08X}: target={} top={} probabilities [{}] rob={:.2f} ({}).", kTag, a_victor, a_target,
			a_top, list, a_robP, a_how);
		std::unordered_map<std::string, float> tp;
		std::string tlist;
		for (auto& [k, v] : a_tprobs) {
			tp[Lower(Trim(k))] = v;
			tlist += std::format("{} {:.2f} ", Lower(Trim(k)), v);
		}
		if (!tlist.empty()) SKSE::log::info("{} ENCOUNTER answer {:08X}: target probabilities [{}] (AA11).", kTag, a_victor, tlist);
		std::lock_guard lk(g_mx);
		g_enc.choices[a_victor] = { a_target, a_top, std::move(probs), a_robP, true, std::move(tp) };
	}

	void AskFallback(std::uint32_t a_victor, const std::string& a_ctx)
	{
		if (!PublicSendCustomPromptToLLM) {
			StoreChoice(a_victor, "", "leave", {}, -1.0f, "no SkyrimNet prompt API");
			return;
		}
		const bool queued = PublicSendCustomPromptToLLM(g_enc.friendly ? "ded_downed_companion_choice" : "ded_downed_victor_choice", "", a_ctx.c_str(),
			[a_victor](const char* a_response, int a_success) {
				std::string target, top;
				std::unordered_map<std::string, float> probs;
				float rob = -1.0f;
				if (a_success == 1 && a_response) {
					const std::string r = a_response;
					const auto b = r.find('{'), e = r.rfind('}');
					const auto j = (b != std::string::npos && e != std::string::npos && e > b) ?
					                   nlohmann::json::parse(r.substr(b, e - b + 1), nullptr, false) : nlohmann::json();
					if (j.is_object()) {
						target = j.value("target", std::string{});
						float sum = 0.0f, best = -1.0f;
						if (j.contains("scores") && j["scores"].is_object()) {
							for (auto& [k, v] : j["scores"].items()) {
								const float x = v.is_number() ? std::clamp(v.get<float>(), 0.0f, 10.0f) : 0.0f;
								probs[k] = x;
								sum += x;
								if (x > best) { best = x; top = k; }
							}
						}
						if (sum > 0.0f) for (auto& [k, v] : probs) v /= sum;
						if (top.empty()) top = j.value("action", std::string{});
						if (j.contains("rob") && j["rob"].is_number()) rob = std::clamp(j["rob"].get<float>() / 10.0f, 0.0f, 1.0f);
					}
				}
				StoreChoice(a_victor, target, top.empty() ? "leave" : top, std::move(probs), rob,
					a_success == 1 ? "chat fallback" : "chat fallback failed");
			});
		if (!queued) StoreChoice(a_victor, "", "leave", {}, -1.0f, "chat fallback not queued");
	}

	std::uint32_t PickTargetFirst(std::uint32_t a_victor, const std::unordered_map<std::string, float>& a_tp, const std::string& a_choice);   // below (S451)

	void AskVictor(std::uint32_t a_victor, const std::string& a_ctx)
	{
		if (g_testQuiet) {   // S375: the test answers (a keep-going ask -> leave)
			const bool again = a_ctx.find("\"again\":true") != std::string::npos;
			const std::string act = again ? "leave" : g_testAct;
			StoreChoice(a_victor, "t0", act, { { act, 1.0f } }, 0.0f, "test (quiet)");
			return;
		}
		if (g_enc.vs[a_victor].pairNone) {   // S451: who with whom allows nothing on anyone - the AI is not asked
			StoreChoice(a_victor, "", g_enc.friendly ? "help_up" : "leave", {}, -1.0f, "who with whom: nothing allowed - not asked (S451)");
			return;
		}
		// S388 B6: with "The AI decides" off the levels alone pick the act, so the AI is not asked at all (it was asked for
		// the target and the robbery only - one call and up to 25 s of waiting per victor). The target: you by your share,
		// the downed companions by theirs (encounter.companionshare); the robbery by its level.
		if (!g_enc.friendly && Setting("encounter.weighted") < 0.5f) {
			const float share = std::clamp(Setting("encounter.companionshare") / 100.0f, 0.0f, 1.0f);
			const auto& cand = g_enc.vs[a_victor].cand;   // S451: only the targets left
			const auto in = [&](std::uint32_t a_id) { return cand.empty() || cand.contains(a_id); };
			int comps = 0;
			for (const auto& [key, id] : g_enc.targets)
				if (id != 0x14 && in(id)) ++comps;
			std::unordered_map<std::string, float> tp;
			for (const auto& [key, id] : g_enc.targets)
				if (in(id)) tp[key] = id == 0x14 ? (comps ? 1.0f - share : 1.0f) : share / static_cast<float>(std::max(comps, 1));
			StoreChoice(a_victor, "", "", {}, -1.0f, "the levels alone - the AI is not asked (S388 B6)", std::move(tp));
			return;
		}
		if (!PublicSendCustomDecisionToLLM) {
			AskFallback(a_victor, a_ctx);
			return;
		}
		if (a_ctx.find("\"targetonly\":true") != std::string::npos) {   // S451: the target first, then its own outcomes
			const bool again = a_ctx.find("\"again\":true") != std::string::npos;
			const auto next = [a_victor, again](std::unordered_map<std::string, float> a_tp, std::string a_choice, std::string a_how) {
				SKSE::GetTaskInterface()->AddTask([a_victor, again, a_tp, a_choice, a_how]() {
					const auto pick = PickTargetFirst(a_victor, a_tp, a_choice);
					SKSE::log::info("{} PAIR {:08X}: target first ({}) -> {:08X}; now its own outcomes (S451).", kTag, a_victor, a_how, pick);
					AskVictor(a_victor, VictorCtx(a_victor, again, pick));
				});
			};
			const bool q = PublicSendCustomDecisionToLLM("ded_downed/victor_choice", a_ctx.c_str(), 0,
				[next](const char*, const char* a_json, int a_success) {
					std::unordered_map<std::string, float> tp;
					std::string choice;
					if (a_success == 1 && a_json) {
						const auto j = nlohmann::json::parse(a_json, nullptr, false);
						if (j.is_object() && j.contains("answers") && j["answers"].contains("target")) {
							const auto& t = j["answers"]["target"];
							choice = Lower(Trim(t.value("choice", std::string{})));
							if (t.contains("probabilities") && t["probabilities"].is_object())
								for (auto& [k, v] : t["probabilities"].items())
									if (v.is_number()) tp[Lower(Trim(k))] = v.get<float>();
						}
					}
					next(std::move(tp), std::move(choice), a_success == 1 ? "the AI" : "the decision failed - by the shares");
				});
			if (!q) next({}, "", "not queued - by the shares");
			return;
		}
		const bool queued = PublicSendCustomDecisionToLLM(g_enc.friendly ? "ded_downed/companion_choice" : "ded_downed/victor_choice", a_ctx.c_str(), 0,
			[a_victor, a_ctx](const char*, const char* a_json, int a_success) {
				if (a_success == 1 && a_json) {
					const auto j = nlohmann::json::parse(a_json, nullptr, false);
					std::string target, top;
					std::unordered_map<std::string, float> probs, tprobs;
					float rob = -1.0f;
					if (j.is_object() && j.contains("answers")) {
						const auto& an = j["answers"];
						if (an.contains("target")) {
							target = an["target"].value("choice", std::string{});
							if (an["target"].contains("probabilities") && an["target"]["probabilities"].is_object())   // S374 AA11
								for (auto& [k, v] : an["target"]["probabilities"].items())
									if (v.is_number()) tprobs[k] = v.get<float>();
						}
						if (an.contains("action")) {
							top = an["action"].value("choice", std::string{});
							if (an["action"].contains("probabilities") && an["action"]["probabilities"].is_object())
								for (auto& [k, v] : an["action"]["probabilities"].items())
									if (v.is_number()) probs[k] = v.get<float>();
						}
						if (an.contains("rob") && an["rob"].contains("noul") && an["rob"]["noul"].is_number()) rob = an["rob"]["noul"].get<float>();
					}
					StoreChoice(a_victor, target, top, std::move(probs), rob, "decision", std::move(tprobs));
					return;
				}
				SKSE::log::info("{} ENCOUNTER decision failed for {:08X} ({}) -> chat fallback.", kTag, a_victor, a_json ? a_json : "");
				AskFallback(a_victor, a_ctx);
			});
		if (!queued) AskFallback(a_victor, a_ctx);
	}

	// game thread: D-A66 / D-A67 -> (target, outcome, rob as well)
	struct Pick
	{
		std::uint32_t target = 0;
		std::string   action = "leave";
		bool          rob = false;
	};
	std::unordered_map<std::uint32_t, int> g_targetTaken;   // S374 AA11: turns given per target this encounter

	// S374 AA11 (moved out of Roll in S451): the target from the AI's shares; S451: only among the targets left
	std::uint32_t RollTarget(std::uint32_t a_victor, const VictorChoice& a_c)
	{
		const auto& cand = g_enc.vs[a_victor].cand;
		const auto in = [&](std::uint32_t a_id) { return cand.empty() || cand.contains(a_id); };
		std::uint32_t target = g_enc.targets.front().second;   // an unknown key falls back to the player
		for (const auto& [key, id] : g_enc.targets)
			if (key == a_c.target) target = id;
		if (!in(target))   // S451: the pick (or the fallback) is not a target left: the first one left
			for (const auto& [key, id] : g_enc.targets)
				if (in(id)) {
					target = id;
					break;
				}
		if (g_enc.targets.size() > 1 && !a_c.tprobs.empty()) {   // S374 AA11: rolled like the action; D-AA7 the spread rule
			std::vector<std::pair<std::uint32_t, float>> w;
			float sum = 0.0f;
			std::string list;
			// S377 AC5 (your fight: the decision gave you 0.84-0.90 and the spread only halved you - a companion was picked
			// about 31% of the time): the decision's shares, normalised; the companions together get at least
			// encounter.companionshare (taken from your share, kept in proportion among them); a target an earlier victor
			// already took weighs x0.25 (was x0.5)
			std::vector<std::tuple<std::string, std::uint32_t, float>> base;
			float total = 0.0f, comp = 0.0f;
			for (const auto& [key, id] : g_enc.targets) {
				if (!in(id)) continue;   // S451: not a target left
				const auto it = a_c.tprobs.find(key);
				const float pr = std::max(it != a_c.tprobs.end() ? it->second : 0.0f, 0.02f);
				base.emplace_back(key, id, pr);
				total += pr;
				if (id != 0x14) comp += pr;
			}
			const float share = std::clamp(Setting("encounter.companionshare") / 100.0f, 0.0f, 1.0f);
			const bool hasPlayer = std::any_of(base.begin(), base.end(), [](const auto& b) { return std::get<1>(b) == 0x14; });
			const bool lift = hasPlayer && comp > 0.0f && total > 0.0f && comp / total < share;
			for (const auto& [key, id, raw] : base) {
				float pr = total > 0.0f ? raw / total : 0.0f;
				if (lift) pr = id == 0x14 ? (1.0f - share) : share * (raw / comp);
				if (g_targetTaken[id] > 0) pr *= 0.25f;   // already given a turn by an earlier victor
				w.emplace_back(id, pr);
				sum += pr;
				list += std::format("{} {:.2f}{} ", key, pr, g_targetTaken[id] > 0 ? " (taken)" : "");
			}
			if (lift) list += std::format("(companions lifted to {:.0f}%) ", share * 100.0f);
			float r = std::uniform_real_distribution<float>(0.0f, sum)(g_rng);
			for (const auto& [id, pr] : w) {
				target = id;
				if ((r -= pr) <= 0.0f) break;
			}
			SKSE::log::info("{} ENCOUNTER target roll {:08X}: [{}] -> {:08X} (AA11).", kTag, a_victor, list, target);
		}
		return target;
	}

	// S451: the target picked first (the outcomes differ per target): the AI's shares, else even shares over the targets left
	std::uint32_t PickTargetFirst(std::uint32_t a_victor, const std::unordered_map<std::string, float>& a_tp, const std::string& a_choice)
	{
		VictorChoice c;
		c.target = a_choice;
		c.tprobs = a_tp;
		if (c.tprobs.empty())
			for (const auto& [key, id] : g_enc.targets)
				if (g_enc.vs[a_victor].cand.contains(id)) c.tprobs[key] = 1.0f;
		return RollTarget(a_victor, c);
	}

	Pick Roll(std::uint32_t a_victor, const VictorChoice& a_c)
	{
		auto& st = g_enc.vs[a_victor];
		Pick p;
		auto* va = RE::TESForm::LookupByID<RE::Actor>(a_victor);
		const float guardMult = va && va->IsGuard() ? 0.3f : 1.0f;   // S363 E5: guards, reduced likelihoods
		// S363 R4 (tests 6-10: every answer was threaten 0.98, sex 0.00 - a 0 can never roll): a floor for every allowed
		// outcome, and the victor's arousal (the sla_Arousal faction rank OSL / SLA keep, 0-100) raising the scene share
		const float floorP = std::clamp(Setting("outcome.floor") / 100.0f, 0.0f, 0.5f);
		float arousalMult = 1.0f;
		if (Setting("outcome.arousal") >= 0.5f && va) {
			auto* dh = RE::TESDataHandler::GetSingleton();
			if (auto* fa = dh ? dh->LookupForm<RE::TESFaction>(0x03FC36, "SexLabAroused.esm") : nullptr)
				if (const auto rank = va->GetFactionRank(fa, false); rank >= 0) arousalMult = 1.0f + std::min(rank, 100) / 100.0f;
		}
		p.target = st.forced ? st.forced : RollTarget(a_victor, a_c);   // S451: a target picked first stays
		++g_targetTaken[p.target];
		// S381 (a tester: with the weights off every victor threatened; user: "harden the settings ... both in AI driven
		// pick mode, and mechanical, user set probability mode"): two modes, and in both the levels decide.
		//  The AI decides (encounter.weighted on): the AI's share of each outcome, lifted to the floor (the "least chance"
		//   setting, and never under 15% / 30% for an outcome set to Often / Very often), times the level's weight.
		//  Off: the levels alone (Rarely 1 : Sometimes 3 : Often 6 : Very often 10); the AI's numbers are not used.
		// An AI answer without numbers falls back to the levels. Never the AI's bare first pick.
		const bool weighted = Setting("encounter.weighted") >= 0.5f;
		const bool ai = weighted && !a_c.probs.empty();
		std::string why;
		if (g_testQuiet && !a_c.top.empty()) {   // the Downed test's fixed answers
			p.action = a_c.top;
			why = "test (quiet): the fixed answer";
		} else {
			std::vector<std::pair<std::string, float>> w;
			float sum = 0.0f;
			std::string refused;
			for (const auto& k : st.offered) {
				if (!PairOk(k, a_victor, p.target)) {   // S451: who with whom
					refused += k + " ";
					continue;
				}
				const bool help = k == "help_up";
				const int lvl = help ? 4 : Level(std::format("out.{}", k).c_str());
				float x = 0.0f;
				if (ai) {
					const auto it = a_c.probs.find(k);
					const float raw = it != a_c.probs.end() ? it->second : 0.0f;
					const float pr = (help || k == "leave") ? raw : std::max({ raw, floorP, kLevelFloor[lvl] });   // S363 R4; U3: not "leave"
					x = pr * (help ? 3.0f : kLevelMult[lvl]);   // S352: Help Up x3 (D-A45)
				} else {
					x = help ? kLevelShare[4] * 3.0f : kLevelShare[lvl];
				}
				if (k == "sex") x *= arousalMult;
				if (k == "tie") x *= kTieWeight;   // S432
				if (!help && k != "leave") x *= guardMult;   // S363 E5
				w.emplace_back(k, x);
				sum += x;
			}
			if (!refused.empty())
				SKSE::log::info("{} PAIR {:08X} -> {:08X}: not allowed [{}] (S451).", kTag, a_victor, p.target, refused);
			if (sum <= 0.0f) {
				p.action = g_enc.friendly ? "help_up" : "leave";
				why = "nothing is allowed";
			} else {
				for (const auto& [k, x] : w) why += std::format("{} {:.0f}% ", k, x / sum * 100.0f);
				float r = std::uniform_real_distribution<float>(0.0f, sum)(g_rng);
				for (const auto& [k, x] : w) {
					p.action = k;
					if ((r -= x) <= 0.0f) break;
				}
			}
			why = std::format("{}: {}", ai ? "the AI x the levels" : weighted ? "the levels alone (the AI gave no numbers)" : "the levels alone", why);
		}
		if (g_enc.friendly && p.action == "execute") {   // S352 (D-A45): the hard blacklist
			SKSE::log::info("{} COMPANION {:08X} answered execute - never for a companion on the player -> help_up.", kTag, a_victor);
			p.action = "help_up";
		}
		if (g_enc.friendly && p.action == "leave") p.action = "help_up";
		{   // S371 (spec 7.1): sell is only ever the player; enslave only ever a downed companion still free
			auto* tgt = RE::TESForm::LookupByID<RE::Actor>(p.target);
			if (p.action == "sell" && !(tgt && tgt->IsPlayerRef())) {
				for (const auto& [key, id] : g_enc.targets)
					if (auto* ta = RE::TESForm::LookupByID<RE::Actor>(id); ta && ta->IsPlayerRef()) p.target = id;
				SKSE::log::info("{} ENCOUNTER roll {:08X}: sell re-targeted to the player (S371).", kTag, a_victor);
			} else if (p.action == "enslave" && (!tgt || !IsCompanion(tgt) || tgt->IsPlayerRef())) {
				std::uint32_t pick = 0;
				for (const auto& [key, id] : g_enc.targets) {
					auto* ta = RE::TESForm::LookupByID<RE::Actor>(id);
					if (ta && !ta->IsPlayerRef() && IsCompanion(ta) && !ta->IsDead() && g_api->GetPhase(id) == DeDDowned::Phase::Downed) {
						pick = id;
						break;
					}
				}
				if (pick) {
					p.target = pick;
					SKSE::log::info("{} ENCOUNTER roll {:08X}: enslave re-targeted to {:08X} (S371).", kTag, a_victor, pick);
				} else {
					p.action = "threaten";
					SKSE::log::info("{} ENCOUNTER roll {:08X}: enslave with no downed companion -> threaten (S371).", kTag, a_victor);
				}
			}
		}
		if (IsEscalation(p.action) && g_enc.blocked.contains(PairKey(a_victor, p.target))) {   // S363 S1
			SKSE::log::info("{} ENCOUNTER roll {:08X}: {} lost the struggle with {:08X} -> threaten instead (S1).", kTag, a_victor, p.action, p.target);
			p.action = "threaten";
		}
		if (!PairOk(p.action, a_victor, p.target)) {   // S451: the backstop (a fixed answer, a re-target, a fallback)
			const std::string was = p.action;
			p.action = (Level("out.threaten") > 0 && PairOk("threaten", a_victor, p.target)) ? "threaten" : g_enc.friendly ? "help_up" : "leave";
			SKSE::log::info("{} PAIR {:08X} -> {:08X}: {} not allowed -> {} (S451).", kTag, a_victor, p.target, was, p.action);
		}
		// S381: a victor who only walks away may threaten first (the old threat turn; two an encounter at most)
		if (p.action == "leave" && !g_enc.friendly && !g_testQuiet && g_threatTurns < 2 && Setting("speak.threaten") >= 0.5f && PairOk("threaten", a_victor, p.target) &&
			std::uniform_real_distribution<float>(0.0f, 1.0f)(g_rng) < kOpenChance[Level("out.threaten")]) {
			p.action = "threaten";
			++g_threatTurns;
			SKSE::log::info("{} ENCOUNTER roll {:08X}: walks away, but threatens first (Threaten first: {}) (AE9).", kTag, a_victor,
				kLevelName[Level("out.threaten")]);
		}
		std::string robWhy = "not asked";
		if (st.robAsked && !st.robbed.contains(p.target) && PairOk("rob", a_victor, p.target) && (a_c.robP >= 0.0f || !g_testQuiet)) {   // S451: rob
			const int rl = Level("out.rob");
			float pr = 0.0f;
			if (g_testQuiet) {
				pr = std::max(a_c.robP, 0.0f);
			} else if (ai && a_c.robP >= 0.0f) {   // the AI's number x the level, with a least chance at Often / Very often
				const float m = kLevelMult[rl];
				pr = (a_c.robP * m) / (a_c.robP * m + (1.0f - a_c.robP) + 1.0e-6f);
				pr = std::max(pr, rl >= 4 ? 0.6f : rl == 3 ? 0.3f : 0.0f);
			} else {   // S381: the level alone
				pr = kRobChance[rl];
			}
			p.rob = std::uniform_real_distribution<float>(0.0f, 1.0f)(g_rng) < pr;
			robWhy = std::format("{:.2f} -> {:.2f} -> {}", a_c.robP, pr, p.rob ? "yes" : "no");
		}
		SKSE::log::info("{} ENCOUNTER roll {:08X}: [{}] (floor {:.2f}, arousal x{:.2f}) -> {} on {:08X}; rob {}.", kTag, a_victor, why, floorP,
			arousalMult, p.action, p.target, robWhy);
		return p;
	}

	// S363 E5 (user: guards interact, never rob, then arrest instead of the fade): the player is stood up at 30% and the
	// guard's crime faction sends them to jail (vanilla Faction.SendPlayerToJail).
	bool ArrestPlayer(RE::PlayerCharacter* a_pc, RE::Actor* a_guard)
	{
		auto* crime = a_guard ? a_guard->GetCrimeFaction() : nullptr;
		if (!crime) return false;
		auto* av = a_pc->AsActorValueOwner();
		const float max = av->GetPermanentActorValue(RE::ActorValue::kHealth);
		const float cur = av->GetActorValue(RE::ActorValue::kHealth);
		if (cur < max * 0.3f) av->RestoreActorValue(RE::ActorValue::kHealth, max * 0.3f - cur);
		g_afterGuardUntil = Now() + 12.0f;
		g_api->Recover(a_pc->GetFormID(), true);
		const auto fid = crime->GetFormID();
		SKSE::GetTaskInterface()->AddTask([fid]() {
			auto* f = RE::TESForm::LookupByID<RE::TESFaction>(fid);
			auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
			auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
			const auto handle = (f && policy) ? policy->GetHandleForObject(static_cast<RE::VMTypeID>(RE::TESFaction::FORMTYPE), f) : 0;
			if (!handle) return;
			RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
			auto* args = RE::MakeFunctionArguments(true, true);
			vm->DispatchMethodCall2(handle, "Faction", "SendPlayerToJail", args, cb);
			delete args;
		});
		SKSE::log::info("{} ARREST: {} hands you over to {} - jail instead of the fade (E5).", kTag, Name(a_guard), crime->GetFullName());
		return true;
	}

	void ClearInterrupt(const char* a_why);   // below (S374 AA6)

	void EndEncounter(const char* a_why)
	{
		g_bound = BoundStretch{};   // S444
		if (!g_sales.empty()) SKSE::log::info("{} SALE off: {} promised sale(s) - the encounter ends ({}) (S444b).", kTag, g_sales.size(), a_why);
		g_sales.clear();            // S444b
		auto* pc = RE::PlayerCharacter::GetSingleton();
		const bool playerDown = pc && !pc->IsDead() && g_api->GetPhase(pc->GetFormID()) == DeDDowned::Phase::Downed;
		if (!playerDown) HistEnd(pc && pc->IsDead() ? "You died." : "You got back up before they were done with you.");   // S377 (drafts, register 106)
		else if (g_enc.friendly) HistEnd("Your side won the fight, and a companion helped you up.");
		if (playerDown && g_enc.friendly) {   // S352 (spec 15): a companion helps the player up, no fade
			auto* h = RE::TESForm::LookupByID<RE::Actor>(g_enc.helper ? g_enc.helper : (g_enc.victors.empty() ? 0 : g_enc.victors.front()));
			g_api->ScenePacifyEnd(pc->GetFormID());
			HelpPlayerUp(pc, h, "after a won fight");
			g_enc.held.clear();
		} else if (playerDown) {   // S348: before the holds end (no early stand-up)
			RE::Actor* guard = nullptr;   // S363 E5
			for (const auto v : g_enc.victors)
				if (auto* a = RE::TESForm::LookupByID<RE::Actor>(v); a && !a->IsDead() && a->IsGuard()) {
					guard = a;
					break;
				}
			const bool arrested = guard && ArrestPlayer(pc, guard);
			if (!arrested) StartAfter(!g_enc.turns.empty(), g_enc.victors);
			HistEnd(arrested ? "A guard took you in." : "The victors were done with you; you came round later.");   // S377 (drafts, register 106)
		}
		// S363 N5: J3 (victors made non-violent at the end) is retired - N4 takes them away, and a thief is an enemy again
		// S363 K1 (user: companions stay down until the victors are done and the fade starts; nobody stands up and acts
		// normally next to the victors): with the player's "after" running, the downed companions keep their scene hold
		// and their down; FinishAfter stands them up beside the player while the screen is black.
		std::vector<std::uint32_t> keep;
		if (playerDown && !g_enc.friendly && AfterActive()) {   // S363 T2: the linger counts too
			for (const auto& [key, id] : g_enc.targets) {
				auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
				if (!a || a == pc || a->IsDead() || !IsCompanion(a) || g_api->GetPhase(id) != DeDDowned::Phase::Downed) continue;
				if (std::find(g_enc.held.begin(), g_enc.held.end(), id) == g_enc.held.end()) continue;
				keep.push_back(id);
				g_after.held.push_back(id);
				SKSE::log::info("{} HOLD-TO-AFTER {}: stays down until the fade (K1).", kTag, Name(a));
			}
		}
		const auto kept = [&keep](std::uint32_t id) { return std::find(keep.begin(), keep.end(), id) != keep.end(); };
		if (pc) SendModEvent("DeD_EncounterLock", pc, "end");   // S518: Baka drops the whole lock
		ClearRoster();   // S374: the roster ends with the encounter; what stays down for the fade stays locked
		if (AfterActive()) {
			if (pc) SetRole(pc->GetFormID(), "party");
			for (const auto id : keep) SetRole(id, "party");
		}
		g_ownRecover = true;
		for (const auto id : g_enc.held)
			if (!kept(id)) g_api->ScenePacifyEnd(id);
		for (const auto& [key, id] : g_enc.targets) {
			auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
			if (a && a != pc && !a->IsDead() && !kept(id) && g_api->GetPhase(id) != DeDDowned::Phase::None) g_api->Recover(id, true);
		}
		g_ownRecover = false;
		SKSE::log::info("{} ENCOUNTER-END ({}): {} turn(s), {} held released, {}{}.", kTag, a_why,
			g_enc.turns.size(), g_enc.held.size() - keep.size(),
			keep.empty() ? std::string("the downed companions are up") : std::format("{} companion(s) stay down until the fade", keep.size()),
			playerDown ? ", the player's \"after\" runs" : "");
		if (!AfterActive() && !g_robLog.empty()) {   // S363 V1b: no fade will report this robbery
			g_robLate = Now() + 3.0f;
			SKSE::log::info("{} ROBBERY kept: {} record(s), no fade this time - reported once you are up and out of combat (V1b).", kTag, g_robLog.size());
		}
		ClearInterrupt(a_why);   // S374 AA6: every exit of the encounter
		g_turnWaiting = false;   // S376 AB5
		g_encounter = false;
		g_enc.stage = Encounter::Stage::Idle;
		g_enc.victors.clear();
		g_enc.targets.clear();
		g_enc.held.clear();
		g_enc.turns.clear();
		g_enc.vs.clear();
		g_enc.running = false;
		g_enc.friendly = false;
		g_enc.helper = 0;
		g_enc.beasts.clear();       // S515
		g_enc.beastTried.clear();
		{
			std::lock_guard lk(g_mx);
			g_enc.choices.clear();
		}
	}

	float TurnLength(const std::string& a_act)
	{
		if (a_act == "rob") return 12.0f;
		if (a_act == "strip" || a_act == "execute" || a_act == "tie") return 15.0f;
		if (a_act == "tattoo" || a_act == "makeup") return 25.0f;
		return 20.0f;   // threaten
	}

	// S381: the most turns all victors together take in one encounter (0 = no limit); never a companions' encounter
	int TurnCap()
	{
		if (g_enc.friendly || Setting("encounter.limitturns") < 0.5f) return 0;
		return std::max(1, static_cast<int>(Setting("encounter.totalturns") + 0.5f));
	}

	void StartTurn()
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		const float radius = Setting("encounter.radius");
		while (g_enc.turn < g_enc.turns.size()) {
			if (const int cap = TurnCap(); cap > 0 && g_turnsStarted >= cap + g_bound.granted && !g_enc.turns[g_enc.turn].due) {   // S381; S444: + the bound stretch; S444b: not a due sale
				SKSE::log::info("{} ENCOUNTER: the encounter's {} turn(s) are used up - {} planned turn(s) dropped, the victors are done "
								"(Most turns in an encounter, S381).", kTag, cap, g_enc.turns.size() - g_enc.turn);
				g_enc.turn = g_enc.turns.size();
				for (auto& [v, vst] : g_enc.vs) vst.finished = true;
				break;
			}
			// S391 (a tester's log 20:08:16: "sell" was turn 1 of 5 - Simple Slavery took the player away with four turns
			// still planned): a sell or enslave turn hands someone to another mod, so it waits until every other turn is
			// played and no victor's "keep going" answer is outstanding
			if (const auto& a0 = g_enc.turns[g_enc.turn].action; (a0 == "sell" || a0 == "enslave") && !g_enc.turns[g_enc.turn].due && Level("out.tie") == 0) {   // S444b: only a direct sale
				std::size_t later = g_enc.turn + 1;
				while (later < g_enc.turns.size() && (g_enc.turns[later].action == "sell" || g_enc.turns[later].action == "enslave")) ++later;
				if (later < g_enc.turns.size()) {
					SKSE::log::info("{} ENCOUNTER turn {}: {} waits - every other turn comes first (S391).", kTag, g_enc.turn + 1, a0);
					std::rotate(g_enc.turns.begin() + static_cast<std::ptrdiff_t>(g_enc.turn), g_enc.turns.begin() + static_cast<std::ptrdiff_t>(g_enc.turn) + 1, g_enc.turns.end());
					continue;
				}
				if (AnyPending()) {
					static std::size_t loggedTurn = static_cast<std::size_t>(-1);
					if (loggedTurn != g_enc.turn) {
						loggedTurn = g_enc.turn;
						SKSE::log::info("{} ENCOUNTER turn {}: {} waits for the victors' \"keep going\" answers (S391).", kTag, g_enc.turn + 1, a0);
					}
					g_turnWaiting = true;
					return;
				}
			}
			auto& t = g_enc.turns[g_enc.turn];
			auto* target = RE::TESForm::LookupByID<RE::Actor>(t.target);
			if (t.action == "tie") {   // S432: several victors may have picked it; the second grab is its own case
				auto* tv = t.victors.empty() ? nullptr : RE::TESForm::LookupByID<RE::Actor>(t.victors.front());
				const bool again = g_tie.regrabBy && !t.victors.empty() && t.victors.front() == g_tie.regrabBy && t.target == 0x14 && Level("out.tie") > 0;
				if ((!again && !TieAllowed(tv, target)) || ChildNear(player)) {
					SKSE::log::info("{} ENCOUNTER turn {}: no tying now (bound already, not allowed, or a child is near) -> threaten (S432).", kTag, g_enc.turn + 1);
					t.action = "threaten";
				}
			}
			if ((t.action == "sell" || t.action == "enslave") && !t.due && Level("out.tie") > 0) {   // S444b: tie first, say it, the timer
				auto* sv = t.victors.empty() ? nullptr : RE::TESForm::LookupByID<RE::Actor>(t.victors.front());
				const bool promised = std::any_of(g_sales.begin(), g_sales.end(), [&](const Sale& x) { return x.target == t.target; });
				const bool bound = TiedByDeD(t.target);
				if (promised || !sv || !target) {
					SKSE::log::info("{} ENCOUNTER turn {}: {} - {} is promised to a sale already -> threaten (S444b).", kTag, g_enc.turn + 1, t.action, Name(target));
					t.action = "threaten";
				} else if (!bound && (!TieAllowed(sv, target) || ChildNear(player))) {
					SKSE::log::info("{} ENCOUNTER turn {}: {} - {} cannot be tied now -> threaten (S444b).", kTag, g_enc.turn + 1, t.action, Name(target));
					t.action = "threaten";
				} else {
					g_sales.push_back({ sv->GetFormID(), t.target, t.action, false, 0.0f, Now() });
					SKSE::log::info("{} SALE promised: {} means to {} {} - {} first, then {:.0f} min (S444b).", kTag, Name(sv), t.action, Name(target),
						bound ? "bound already" : "ties them", std::clamp(Setting("tie.sellwait"), 1.0f, 10.0f));
					if (bound) {   // nothing to tie: the intent is said and the turn is done
						const std::string vn = NameOf(sv), tn = NameOf(target);
						Beat("speak.tie", "ded_downed_beat", t.action == "sell" ? std::format("{} looks over the bound {} and makes it plain they will be sold at a slave auction.", vn, tn) :
							std::format("{} looks over the bound {} and makes it plain they will be taken away as a slave.", vn, tn), sv, target, "a sale promised");   // draft (register 135)
						++g_enc.turn;
						continue;
					}
					t.sale = t.action;
					t.action = "tie";
				}
			}
			std::vector<RE::Actor*> ok;
			for (const auto v : t.victors) {
				auto* a = RE::TESForm::LookupByID<RE::Actor>(v);
				// S363 J2 (test 4: both turns skipped - the victor kept re-entering combat with the downed player): a victor
				// whose combat target is down / pacified (or who has none) is free for its turn
				bool free = a && !a->IsInCombat();
				if (a && !free) {
					const auto ct = a->GetActorRuntimeData().currentCombatTarget.get();
					free = !ct || g_api->IsPacified(ct->GetFormID());
				}
				if (a && !a->IsDead() && free && target && a->GetDistance(target) <= std::max(radius * 1.5f, 6000.0f)) ok.push_back(a);
			}
			// S432 (the gap found in S426): no child takes a turn or is the target of one, whatever the turn is
			if (target && target->IsChild()) {
				SKSE::log::info("{} ENCOUNTER turn {} refused: {} is a child (S432).", kTag, g_enc.turn + 1, Name(target));
				++g_enc.turn;
				continue;
			}
			std::erase_if(ok, [](RE::Actor* a) { return a->IsChild(); });
			if (IsEscalation(t.action) && !(t.action == "tie" && g_tie.regrabBy))   // S363 flow S1: a victor whose struggle this victim won takes no escalation on them
				std::erase_if(ok, [&](RE::Actor* a) {
					if (!g_enc.blocked.contains(PairKey(a->GetFormID(), t.target))) return false;
					SKSE::log::info("{} ENCOUNTER turn {}: {} lost the struggle with {} - no {} (S1).", kTag, g_enc.turn + 1, Name(a), Name(target), t.action);
					return true;
				});
			if (ok.empty() && target && !target->IsDead() && g_api->GetPhase(t.target) == DeDDowned::Phase::Downed) {
				bool busy = false;
				for (const auto v : t.victors)
					if (auto* a = RE::TESForm::LookupByID<RE::Actor>(v); a && !a->IsDead() && a->IsInCombat()) {
						const auto ct = a->GetActorRuntimeData().currentCombatTarget.get();
						if (ct && !g_api->IsPacified(ct->GetFormID())) busy = true;
					}
				static std::size_t waitTurn = static_cast<std::size_t>(-1);
				static float waitSince = 0.0f;
				if (busy) {   // S376 AB5 belt
					if (waitTurn != g_enc.turn) {
						waitTurn = g_enc.turn;
						waitSince = Now();
						SKSE::log::info("{} ENCOUNTER turn {}: its victors are still fighting - it waits (60 s at most) (AB5).", kTag, g_enc.turn + 1);
					}
					if (Now() - waitSince < 60.0f) {
						g_turnWaiting = true;
						return;
					}
				}
			}
			if (target)   // S451: who with whom, at the turn itself (a fallback act, a second grab, a sale)
				std::erase_if(ok, [&](RE::Actor* a) {
					if (PairOk(t.action, a->GetFormID(), t.target)) return false;
					SKSE::log::info("{} PAIR turn {}: {} may not {} {} - left out (S451).", kTag, g_enc.turn + 1, Name(a), t.action, Name(target));
					return true;
				});
			g_turnWaiting = false;
			if (!target || target->IsDead() || g_api->GetPhase(t.target) != DeDDowned::Phase::Downed || ok.empty()) {
				// S519 (the S518 kit run: a wolf's turn on the player was skipped and the line did not say why; the user: "The
				// second wolf ran away ... I think it ran off to attack something nearby"): name the failed condition per victor
				std::string why;
				if (!target) why = "the target is gone";
				else if (target->IsDead()) why = Name(target) + " is dead";
				else if (g_api->GetPhase(t.target) != DeDDowned::Phase::Downed) why = Name(target) + " is no longer down";
				else {
					for (const auto v : t.victors) {
						auto* a = RE::TESForm::LookupByID<RE::Actor>(v);
						if (!why.empty()) why += "; ";
						if (!a) { why += std::format("{:08X} is gone", v); continue; }
						const auto ct = a->IsInCombat() ? a->GetActorRuntimeData().currentCombatTarget.get() : RE::NiPointer<RE::Actor>();
						why += std::format("{}: {}, {:.0f} units from {} (limit {:.0f}), {}", Name(a), a->IsDead() ? "dead" : "alive",
							a->GetDistance(target), Name(target), std::max(radius * 1.5f, 6000.0f),
							ct ? std::format("fighting {}{}", Name(ct.get()), g_api->IsPacified(ct->GetFormID()) ? " (pacified)" : "") : (a->IsInCombat() ? "in combat, no target" : "not in combat"));
					}
					if (why.empty()) why = "no victors";
				}
				SKSE::log::info("{} ENCOUNTER turn {} skipped (target or victors gone): {} (S519).", kTag, g_enc.turn + 1, why);
				++g_enc.turn;
				continue;
			}
			g_enc.turnStart = Now();
			g_enc.sceneSeen = false;
			g_enc.curStruggle = false;   // S363 flow
			g_enc.endNow.clear();
			g_enc.outcomeDoneAt = 0.0f;  // S377 AC4
			g_enc.gloated = false;
			g_enc.beatWaits = false;
			g_enc.beatPrefix.clear();
			g_enc.running = true;
			for (auto* wa : ok) VictorWatchOff(wa->GetFormID(), "their turn starts");   // S389
			if (g_turnCounted != g_enc.turn) {   // S381; S388 B5: a turn an interruption stopped is counted once
				g_turnCounted = g_enc.turn;
				++g_turnsStarted;
			} else {
				SKSE::log::info("{} ENCOUNTER turn {} resumes - not counted again toward the encounter's turns (S388 B5).", kTag, g_enc.turn + 1);
			}
			const std::string tn = NameOf(target);
			if (t.robBy && t.action != "rob") {   // S377 AC4 (a): the robbery at the start of the robber's own turn, said in its line
				RE::Actor* rb = nullptr;
				for (auto* a : ok)
					if (a->GetFormID() == t.robBy) rb = a;
				auto* rt = RE::TESForm::LookupByID<RE::Actor>(t.robTarget);
				if (rb && rt && !rt->IsDead() && g_api->GetPhase(t.robTarget) == DeDDowned::Phase::Downed) {
					auto& rst = g_enc.vs[rb->GetFormID()];
					rst.robbed.insert(t.robTarget);
					rst.doneLines.push_back("robbed " + NameOf(rt));
					g_enc.beatPrefix = Rob(rb, rt);
					SKSE::log::info("{} ENCOUNTER turn {}: the robbery comes first, in the same turn (AC4).", kTag, g_enc.turn + 1);
				}
				t.robBy = 0;   // done: an interrupted turn that resumes does not rob again
			}
			// S381 (user: "Threaten: Perhaps an opening line for another act"): the threat opens the act - one line, said
			// with the act's own (as the robbery is); "Threaten first" sets how often
			const bool robbedFirst = !g_enc.beatPrefix.empty();
			bool opened = false;
			if (!t.beast && t.action != "threaten" && t.action != "rob" && !g_enc.friendly && !g_testQuiet && Setting("speak.threaten") >= 0.5f &&   // S515
				PairOk("threaten", ok.front()->GetFormID(), t.target) &&   // S451
				std::uniform_real_distribution<float>(0.0f, 1.0f)(g_rng) < kOpenChance[Level("out.threaten")]) {
				const std::string op = std::format("{} stands over the beaten {}, threatening and taunting them first.", NameOf(ok.front()), tn);
				g_enc.beatPrefix = g_enc.beatPrefix.empty() ? op : g_enc.beatPrefix + " " + op;
				opened = true;
				SKSE::log::info("{} ENCOUNTER turn {}: {} opens with a threat (Threaten first: {}) (AE9).", kTag, g_enc.turn + 1, Name(ok.front()),
					kLevelName[Level("out.threaten")]);
			}
			const auto threatOnly = [&]() {   // the act's own line is off or absent: the threat is still said
				if (opened) Beat("speak.threaten", "ded_downed_threat", g_enc.beatPrefix, ok.front(), target, "the threat that opens the turn");
			};
			const auto said = [](const std::string& a_line) { return g_enc.beatPrefix.empty() ? a_line : g_enc.beatPrefix + " " + a_line; };
			for (auto* a : ok) {
				auto& st = g_enc.vs[a->GetFormID()];
				if (t.action == "rob") {
					st.robbed.insert(t.target);
					st.doneLines.push_back("robbed " + tn);
				} else {
					++st.turns;
					st.doneLines.push_back(t.action == "sex" ? "taken " + tn + " sexually" : t.action + " (" + tn + ")");
				}
			}
			SKSE::log::info("{} ENCOUNTER turn {} / {}: {} victor(s) -> {} on {}{}.", kTag, g_enc.turn + 1, g_enc.turns.size(),
				ok.size(), t.action, Name(target), target == player ? " (the player)" : "");
			if (t.action == "sex") {
				// S363 flow (user rulings R1-R3): the first scene on a victim this encounter goes through exactly one Baka
				// struggle + chokedown (R3), the victim playing the struggle when it is the player (R2); without Baka
				// straight to the scene (R1); later turns straight to scenes, other victors joining.
				g_enc.curStruggle = BakaPresent() && !g_enc.struggled.contains(t.target) && !TiedByDeD(t.target);   // not yet subdued: a struggle first; S432: bound hands do not struggle
				g_enc.curVictor = ok.front()->GetFormID();   // S1: the struggling victor
				for (auto* a : ok) SendModEvent("DeD_DownedVictorJoin", a, "");
				// S378 (user: "influence how likely it is for defeated characters to win struggles (not the player)"): a third
				// field, the victim's chance to break free (struggle.npcwin, default 15%); Baka uses it for anyone but the player
				const float npcWin = std::clamp(Setting("struggle.npcwin"), 0.0f, 100.0f);
				// S395 (user: "Speed up scenes"): a fourth field, the scene pace (encounter.scenepace)
				// S396 (user: "My only hesitation is making it apply to the player's scenes ... it could also be annoying if they want
				// maximum control over their scenes"): a scene the player is in keeps its own pace unless the player opts in
				const bool playerIn = target->IsPlayerRef() || std::any_of(ok.begin(), ok.end(), [](RE::Actor* a) { return a->IsPlayerRef(); });
				const bool paceOk = !playerIn || Setting("encounter.scenepaceplayer") >= 0.5f;
				const float pace = paceOk ? std::clamp(Setting("encounter.scenepace"), 1.0f, 4.0f) : 1.0f;
				if (!paceOk && Setting("encounter.scenepace") > 1.01f)
					SKSE::log::info("{} SCENE-PACE: you are in this scene - your own pace (Quicker scenes with you in them: off) (S396).", kTag);
				SendModEvent("DeD_DownedVictorTurn", target, std::format("{}|{}|{:.0f}|{:.1f}{}", g_enc.curStruggle ? "struggle" : "sex", ok.size(), npcWin, pace,
					t.beast ? "|creature" : ""));   // S515: "|creature" = Baka plays a creature's turn
				if (t.beast)
					SKSE::log::info("{} CREATURE-TURN {} -> {}: {} (S515).", kTag, Name(ok.front()), Name(target),
						g_enc.curStruggle ? "its struggle first, when it has one, then a scene" : "straight to a scene");
				if (pace > 1.01f) SKSE::log::info("{} SCENE-PACE x{:.1f} asked for this turn's scene (encounter.scenepace, S395).", kTag, pace);
				if (g_enc.curStruggle && !target->IsPlayerRef())
					SKSE::log::info("{} STRUGGLE odds: {} breaks free at {:.0f}% (struggle.npcwin, S378).", kTag, Name(target), npcWin);
				if (t.beast) {   // S515: a creature says nothing
				} else if (g_enc.curStruggle) {   // S363 V2 (test 13: the struggle had no dialogue); draft (register 99); S374 AA7: a beat
					if (!Beat("speak.struggle", "ded_downed_struggle", said(std::format("{} grabs the beaten {} to force them down, and {} fights back.", NameOf(ok.front()), tn, tn)),
							ok.front(), target, "the struggle starts, V2"))
						threatOnly();
				} else if (robbedFirst) {   // S377 AC4 (a): the robbery is still said
					if (!Beat("speak.rob", "ded_downed_robbed", g_enc.beatPrefix, ok.front(), target, "the robbery before the scene")) threatOnly();
				} else {
					threatOnly();   // S381
				}
				SKSE::log::info("{} ENCOUNTER turn: {} (flow).", kTag,
					g_enc.curStruggle ? "the struggle and chokedown first, then the scene" : "straight to the scene");
			} else if (t.action == "rob") {   // S374 AA7: the pack's own beat only (no second line)
				const auto line = Rob(ok.front(), target);
				if (!Beat("speak.rob", "ded_downed_robbed", line, ok.front(), target, "a victor's turn")) Narrate("ded_downed_robbed", line, nullptr, target);
			} else if (t.action == "threaten") {
				Beat("speak.threaten", "ded_downed_threat", said(std::format("{} stands over the beaten {}, threatening, taunting and humiliating them.",
					NameOf(ok.front()), tn)), ok.front(), target, "a victor's turn");
				HistAct(std::format("{} threatened {}", NameOf(ok.front()), HistWho(target)));   // S377 (draft, register 106)
			} else {   // S351: Baka's outcomes (strip, tattoo, makeup, execute; S371 sell, enslave)
				SendModEvent("DeD_DownedVictorJoin", ok.front(), "");
				SendModEvent("DeD_DownedVictorAct", target, t.action);
				{   // S377 the defeat history (drafts, register 106); tattoo / makeup: once Baka says what it applied
					const std::string vn = NameOf(ok.front()), hv = HistWho(target);
					if (t.action == "strip") HistAct(std::format("{} stripped {}", vn, hv));
					else if (t.action == "tie") g_tieGiven.insert(t.target);   // S432: the line comes once it is done
					else if (t.action == "execute") HistAct(std::format("{} executed {}", vn, hv));
					else if (t.action == "sell") HistAct(std::format("{} hauled {} off to be sold as a slave", vn, hv));
					else if (t.action == "enslave") HistAct(std::format("{} took {} away as a slave", vn, hv));
				}
				if (t.action == "enslave") {   // S371: Follower Slavery owns them from here - out of the encounter
					for (const auto& kv : g_enc.targets)   // S456: kept, in case the buyer refuses (R-SA3)
						if (kv.second == t.target) g_saleOut[t.target] = kv.first;
					std::erase_if(g_enc.targets, [&](const auto& kv) { return kv.second == t.target; });
					if (std::erase(g_enc.held, t.target)) g_api->ScenePacifyEnd(t.target);   // their scene hold ends with ours
					SKSE::log::info("{} ENCOUNTER: {} taken as a slave - removed from the encounter (S371).", kTag, Name(target));
				} else if (t.action == "sell") {
					SKSE::log::info("{} ENCOUNTER: {} sold into slavery - Baka hands them to Simple Slavery (S371).", kTag, Name(target));
				}
			}
			// S363 U1 (test 12: the bandit robbed the player and said nothing - custom events only reach the history): the
			// victor speaks to the victim. Draft lines (register 97).
			if (t.action != "sex" && t.action != "rob" && t.action != "threaten") {   // S363 V3; S374 AA7: one beat each
				const std::string vn = NameOf(ok.front());
				const std::string line =
					t.action == "rob"      ? std::format("{} pockets what they took from the beaten {} and gloats over them.", vn, tn) :
					t.action == "threaten" ? std::format("{} speaks down to the beaten {}.", vn, tn) :
					t.action == "strip"    ? std::format("{} strips the beaten {} and mocks them.", vn, tn) :
					t.action == "tattoo"   ? std::format("{} marks the beaten {} with ink and mocks them.", vn, tn) :
					t.action == "makeup"   ? std::format("{} paints the beaten {}'s face and mocks them.", vn, tn) :
					t.action == "execute"  ? std::format("{} stands over the beaten {} to finish them.", vn, tn) :
					t.action == "tie" && t.sale == "sell"    ? std::format("{} binds the beaten {} hand and foot and makes it plain they will be sold at a slave auction.", vn, tn) :   // S444b draft (register 135)
					t.action == "tie" && t.sale == "enslave" ? std::format("{} binds the beaten {} hand and foot and makes it plain they will be taken away as a slave.", vn, tn) :   // S444b draft
					t.action == "tie"      ? std::format("{} binds the beaten {} hand and foot and mocks them.", vn, tn) :   // S432 draft
					t.action == "sell"     ? std::format("{} sizes up the beaten {} like goods for the slave market.", vn, tn) :   // S371 draft
					t.action == "enslave"  ? std::format("{} binds the beaten {} to take them away as a slave.", vn, tn) :         // S371 draft
											 std::format("{} stands over the beaten {}.", vn, tn);
				if ((t.action == "tattoo" || t.action == "makeup") && ModuleUp("slavetats")) {
					g_enc.beatWaits = true;   // S377 AC4: said once the doer reports what it applied (10 s at most); S457 L7: the SlaveTats host
				} else if (!Beat(("speak." + t.action).c_str(), "ded_downed_beat", said(line), ok.front(), target, "a victor's turn")) {
					threatOnly();   // S381
				}
			}
			return;
		}
	}

	// keep-going (D-A68): ask a victor again after their outcome turn
	void AskAgain(std::uint32_t a_victor)
	{
		auto& st = g_enc.vs[a_victor];
		auto* a = RE::TESForm::LookupByID<RE::Actor>(a_victor);
		const int cap = static_cast<int>(Setting("encounter.maxturns"));
		if (st.finished || st.pending) return;
		const int total = TurnCap();   // S381
		const bool usedUp = total > 0 && g_turnsStarted + static_cast<int>(g_enc.turns.size() - std::min(g_enc.turn + 1, g_enc.turns.size())) >= total;
		if (!a || a->IsDead() || a->IsInCombat() || st.turns >= cap || usedUp) {
			st.finished = true;
			SKSE::log::info("{} ENCOUNTER {:08X} is done ({}).", kTag, a_victor,
				st.turns >= cap ? "most turns reached" : usedUp ? "the encounter's turns are used up" : "gone or fighting");
			return;
		}
		st.pending = true;
		st.askedAt = Now();
		SKSE::log::info("{} ENCOUNTER {:08X} asked again (turn {} of at most {}).", kTag, a_victor, st.turns + 1, cap);
		AskVictor(a_victor, VictorCtx(a_victor, true));
	}

	std::vector<RE::Actor*> TieVictorsNear(RE::PlayerCharacter* a_pc, float a_max);   // below (S432)

	// S444: one of a victor's extra turns while you lie bound - asked like "keep going", past both turn limits
	bool BoundAsk(std::uint32_t a_victor)
	{
		const auto it = g_bound.asks.find(a_victor);
		if (it == g_bound.asks.end() || it->second <= 0) return false;
		auto& st = g_enc.vs[a_victor];
		auto* a = RE::TESForm::LookupByID<RE::Actor>(a_victor);
		if (!a || a->IsDead() || a->IsInCombat() || st.pending) {
			if (!st.pending) it->second = 0;
			return false;
		}
		--it->second;
		st.finished = false;
		st.pending = true;
		st.askedAt = Now();
		SKSE::log::info("{} BOUND {} asked for an extra turn ({} more after this) (S444).", kTag, Name(a), it->second);
		AskVictor(a_victor, VictorCtx(a_victor, true));
		return true;
	}

	// S444 (user: "make the victor able to use and degrade you and your companions while you're tied (maybe everyone gets an
	// additional turn with a max of 6 and a min of 3 to do regular defeat actions)"): the planned turns are over and you
	// are still bound - every victor near gets an extra turn, 3 in all at least (round the victors again), 6 at most
	bool BoundStart(RE::PlayerCharacter* a_pc)
	{
		g_bound.started = true;
		const auto avail = TieVictorsNear(a_pc, std::max(Setting("encounter.radius") * 1.5f, 3000.0f));
		if (avail.empty()) {
			SKSE::log::info("{} BOUND: no victor near and free for extra turns (S444).", kTag);
			return false;
		}
		const int n = std::clamp(static_cast<int>(avail.size()), 3, 6);
		g_bound.granted = n;
		for (int i = 0; i < n; ++i) ++g_bound.asks[avail[static_cast<std::size_t>(i) % avail.size()]->GetFormID()];
		SKSE::log::info("{} BOUND: you are bound and their turns are done - {} extra turn(s) for {} victor(s) (S444).", kTag, n, std::min<std::size_t>(avail.size(), 6));
		bool any = false;
		for (const auto& [v, c] : std::unordered_map<std::uint32_t, int>(g_bound.asks)) any = BoundAsk(v) || any;
		return any;
	}

	// S444b: the promised sales - bound -> the clock runs (game running); loose -> off; time up and no turn running -> the
	// sale is the next turn
	bool SaleTieAhead(const Sale& a_s)
	{
		for (std::size_t i = g_enc.turn; i < g_enc.turns.size(); ++i)
			if (g_enc.turns[i].action == "tie" && g_enc.turns[i].sale == a_s.action && g_enc.turns[i].target == a_s.target) return true;
		return false;
	}

	void SaleTick()
	{
		auto* ui = RE::UI::GetSingleton();
		const float dt = Now() - g_saleLast;
		g_saleLast = Now();
		const bool run = dt > 0.0f && dt < 1.0f && !(ui && ui->GameIsPaused());
		const float need = std::clamp(Setting("tie.sellwait"), 1.0f, 10.0f) * 60.0f;
		for (auto it = g_sales.begin(); it != g_sales.end();) {
			auto* tg = RE::TESForm::LookupByID<RE::Actor>(it->target);
			auto* sv = RE::TESForm::LookupByID<RE::Actor>(it->victor);
			const char* off = nullptr;
			if (!tg || tg->IsDead() || g_api->GetPhase(it->target) != DeDDowned::Phase::Downed) off = "the person is gone or up";
			else if (!sv || sv->IsDead()) off = "the seller is dead";
			const bool bound = tg && TiedByDeD(it->target);
			if (!off && !it->tied) {
				if (bound) {
					it->tied = true;
					SKSE::log::info("{} SALE clock: {} is bound for {} - {:.0f} s to get loose (S444b).", kTag, Name(tg), it->action, need);
					if (tg->IsPlayerRef()) PapyrusNotify(std::format("{} means to sell you. Get loose before they take you.", NameOf(sv)).c_str());   // draft (register 135)
				} else if (!SaleTieAhead(*it) && !(g_enc.running && g_enc.turn < g_enc.turns.size() && g_enc.turns[g_enc.turn].sale == it->action &&
				                                   g_enc.turns[g_enc.turn].target == it->target)) {
					off = "the tying did not happen";
				}
			} else if (!off && !bound) {
				off = "they got loose";
			}
			if (off) {
				SKSE::log::info("{} SALE off: {} of {} - {} (S444b).", kTag, it->action, tg ? Name(tg) : std::string("?"), off);
				it = g_sales.erase(it);
				continue;
			}
			if (it->tied && run) it->waited += dt;
			if (it->tied && it->waited >= need && !g_enc.running) {
				EncTurn st{ { it->victor }, it->target, it->action };
				st.due = true;
				g_enc.turns.insert(g_enc.turns.begin() + static_cast<std::ptrdiff_t>(std::min(g_enc.turn, g_enc.turns.size())), st);
				SKSE::log::info("{} SALE due: {} {} now, {:.0f} s after the tying (S444b).", kTag, it->action, Name(tg), it->waited);
				it = g_sales.erase(it);
				continue;
			}
			++it;
		}
	}

	void QueuePick(std::uint32_t a_victor, const Pick& a_p, std::vector<EncTurn>& a_rob, std::vector<EncTurn>& a_other,
		std::unordered_map<std::uint32_t, std::vector<std::uint32_t>>* a_sexBy)
	{
		if (a_p.rob) a_rob.push_back({ { a_victor }, a_p.target, "rob" });
		if (a_p.action == "help_up") {   // S352: a companion helps the player up (at the encounter's end)
			g_enc.vs[a_victor].finished = true;
			if (!g_enc.helper) g_enc.helper = a_victor;
			SKSE::log::info("{} COMPANION-RESCUE choice=help_up ({:08X}).", kTag, a_victor);
		} else if (a_p.action == "leave") {
			g_enc.vs[a_victor].finished = true;
			{   // S374 26.4: the walk-away is said - they are done and leave the victim in the dirt (draft, register 104)
				auto* va = RE::TESForm::LookupByID<RE::Actor>(a_victor);
				auto* ta = RE::TESForm::LookupByID<RE::Actor>(a_p.target);
				if (va && ta && !g_enc.friendly) HistAct(std::format("{} walked away and left {} in the dirt", NameOf(va), HistWho(ta)));   // S377
				if (va && ta && !g_enc.friendly)
					Beat("speak.leave", "ded_downed_leave", std::format("{} is done with the beaten {} and walks away, leaving them in the dirt.", NameOf(va), NameOf(ta)),
						va, ta, "a victor walks away");
			}
		} else if (a_p.action == "sex" && a_sexBy) {
			(*a_sexBy)[a_p.target].push_back(a_victor);
		} else {
			a_other.push_back({ { a_victor }, a_p.target, a_p.action });
		}
	}

	// S377 AC4 (a) (your fight: two 12 s robbery turns, the second line never spoken, then a 25 s makeup turn): a robbery
	// joins the robber's next turn (it runs first, its line said with that turn's); a robber with no turn of their own
	// (walked away) keeps a turn of its own
	void FoldRobs(std::size_t a_from)
	{
		for (std::size_t i = a_from; i < g_enc.turns.size();) {
			auto& r = g_enc.turns[i];
			if (r.action != "rob" || r.victors.empty()) {
				++i;
				continue;
			}
			const auto robber = r.victors.front();
			const auto robbed = r.target;
			bool folded = false;
			for (std::size_t j = a_from; j < g_enc.turns.size(); ++j) {
				auto& t = g_enc.turns[j];
				if (j == i || t.action == "rob" || t.robBy) continue;
				if (std::find(t.victors.begin(), t.victors.end(), robber) == t.victors.end()) continue;
				t.robBy = robber;
				t.robTarget = robbed;
				folded = true;
				break;
			}
			if (folded) {
				SKSE::log::info("{} ENCOUNTER plan: {:08X}'s robbery joins their own turn (AC4).", kTag, robber);
				g_enc.turns.erase(g_enc.turns.begin() + static_cast<std::ptrdiff_t>(i));
			} else {
				++i;
			}
		}
	}

	// S515: the victim for a creature's turn - drawn from the downed targets by the "Creatures pick you" weight (the player)
	// and 1 (a companion), a victim other creatures already have counting less; never a pair offered before or one whose
	// struggle the victim won. 0 = nobody left for this creature.
	std::uint32_t BeastTarget(std::uint32_t a_beast, std::unordered_map<std::uint32_t, int>& a_picks)
	{
		std::vector<std::pair<std::uint32_t, float>> pool;
		for (const auto& [key, id] : g_enc.targets) {
			auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
			if (!a || a->IsDead() || a->IsChild() || g_api->GetPhase(id) != DeDDowned::Phase::Downed) continue;
			if (g_enc.beastTried.contains(PairKey(a_beast, id)) || g_enc.blocked.contains(PairKey(a_beast, id))) continue;
			float w = a->IsPlayerRef() ? kLevelMult[Level("creature.player")] : 1.0f;
			w /= static_cast<float>(1 + a_picks[id]);
			if (w > 0.0f) pool.emplace_back(id, w);
		}
		float sum = 0.0f;
		for (const auto& [id, w] : pool) sum += w;
		if (pool.empty() || sum <= 0.0f) return 0;
		float r = std::uniform_real_distribution<float>(0.0f, sum)(g_rng);
		std::uint32_t pick = pool.back().first;
		for (const auto& [id, w] : pool)
			if ((r -= w) <= 0.0f) {
				pick = id;
				break;
			}
		g_enc.beastTried.insert(PairKey(a_beast, pick));
		++a_picks[pick];
		return pick;
	}

	void PlanTurns()
	{
		std::unordered_map<std::uint32_t, VictorChoice> choices;
		{
			std::lock_guard lk(g_mx);
			choices = g_enc.choices;
		}
		const int maxPartners = static_cast<int>(Setting("encounter.maxpartners"));
		const int groupChance = static_cast<int>(Setting("encounter.groupchance"));
		std::unordered_map<std::uint32_t, std::vector<std::uint32_t>> sexBy;
		std::vector<EncTurn> robs, other;
		for (const auto v : g_enc.victors) {
			const auto it = choices.find(v);
			if (it == choices.end() || !it->second.done) {
				SKSE::log::info("{} ENCOUNTER {:08X}: no answer in time -> leave.", kTag, v);
				g_enc.vs[v].finished = true;
				continue;
			}
			QueuePick(v, Roll(v, it->second), robs, other, &sexBy);
		}
		g_enc.turns.clear();
		g_enc.turns.insert(g_enc.turns.end(), robs.begin(), robs.end());   // robbery first, then what they do
		g_enc.turns.insert(g_enc.turns.end(), other.begin(), other.end());
		for (auto& [target, vs] : sexBy) {
			std::size_t i = 0;
			if (vs.size() >= 2 && maxPartners >= 3) {
				const int roll = std::uniform_int_distribution<int>(0, 99)(g_rng);
				const bool group = roll < groupChance;
				SKSE::log::info("{} ENCOUNTER group roll for {:08X}: {} want them, chance {} roll {} -> {}.", kTag, target,
					vs.size(), groupChance, roll, group ? "group scene" : "turns");
				if (group) {
					EncTurn t{ {}, target, "sex" };
					for (; i < vs.size() && static_cast<int>(t.victors.size()) < maxPartners - 1; ++i) t.victors.push_back(vs[i]);
					g_enc.turns.push_back(t);
				}
			}
			for (; i < vs.size(); ++i) g_enc.turns.push_back({ { vs[i] }, target, "sex" });
		}
		{   // S515: every creature victor gets one turn - its struggle, then a scene (Baka); after the humans' turns
			std::unordered_map<std::uint32_t, int> picks;
			for (const auto b : g_enc.beasts) {
				auto* ba = RE::TESForm::LookupByID<RE::Actor>(b);
				const auto tg = ba && !ba->IsDead() ? BeastTarget(b, picks) : 0;
				if (!tg) {
					SKSE::log::info("{} ENCOUNTER plan: {} has nobody to take (S515).", kTag, Name(ba));
					continue;
				}
				EncTurn bt{ { b }, tg, "sex" };
				bt.beast = true;
				g_enc.turns.push_back(bt);
				SKSE::log::info("{} ENCOUNTER plan: {} -> {} (a creature's turn, S515).", kTag, Name(ba), Name(RE::TESForm::LookupByID<RE::Actor>(tg)));
			}
		}
		FoldRobs(0);   // S377 AC4 (a)
		// S388 A3: the plan runs robberies, then the other acts, then the scenes, and the limit cut from the end - so the
		// scenes were what a limit always dropped. With more planned turns than the limit, the ones kept are drawn by lot
		// (they keep their planned order; a robbery folded into its robber's turn stays with that turn).
		if (const int cap = TurnCap(); cap > 0 && static_cast<int>(g_enc.turns.size()) > cap) {
			std::vector<std::size_t> idx;
			for (std::size_t i = 0; i < g_enc.turns.size(); ++i) idx.push_back(i);
			std::shuffle(idx.begin(), idx.end(), g_rng);
			idx.resize(static_cast<std::size_t>(cap));
			std::sort(idx.begin(), idx.end());
			std::vector<EncTurn> kept;
			std::string acts;
			for (const auto i : idx) {
				acts += (acts.empty() ? "" : ", ") + g_enc.turns[i].action;
				kept.push_back(g_enc.turns[i]);
			}
			SKSE::log::info("{} ENCOUNTER plan: {} turn(s) planned, the limit is {} - kept by lot: {} (S388 A3).", kTag, g_enc.turns.size(), cap, acts);
			g_enc.turns = std::move(kept);
		}
		g_enc.stage = Encounter::Stage::Running;
		g_enc.turn = 0;
		g_bound = BoundStretch{};   // S444
		g_sales.clear();            // S444b
		g_turnsStarted = 0;   // S381
		g_turnCounted = static_cast<std::size_t>(-1);   // S388 B5
		SKSE::log::info("{} ENCOUNTER plan: {} turn(s){}{}.", kTag, g_enc.turns.size(),
			Setting("encounter.keepgoing") >= 0.5f ? std::format(", keep going on (at most {} per victor)", static_cast<int>(Setting("encounter.maxturns"))) : std::string(),
			TurnCap() > 0 ? std::format(", at most {} in this encounter", TurnCap()) : std::string(", no limit on the encounter's turns"));
		StartTurn();
	}

	// keep-going answers that came back: their next turns go to the end of the queue
	void TakeAgainAnswers()
	{
		for (auto& [v, st] : g_enc.vs) {
			if (!st.pending) continue;
			VictorChoice c;
			{
				std::lock_guard lk(g_mx);
				if (const auto it = g_enc.choices.find(v); it != g_enc.choices.end() && it->second.done) c = it->second;
			}
			if (!c.done) {
				if (Now() - st.askedAt > 25.0f) {
					st.pending = false;
					st.finished = true;
					SKSE::log::info("{} ENCOUNTER {:08X}: no answer in time -> done.", kTag, v);
				}
				continue;
			}
			st.pending = false;
			std::vector<EncTurn> robs, other;
			QueuePick(v, Roll(v, c), robs, other, nullptr);
			if (st.finished) SKSE::log::info("{} ENCOUNTER {:08X} has had enough.", kTag, v);
			const auto from = g_enc.turns.size();
			g_enc.turns.insert(g_enc.turns.end(), robs.begin(), robs.end());
			g_enc.turns.insert(g_enc.turns.end(), other.begin(), other.end());
			FoldRobs(from);   // S377 AC4 (a)
		}
	}

	bool AnyPending()
	{
		for (const auto& [v, st] : g_enc.vs) if (st.pending) return true;
		return false;
	}

	bool InTheFight(RE::Actor* a, RE::PlayerCharacter* a_pc, float a_radius);   // below (S363 G4)
	bool OnRoster(RE::Actor* a, RE::PlayerCharacter* a_pc, float a_radius);     // below (S381 AE1)

	// ---- S363 O3 (user: a creature gets its chance at the downed party before the fade - the Acheron bridge's Baka lane;
	// even chances per party member by default, a setting for the player's share): DeDDowned queues the picked victim
	// in Baka's SNBaka.CreaturePounceQueue (StorageUtil) and sends SNBaka_TryCreatureOnDowned. Baka's own switches,
	// nearby creature and chance roll decide. With creatures only (E8), the fade runs 30 s after the last creature
	// scene ends, or 30 s after the fight is over if nothing acts (D-O4; S458: 30 s, counted only while nobody fights).
	struct CreatureWait
	{
		bool  on = false;
		bool  saw = false;
		float started = 0.0f, lastSend = 0.0f, lastScene = 0.0f;
		int   sends = 0;
		float quiet = 0.0f;         // S458: seconds counted with nobody near still fighting
		float lastTick = 0.0f;      // S458
		bool  fightOn = false;      // S458: the last state logged
	} g_creature;

	void PlayerHoldTick();   // below (S363 O1)

	bool BakaPresent()
	{
		auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		return vm && vm->TypeIsValid("SkyrimNet_BakaIntegration");
	}

	struct SendTryCreature : RE::BSScript::IStackCallbackFunctor
	{
		void operator()(RE::BSScript::Variable) override
		{
			SKSE::GetTaskInterface()->AddTask([]() { SendModEvent("SNBaka_TryCreatureOnDowned", nullptr, "ded"); });
		}
		void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&) override {}
	};

	void CreatureChance(const char* a_why)
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!pc) return;
		if (!BakaPresent()) {
			SKSE::log::info("{} CREATURE-CHANCE skipped ({}): Baka is not installed (O3).", kTag, a_why);
			return;
		}
		std::vector<std::pair<RE::Actor*, float>> pool;
		if (g_api->GetPhase(pc->GetFormID()) == DeDDowned::Phase::Downed) pool.emplace_back(pc, kLevelMult[Level("creature.player")]);
		std::vector<std::uint32_t> ids;
		{
			std::lock_guard lk(g_mx);
			ids.assign(g_posed.begin(), g_posed.end());
		}
		for (const auto id : ids)
			if (auto* a = RE::TESForm::LookupByID<RE::Actor>(id); a && !a->IsDead() && IsCompanion(a) && g_api->GetPhase(id) == DeDDowned::Phase::Downed)
				pool.emplace_back(a, 1.0f);
		float sum = 0.0f;
		for (const auto& [a, w] : pool) sum += w;
		if (sum <= 0.0f) return;
		float r = std::uniform_real_distribution<float>(0.0f, sum)(g_rng);
		RE::Actor* pick = pool.back().first;
		for (const auto& [a, w] : pool)
			if ((r -= w) <= 0.0f) {
				pick = a;
				break;
			}
		auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		if (!vm) return;
		RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb{ new SendTryCreature() };
		RE::TESForm* holder = pc;
		RE::TESForm* victim = pick;
		auto* args = RE::MakeFunctionArguments(std::move(holder), RE::BSFixedString("SNBaka.CreaturePounceQueue"), std::move(victim), false);
		const bool ok = vm->DispatchStaticCall("StorageUtil", "FormListAdd", args, cb);
		delete args;
		SKSE::log::info("{} CREATURE-CHANCE {} queued for Baka ({}; {} downed, player weight {:.1f}){} (O3).", kTag, Name(pick), a_why, pool.size(),
			pool.front().first == pc ? pool.front().second : 0.0f, ok ? "" : " - the StorageUtil call FAILED");
	}

	// ---- S385 (user: "I'd like for creatures to be able to start escalations/scenes on downed NPCs outside the player's
	// party"): a humanoid outside the party whom a creature brought down gets the same Baka creature chance the party
	// gets - queued in SNBaka.CreaturePounceQueue, three tries (4 s, 14 s, 24 s after the down). Baka's own switches,
	// its nearby-creature search and its rolls decide; DeD only offers.
	bool PartyEnemy(std::uint32_t a_id);   // below (S386)
	struct NpcCreature
	{
		std::uint32_t victim = 0;
		float started = 0.0f, lastSend = 0.0f;
		int   sends = 0;
	};
	std::vector<NpcCreature> g_npcCreature;

	void NpcCreatureEnlist(RE::Actor* a_victim, RE::Actor* a_creature)
	{
		if (!a_victim || Setting("creature.npc") < 0.5f || !BakaPresent()) return;
		const auto id = a_victim->GetFormID();
		for (const auto& e : g_npcCreature) if (e.victim == id) return;
		if (g_npcCreature.size() >= 4) {
			SKSE::log::info("{} CREATURE-NPC {}: not offered - four are waiting already (S385).", kTag, Name(a_victim));
			return;
		}
		g_npcCreature.push_back({ id, Now(), Now() - 100.0f, 0 });
		SKSE::log::info("{} CREATURE-NPC {}: brought down by {} - Baka's creature chance will be offered (creature.npc, S385).", kTag,
			Name(a_victim), Name(a_creature));
	}

	void NpcCreatureTick()
	{
		if (g_npcCreature.empty()) return;
		auto* pc = RE::PlayerCharacter::GetSingleton();
		auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		for (auto it = g_npcCreature.begin(); it != g_npcCreature.end();) {
			auto* v = RE::TESForm::LookupByID<RE::Actor>(it->victim);
			const char* done = nullptr;
			if (!v || v->IsDead()) done = "gone";
			else if (g_api->GetPhase(it->victim) != DeDDowned::Phase::Downed) done = "no longer down";
			else if (InScene(v)) done = "a scene started";
			else if (it->sends >= 3 && Now() - it->lastSend >= 10.0f) done = "three offers made";
			if (done) {
				SKSE::log::info("{} CREATURE-NPC {}: done ({}) (S385).", kTag, v ? Name(v) : std::string("?"), done);
				it = g_npcCreature.erase(it);
				continue;
			}
			if (pc && vm && it->sends < 3 && Now() - it->started >= 4.0f && Now() - it->lastSend >= 10.0f) {
				// S386: Baka may pick one of the party's own creatures for this victim only when DeD says so
				const bool petOk = Setting("creature.pets") >= 0.5f && PartyEnemy(it->victim);
				if (petOk) {
					RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> none;
					RE::TESForm* h2 = pc;
					RE::TESForm* v2 = v;
					auto* a2 = RE::MakeFunctionArguments(std::move(h2), RE::BSFixedString("SNBaka.CreaturePetOK"), std::move(v2), false);
					vm->DispatchStaticCall("StorageUtil", "FormListAdd", a2, none);
					delete a2;
				}
				RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb{ new SendTryCreature() };
				RE::TESForm* holder = pc;
				RE::TESForm* victim = v;
				auto* args = RE::MakeFunctionArguments(std::move(holder), RE::BSFixedString("SNBaka.CreaturePounceQueue"), std::move(victim), false);
				const bool ok = vm->DispatchStaticCall("StorageUtil", "FormListAdd", args, cb);
				delete args;
				it->lastSend = Now();
				++it->sends;
				SKSE::log::info("{} CREATURE-NPC {}: offer {} of 3 queued for Baka{} (S385).", kTag, Name(v), it->sends, ok ? "" : " - the StorageUtil call FAILED");
			}
			++it;
		}
	}

	// ---- S386: (1) a captivity mod's stand-down (dhlp-Suspend) that never gets its dhlp-Resume no longer leaves the
	// player's killing blows uncaught for good: it ends after 30 minutes, and at every load. (2) Other defeat mods that
	// catch the same killing blow are named once per session.
	void HygieneTick()
	{
		{   // S397: the player goes down by another defeat mod - say why DeD Defeat stays out of it (once in 10 minutes)
			static float warnedAt = -1000.0f;
			static bool  wasDown = false;
			auto* pc = RE::PlayerCharacter::GetSingleton();
			const bool downNow = pc && !pc->IsDead() && pc->AsActorState() && pc->AsActorState()->IsBleedingOut() && !g_rawHold;
			if (downNow && !wasDown && !OtherDefeatMods().empty() && Now() - warnedAt > 600.0f) {
				warnedAt = Now();
				auto text = std::format("DeD Defeat is standing aside.\n\n{} is also installed. Two defeat mods catch the same blows and break each "
					"other's scenes, so DeD Defeat catches none while it is.\n\nTo use DeD Defeat, disable {}. If it is already switched off in its own menu, "
					"you can override this safety lock in DeD Defeat's settings (Downed instead of killed, \"Override: ignore\"). Never override it "
					"while the other mod is active.", OtherDefeatMods(), OtherDefeatMods());   // draft (register 124; S448b register 137)
				if (g_saSampleOn) text = "DeD Defeat is standing aside.\n\n" + StandAsideHow();   // S456 A3.3 draft (register 142)
				RE::DebugMessageBox(text.c_str());
				SKSE::log::warn("{} STAND-ASIDE: you went down by another defeat mod ({}) - the warning shown (S397).", kTag, OtherDefeatMods());
			}
			wasDown = downNow;
		}
		{   // S388 B1: a Baka down from the creature mid-fight option arrives through the API, past the cap in the
			// killing-blow decision. DeD publishes "the cap is reached" (state.npcfull); Baka's hit sink reads it.
			static float nextCap = 0.0f;
			if (g_api && Now() >= nextCap) {
				nextCap = Now() + 2.0f;
				int held = 0;
				{
					std::lock_guard lk(g_mx);
					for (const auto& [did, at] : g_downAt)
						if (did != 0x14 && g_api->GetPhase(did) == DeDDowned::Phase::Downed)
							if (auto* d = RE::TESForm::LookupByID<RE::Actor>(did); d && !d->IsDead() && !IsCompanion(d)) ++held;
				}
				const bool full = held >= static_cast<int>(Setting("cap.npc") + 0.5f);
				if (full != (g_api->GetSetting("state.npcfull", 0.0f) >= 0.5f)) {
					g_api->SetSetting("state.npcfull", full ? 1.0f : 0.0f);
					SKSE::log::info("{} CAP {}: {} other(s) lie downed - creatures {} start a mid-fight grapple on others (state.npcfull, S388 B1).",
						kTag, full ? "reached" : "free again", held, full ? "do not" : "may");
				}
			}
		}
		if (g_dhlpSince > 0.0f && Now() - g_dhlpSince > 1800.0f) {
			g_dhlpSince = 0.0f;
			if (g_api && g_api->GetSetting("state.dhlp", 0.0f) >= 0.5f) {
				g_api->SetSetting("state.dhlp", 0.0f);
				SKSE::log::info("{} STAND-DOWN ended by DeD: 30 minutes with no dhlp-Resume - the player's killing blows are caught again (S386).", kTag);
			}
		}
		if (g_noticeAt > 0.0f && Now() >= g_noticeAt) {
			g_noticeAt = 0.0f;
			static bool told = false;
			const std::string names = OtherDefeatMods();   // S448: overridden mods left out
			if (!names.empty()) {
				SKSE::log::warn("{} NOTICE: other defeat mods are active ({}). They catch the same killing blows as DeD Downed; "
								"run one defeat system at a time (S386).", kTag, names);
				if (g_saSampleOn && g_moduleOn) {   // S456 A3.3: once per game load (draft, register 142)
					PapyrusNotify("DeD Defeat is off while Slave Auction: Defeat is on. See the DeD Defeat page.");
					SKSE::log::info("{} STAND-ASIDE notice shown: Slave Auction: Defeat is on (S456).", kTag);
				} else if (!told) {   // draft (register 116)
					told = true;
					PapyrusNotify(std::format("DeD Defeat: {} is also installed, so DeD Defeat is locked off. Override only if {} is switched off.", names, names).c_str());   // S448b draft (register 137)
				}
			}
		}
	}

	// S458 (user: "the timer should only be counting if all combatants have stopped fighting (you and all your companions are
	// down, and any 3rd party NPCs are fled or down)"): someone near (6000 units) still fights someone near who is up
	bool FightGoesOn(RE::PlayerCharacter* a_pc)
	{
		bool on = false;
		if (auto* pl = RE::ProcessLists::GetSingleton()) {
			pl->ForEachHighActor([&](RE::Actor* a) {
				if (!a || a == a_pc || a->IsDead() || !a->IsInCombat()) return RE::BSContainer::ForEachResult::kContinue;
				if (g_api->GetPhase(a->GetFormID()) != DeDDowned::Phase::None || a->GetDistance(a_pc) > 6000.0f) return RE::BSContainer::ForEachResult::kContinue;
				const auto ct = a->GetActorRuntimeData().currentCombatTarget.get();
				if (!ct || ct->IsDead() || ct.get() == a_pc || ct->GetDistance(a_pc) > 6000.0f) return RE::BSContainer::ForEachResult::kContinue;   // fled = far
				if (g_api->GetPhase(ct->GetFormID()) != DeDDowned::Phase::None || g_api->IsPacified(ct->GetFormID())) return RE::BSContainer::ForEachResult::kContinue;
				on = true;
				return RE::BSContainer::ForEachResult::kStop;
			});
		}
		return on;
	}

	void StartCreatureWait()
	{
		g_creature = CreatureWait{};
		g_creature.on = true;
		g_creature.started = Now();
		g_creature.lastSend = Now() - 100.0f;
		g_creature.lastTick = Now();
		SKSE::log::info("{} CREATURE-WAIT: creatures only - a chance every 5 s until a scene starts; the fade 30 s after the fight is over or the last scene ends (E8, S458).", kTag);
	}

	void CreatureTick()
	{
		if (!g_creature.on) return;
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!pc || g_api->GetPhase(pc->GetFormID()) != DeDDowned::Phase::Downed) {
			g_creature.on = false;
			return;
		}
		bool scene = InScene(pc);
		{
			std::lock_guard lk(g_mx);
			for (const auto id : g_posed)
				if (auto* a = RE::TESForm::LookupByID<RE::Actor>(id); a && IsCompanion(a) && InScene(a)) scene = true;
		}
		const float now = Now();
		const float dt = std::clamp(now - g_creature.lastTick, 0.0f, 5.0f);
		g_creature.lastTick = now;
		if (scene) {
			g_creature.saw = true;
			g_creature.lastScene = now;
			g_creature.quiet = 0.0f;   // S458: a scene restarts the clock
			return;
		}
		// S458: the clock counts only while nobody near is still fighting someone who is up
		const bool fight = FightGoesOn(pc);
		if (fight != g_creature.fightOn) {
			g_creature.fightOn = fight;
			SKSE::log::info("{} CREATURE-WAIT: {} (S458).", kTag, fight ? "the fight goes on near you - the 30 s clock waits" : "nobody near is fighting - the 30 s clock runs");
		}
		if (!fight) g_creature.quiet += dt;
		// S458: a strong push - a creature chance every 5 s until a scene starts (was three, 10 s apart)
		if (!g_creature.saw && now - g_creature.started >= 4.0f && now - g_creature.lastSend >= 5.0f) {
			CreatureChance(g_creature.sends == 0 ? "E8: creatures only" : "E8: again (S458)");
			g_creature.lastSend = now;
			++g_creature.sends;
		}
		const bool cap = now - g_creature.started >= 180.0f && now - g_creature.lastScene >= 30.0f;   // S458 safety: a fight that never ends
		if (g_creature.quiet >= 30.0f || cap) {
			g_creature.on = false;
			SKSE::log::info("{} AFTER (creatures only){}: the fade ({}; {} chance(s) offered; E8 / D-O4, S458).", kTag,
				g_creature.saw ? " after their scenes" : " - nothing acted", cap && g_creature.quiet < 30.0f ? "the 180 s cap" : "30 s with nobody fighting",
				g_creature.sends);
			StartAfter(g_creature.saw, {});
		}
	}

	// S506 (the user: "I'd like companions to either crawl closer, or to be moved closer when the whole party is defeated.
	// Ideally everyone is inside the bandit circle so that the player can see what's happening"): once, at the encounter's
	// start, each downed companion lying more than 300 units off is set down 160 units from the player, behind and to the
	// sides (spaced, never in front of the camera), and laid back in the bleedout pose. Same space only; a scene or an
	// animated turn is never interrupted. The victors' rings follow their targets, so one circle forms around the party.
	// S511 (the [REV-284] + S509 test: Saadia and Sigrid lay past the encounter radius, so they were not gathered at the
	// start, and when they joined later they were left where they lay): one companion laid down near the player, used at
	// the start (every target) and when a companion joins a running encounter
	void GatherOne(RE::Actor* c, RE::PlayerCharacter* a_player, int slot, const char* a_when);

	void GatherParty(RE::PlayerCharacter* a_player)
	{
		int n = 0;
		for (const auto& [key, id] : g_enc.targets) {
			auto* c = RE::TESForm::LookupByID<RE::Actor>(id);
			if (!c || c->IsPlayerRef() || c->IsDead() || !c->Is3DLoaded()) continue;
			GatherOne(c, a_player, n++, "at the start");
		}
	}

	void GatherOne(RE::Actor* c, RE::PlayerCharacter* a_player, int slot, const char* a_when)
	{
		{
			const auto id = c->GetFormID();
			const float d = c->GetDistance(a_player);
			const bool same = c->GetParentCell() == a_player->GetParentCell() || (c->GetWorldspace() && c->GetWorldspace() == a_player->GetWorldspace());
			// S517 (the user: the party was moved into the victors' ring but ended up on top of each other): every spot keeps
			// kPartyGap from you and from every other downed member of the party (where they lie now, the ones already set
			// down included); one already close but crowded is moved too
			constexpr float kPartyGap = 150.0f;
			std::vector<RE::NiPoint3> taken{ a_player->GetPosition() };
			for (const auto& [k2, other] : g_enc.targets)
				if (auto* o = RE::TESForm::LookupByID<RE::Actor>(other); o && other != id && !o->IsPlayerRef() && !o->IsDead() && o->Is3DLoaded())
					taken.push_back(o->GetPosition());
			const auto gapAt = [&](const RE::NiPoint3& p) {
				float g = 1.0e9f;
				for (const auto& q : taken) g = std::min(g, std::hypot(p.x - q.x, p.y - q.y));
				return g;
			};
			const float gapNow = gapAt(c->GetPosition());
			const bool crowded = gapNow < kPartyGap;
			if ((d <= 300.0f && !crowded) || !same || InScene(c) || TurnAnimates(id)) {
				SKSE::log::info("{} GATHER {} ({}): stays where they lie ({:.0f} units off{}) (S506 / S511 / S517).", kTag, Name(c), a_when, d,
					!same ? ", another space" : (d <= 300.0f ? std::format(", already close, {:.0f} units from the nearest of the party", gapNow) : std::string(", a scene has them")));
				return;
			}
			// spots: behind-left, behind-right, then wider round each side, on two rings inside the victors' (380); the first
			// that keeps the gap, else the roomiest one
			static constexpr float kAng[] = { 2.3f, -2.3f, 1.6f, -1.6f, 2.9f, -2.9f, 1.0f, -1.0f, 3.14159f };
			static constexpr float kRing[] = { 210.0f, 280.0f };
			RE::NiPoint3 at{};
			float ang = 0.0f, best = -1.0f, ring = 0.0f;
			for (const float r : kRing) {
				for (int i = 0; i < 9; ++i) {
					const float a = a_player->GetAngleZ() + kAng[(slot + i) % 9];
					RE::NiPoint3 p = a_player->GetPosition();
					p.x += r * std::sin(a);
					p.y += r * std::cos(a);
					const float g = gapAt(p);
					if (g > best) {
						best = g;
						at = p;
						ang = a;
						ring = r;
					}
					if (g >= kPartyGap) break;
				}
				if (best >= kPartyGap) break;
			}
			at.z = a_player->GetPosition().z + 10.0f;
			c->SetPosition(at, true);
			c->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, ang + 3.14159f });   // facing the player
			if (auto it = g_anchor.find(id); it != g_anchor.end()) it->second = at;   // the AC2 hold keeps the new spot
			if (auto it = g_downPos.find(id); it != g_downPos.end()) it->second.first = at;   // DOWN-WATCH counts from here
			PlayBleedout(c, true);
			SKSE::log::info("{} GATHER {} ({}): was {:.0f} units off{} -> laid down {:.0f} units from you, {:.0f} from the nearest of the party (slot {}), inside the victors' circle (S506 / S511 / S517).",
				kTag, Name(c), a_when, d, crowded ? std::format(" ({:.0f} from the nearest of the party)", gapNow) : std::string(), ring, best, slot);
		}
	}

	constexpr float kGatherReach = 1500.0f;   // S511: a downed companion this far past the encounter radius is still gathered

	void StartEncounter(RE::PlayerCharacter* a_player)
	{
		const float radius = Setting("encounter.radius");
		std::vector<std::pair<float, RE::Actor*>> victors;
		std::vector<RE::Actor*> companions;
		std::vector<std::pair<float, RE::Actor*>> beasts;   // S515: the creatures, nearest first
		int creatures = 0;   // S363 O3
		if (auto* pl = RE::ProcessLists::GetSingleton()) {
			pl->ForEachHighActor([&](RE::Actor* a) {
				if (!a || a == a_player || a->IsDead()) return RE::BSContainer::ForEachResult::kContinue;
				if (a->IsChild()) return RE::BSContainer::ForEachResult::kContinue;   // S432: never a victor, never a target
				if (DomHandsOff(a)) return RE::BSContainer::ForEachResult::kContinue;   // S436 B3: DOM's people take no part
				if (SAHandsOff(a)) return RE::BSContainer::ForEachResult::kContinue;    // S456 A3.1 / A3.2: nor the auction's
				const float d = a->GetDistance(a_player);
				if (IsCompanion(a)) {
					if (d <= radius) companions.push_back(a);
					else if (d <= radius + kGatherReach && g_api->GetPhase(a->GetFormID()) == DeDDowned::Phase::Downed) {   // S511
						companions.push_back(a);
						SKSE::log::info("{} ENCOUNTER: {} lies {:.0f} units off (past the {:.0f}-unit radius, within {:.0f}) - a target, gathered (S511).",
							kTag, Name(a), d, radius, radius + kGatherReach);
					}
				} else if (IsHumanoid(a) && (InTheFight(a, a_player, radius) || OnRoster(a, a_player, radius))) {   // S363 G4; S381 AE1: the roster
					victors.emplace_back(d, a);
				} else if (!IsHumanoid(a) && !a->IsCommandedActor() && (InTheFight(a, a_player, radius) || OnRoster(a, a_player, radius))) {   // S363 O3: creatures
					++creatures;
					beasts.emplace_back(d, a);   // S515
				}
				return RE::BSContainer::ForEachResult::kContinue;
			});
		}
		g_partyLeaveWhy.clear();
		// S381 E12 relaxed (user: "As long as the quest character is not moved, changed, or killed during the DeD downed
		// encounter, there is not much reason to exclude them"): a quest-held or essential winner takes turns like anyone;
		// it is never moved (E4: the party leaves instead) and never takes a slave (VictorCtx)
		for (const auto& v : victors)
			if (const auto q = QuestHeldBy(v.second); !q.empty() || v.second->IsEssential())
				SKSE::log::info("{} ENCOUNTER: {} is {} - takes turns, is never moved (E12 relaxed, S381).", kTag, Name(v.second),
					q.empty() ? std::string("essential") : std::format("held by the quest {}", q));
		const bool beastTurns = creatures > 0 && BakaPresent();   // S515: creatures take turns as victors (Baka plays them)
		if (victors.empty() && !beastTurns) {
			if (creatures > 0) {   // E8 (S515: only without Baka - nothing could act)
				StartCreatureWait();
				return;
			}
			static float lastLog = -100.0f;
			if (Now() - lastLog > 30.0f) {
				lastLog = Now();
				SKSE::log::info("{} ENCOUNTER: no victor within {:.0f} units - DeD looks again every 3 s (AE3).", kTag, radius);
			}
			return;
		}
		std::sort(victors.begin(), victors.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
		if (!beastTurns) beasts.clear();   // S515 (E7's creature chance retired: creatures take turns)
		std::sort(beasts.begin(), beasts.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
		if (const auto most = static_cast<std::size_t>(std::clamp(Setting("encounter.maxvictors") + 0.5f, 1.0f, 12.0f)); beasts.size() > most) {
			SKSE::log::info("{} ENCOUNTER: {} creatures could take part - the nearest {} do (Most victors in an encounter, S515).", kTag, beasts.size(), most);
			beasts.resize(most);
		}
		if (!beasts.empty())
			SKSE::log::info("{} ENCOUNTER: {} creature(s) take turns as victors - each its struggle (when it has one), then a scene; "
							"the encounter's rules hold, no 30 s fade (S515).", kTag, beasts.size());
		if (const auto most = static_cast<std::size_t>(std::clamp(Setting("encounter.maxvictors") + 0.5f, 1.0f, 12.0f)); victors.size() > most) {   // S390 (was 6)
			SKSE::log::info("{} ENCOUNTER: {} could take part - the nearest {} do (Most victors in an encounter, S390).", kTag, victors.size(), most);
			victors.resize(most);
		}
		g_encounter = true;
		g_robLog.clear();   // S363 K3
		g_enc.struggled.clear();   // S363 flow (R3): every encounter gets its own struggle
		FellowHelpReset("a new encounter");   // S405
		g_enc.blocked.clear();     // S363 S1
		g_tieGiven.clear();        // S432
		if (!g_tie.on) g_tie = TieState{};
		g_tie.waiting = false;
		g_enc.stage = Encounter::Stage::Deciding;
		g_enc.targets.clear();
		g_enc.targets.emplace_back("t0", a_player->GetFormID());
		for (auto* c : companions)
			if (g_api->GetPhase(c->GetFormID()) == DeDDowned::Phase::Downed)
				g_enc.targets.emplace_back(std::format("t{}", g_enc.targets.size()), c->GetFormID());
		g_enc.held.push_back(a_player->GetFormID());
		for (auto* c : companions) g_enc.held.push_back(c->GetFormID());
		GatherParty(a_player);   // S506
		for (const auto id : g_enc.held) g_api->ScenePacifyBegin(id);
		{   // S374 AA1 v2 / 27.3: the roster - every victor; the party = the player + every companion held, and every
			// companion downed anywhere in the loaded area
			ClearRoster();
			g_redowns = 0;
			g_threatTurns = 0;       // S381
			g_targetTaken.clear();   // S374 AA11
			std::string names;
			for (const auto& [d, v] : victors) SetRole(v->GetFormID(), "victor");
			for (const auto& [d, b] : beasts) SetRole(b->GetFormID(), "victor");   // S515
			std::vector<std::uint32_t> party(g_enc.held.begin(), g_enc.held.end());
			if (auto* pl = RE::ProcessLists::GetSingleton())
				pl->ForEachHighActor([&](RE::Actor* a) {
					if (a && IsCompanion(a) && !a->IsDead() && g_api->GetPhase(a->GetFormID()) == DeDDowned::Phase::Downed &&
						std::find(party.begin(), party.end(), a->GetFormID()) == party.end())
						party.push_back(a->GetFormID());
					return RE::BSContainer::ForEachResult::kContinue;
				});
			for (const auto id : party) {
				SetRole(id, "party");
				auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
				names += (names.empty() ? "" : ", ") + Name(a);
			}
			SKSE::log::info("{} HOLD-LOCK on: {} ({}); {} victor(s) on the roster (AA1).", kTag, names, party.size(), victors.size());
		}
		nlohmann::json targets = nlohmann::json::array();
		for (const auto& [key, id] : g_enc.targets) {
			auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
			const char* n = a ? a->GetDisplayFullName() : nullptr;
			targets.push_back({ { "key", key }, { "id", id }, { "name", (n && *n) ? n : "?" }, { "player", a == a_player } });
		}
		std::string location;
		if (auto* loc = a_player->GetCurrentLocation(); loc && loc->GetName()) location = loc->GetName();
		{
			std::lock_guard lk(g_mx);
			g_enc.choices.clear();
		}
		g_enc.victors.clear();
		for (auto& [d, a] : victors) {
			a->StopCombat();
			g_enc.victors.push_back(a->GetFormID());
		}
		g_enc.beasts.clear();       // S515
		g_enc.beastTried.clear();
		for (auto& [d, b] : beasts) {
			b->StopCombat();
			g_enc.beasts.push_back(b->GetFormID());
		}
		g_enc.decideStart = Now();
		HistOpen(nullptr);   // S377 the defeat history: who beat you, who lay beaten
		for (const auto v : g_enc.victors)
			if (auto* va = RE::TESForm::LookupByID<RE::Actor>(v)) HistAddUnique("by", NameOf(va));
		for (const auto b : g_enc.beasts)   // S515
			if (auto* ba = RE::TESForm::LookupByID<RE::Actor>(b)) HistAddUnique("by", NameOf(ba));
		for (const auto& [key, id] : g_enc.targets)
			if (auto* ta = RE::TESForm::LookupByID<RE::Actor>(id); ta && !ta->IsPlayerRef()) HistAddUnique("beaten", NameOf(ta));
		// S518 (the S517c kit run: between DeD's turns the victors and the downed started SkyrimNet-SexLab scenes of their own):
		// Baka holds SkyrimNet-SexLab's scene actor key on everyone the encounter holds until ENCOUNTER-END.
		for (const auto v : g_enc.victors)
			if (auto* va = RE::TESForm::LookupByID<RE::Actor>(v)) SendModEvent("DeD_EncounterLock", va, "start|victor");
		for (const auto b : g_enc.beasts)
			if (auto* ba = RE::TESForm::LookupByID<RE::Actor>(b)) SendModEvent("DeD_EncounterLock", ba, "start|beast");
		for (const auto& [key, id] : g_enc.targets)
			if (auto* ta = RE::TESForm::LookupByID<RE::Actor>(id)) SendModEvent("DeD_EncounterLock", ta, "start|target");
		SKSE::log::info("{} ENCOUNTER-LOCK: {} actor(s) sent to Baka for the SkyrimNet-SexLab scene lock (S518).", kTag,
			g_enc.victors.size() + g_enc.beasts.size() + g_enc.targets.size());
		SKSE::log::info("{} ENCOUNTER-START: {} victor(s), {} creature(s) (S515), {} downed target(s), {} held (you + companions in {:.0f} units); "
		                "decisions via {}.", kTag, g_enc.victors.size(), g_enc.beasts.size(), g_enc.targets.size(), g_enc.held.size(), radius,
			PublicSendCustomDecisionToLLM ? "the decision model" : "the chat fallback");
		g_enc.targetsJson = targets;
		g_enc.location = location;
		for (const auto v : g_enc.victors) AskVictor(v, VictorCtx(v, false));
	}


	// ---- S352 (A4 leg 5, spec 15 / 7.1): companions and beaten enemies ----
	void StartFreeRevive(RE::PlayerCharacter* a_pc, RE::Actor* a_c, const char* a_why);   // below (S363 R6)

	// S363 R6: no instant help-up any more - the helper walks over and kneels first (free after a won fight)
	void HelpPlayerUp(RE::PlayerCharacter* a_pc, RE::Actor* a_helper, const char* a_how)
	{
		ScheduleRestore("help up");   // S369 W1: up without the fade - the same restore
		SKSE::log::info("{} COMPANION-RESCUE helpup: {} comes over to help the player up ({}).", kTag,
			a_helper ? Name(a_helper) : std::string("nobody"), a_how);
		StartFreeRevive(a_pc, a_helper, a_how);
	}

	struct FightState
	{
		std::vector<RE::Actor*> companionsUp;   // companions near, alive, not down
		std::vector<RE::Actor*> hostiles;       // anyone hostile to the player near, alive, not down
		std::vector<RE::Actor*> foes;           // S381 AE1: on the fight roster and near, but not fighting this second
		bool companionFighting = false;         // S381 AE4: a companion is in combat with a live target
	};

	// S381 AE4 (a tester's log: Time downed at 60 s ran out while the companion still fought six bandits - "nobody
	// stayed", the party moved): the player's downed timer waits while a companion still fights, 10 min at most
	void FightHold(bool a_on, const char* a_why)
	{
		static bool held = false;
		if (!g_api || !g_api->HoldTimer) return;
		const float downAt = g_partyDownAt.load();
		if (a_on && downAt > 0.0f && Now() - downAt > Setting("time.downed") + 600.0f) a_on = false;
		if (a_on == held) return;
		held = a_on;
		g_api->HoldTimer(0x14, a_on);
		SKSE::log::info("{} TIMER {}: {} (AE4).", kTag, a_on ? "waits" : "runs again", a_why);
	}
	// S363 G4 (user: rely on combat, not on the radius - archers and mages fight from far away): a hostile is still in the
	// fight when it is near, OR its combat target is the player / a companion, OR it hit one of them in the last 30 s.
	bool InTheFight(RE::Actor* a, RE::PlayerCharacter* a_pc, float a_radius)
	{
		// S369 Y1 (user log: slaver-mod bandits fought the party without faction hostility, so DeD saw a won fight 3 s
		// after the player went down and the companion walked into seven attackers): an actor is in the fight when it
		// is faction-hostile and near, OR in combat with the player or a companion, OR hit one of them in the last 30 s
		if (!a || a == a_pc || a->IsDead() || IsCompanion(a) || g_api->IsNonViolent(a->GetFormID())) return false;
		if (g_api->GetPhase(a->GetFormID()) != DeDDowned::Phase::None) return false;
		if ((a->IsHostileToActor(a_pc) || WouldAttack(a, a_pc)) && a->GetDistance(a_pc) <= a_radius) return true;   // S381: aggression-hostile too
		if (a->IsInCombat()) {
			const auto t = a->GetActorRuntimeData().currentCombatTarget.get();
			if (t && (t.get() == a_pc || IsCompanion(t.get()))) return true;
		}
		const auto aid = a->GetFormID();
		std::lock_guard lk(g_hitMx);
		for (const auto& [victim, hit] : g_lastHit) {
			if (hit.by != aid || Now() - hit.at > 30.0f) continue;
			auto* v = RE::TESForm::LookupByID<RE::Actor>(victim);
			if (v && (v == a_pc || IsCompanion(v))) return true;
		}
		return false;
	}

	// S381 AE1: on the fight roster, alive, standing, near - whatever its hostility or combat state this second (another
	// mod's calm, DeD's own COMBAT-END, a struggle's hold)
	bool OnRoster(RE::Actor* a, RE::PlayerCharacter* a_pc, float a_radius)
	{
		if (!a || a == a_pc || a->IsDead() || a->IsDisabled() || IsCompanion(a) || g_api->IsNonViolent(a->GetFormID())) return false;
		if (g_api->GetPhase(a->GetFormID()) != DeDDowned::Phase::None) return false;
		return IsFoe(a->GetFormID()) && a->GetDistance(a_pc) <= a_radius;
	}

	FightState Fight(RE::PlayerCharacter* a_pc)
	{
		FightState f;
		const float radius = Setting("encounter.radius");
		if (auto* pl = RE::ProcessLists::GetSingleton()) {
			pl->ForEachHighActor([&](RE::Actor* a) {
				if (!a || a == a_pc || a->IsDead()) return RE::BSContainer::ForEachResult::kContinue;
				if (g_api->GetPhase(a->GetFormID()) != DeDDowned::Phase::None) return RE::BSContainer::ForEachResult::kContinue;
				const float d = a->GetDistance(a_pc);
				// S376 AB5 (user log 15:06:36: the encounter started while the bandits still fought Ronja more than the
				// radius away - every turn skipped, the fade, Ronja downed 2 s later): beyond the radius (up to 6000 units)
				// a companion still fighting counts as up, and an enemy fighting a companion is still in the fight
				const auto ct = a->IsInCombat() ? a->GetActorRuntimeData().currentCombatTarget.get() : RE::NiPointer<RE::Actor>();
				const bool fighting = ct && !ct->IsDead() && !g_api->IsPacified(ct->GetFormID());
				if (IsCompanion(a)) {
					if (fighting && d <= 6000.0f) f.companionFighting = true;   // S381 AE4
					if (d <= radius || (d <= 6000.0f && fighting)) f.companionsUp.push_back(a);
				} else if (d <= radius) {
					if (InTheFight(a, a_pc, radius)) f.hostiles.push_back(a);   // S363 G4
					else if (OnRoster(a, a_pc, radius)) f.foes.push_back(a);     // S381 AE1
				} else if (d <= 6000.0f && fighting && IsCompanion(ct.get()) && !g_api->IsNonViolent(a->GetFormID())) {
					f.hostiles.push_back(a);   // S376 AB5
				}
				return RE::BSContainer::ForEachResult::kContinue;
			});
		}
		return f;
	}

	// a restoration spell that heals someone else (not self-only, not hostile), known to the companion
	RE::SpellItem* HealSpell(RE::Actor* a_c)
	{
		auto ok = [](RE::SpellItem* sp) {
			if (!sp || sp->GetSpellType() != RE::MagicSystem::SpellType::kSpell || sp->GetDelivery() == RE::MagicSystem::Delivery::kSelf) return false;
			for (auto* e : sp->effects)
				if (e && e->baseEffect && !e->baseEffect->IsHostile() && !e->baseEffect->IsDetrimental() &&
					(e->baseEffect->GetArchetype() == RE::EffectSetting::Archetype::kValueModifier ||
						e->baseEffect->GetArchetype() == RE::EffectSetting::Archetype::kPeakValueModifier) &&
					e->baseEffect->data.primaryAV == RE::ActorValue::kHealth)
					return true;
			return false;
		};
		for (auto* sp : a_c->GetActorRuntimeData().addedSpells) if (ok(sp)) return sp;
		if (auto* npc = a_c->GetActorBase(); npc && npc->GetSpellList() && npc->GetSpellList()->spells)
			for (std::uint32_t i = 0; i < npc->GetSpellList()->numSpells; ++i)
				if (ok(npc->GetSpellList()->spells[i])) return npc->GetSpellList()->spells[i];
		return nullptr;
	}

	std::unordered_map<std::uint32_t, float> g_healNext;   // companion -> earliest next heal try
	struct Rescue
	{
		std::uint32_t by = 0;
		std::string   how;
	} g_rescue;   // S363 F8: the last heal given to the downed player (narrated once it stands them up)

	void RescueNarrate(RE::PlayerCharacter* a_pc)
	{
		auto* c = g_rescue.by ? RE::TESForm::LookupByID<RE::Actor>(g_rescue.by) : nullptr;
		if (c && a_pc)
			Narrate("ded_companion_rescue", std::format("In the middle of the fight {} {} the fallen {} and pulls them back into it.",
				NameOf(c), g_rescue.how, NameOf(a_pc)), c, a_pc);
		g_rescue = {};
	}

	// ---- S363 revive (user rules R1-R6, spec docs/specs/ded-downed-hardening-spec.md v0.6 section 10): healing is
	// never free or remote. A companion still standing decides (SkyrimNet decision ded_downed/companion_revive, or the
	// fixed rule as fallback / by setting) to finish the fight or to revive; a reviver breaks off combat (enemies may
	// still hit it), walks to the player (DeD_MCM's PathToReference on DeD_ReviveApproach), kneels (vanilla CheckCorpse),
	// then hands over a potion (the player drinks it; up at 30%) or casts its healing spell while in range (each cast
	// costs its magicka). After a won fight the walk + kneel is free (user ruling). The rest happens in WatchDowned.
	struct Reviver
	{
		enum class St
		{
			Deciding,
			Fighting,
			Approaching,
			Kneeling,
			Healing
		} st = St::Deciding;
		float         since = 0.0f;
		float         asked = 0.0f;
		float         lastPath = 0.0f;
		float         bestDist = 1.0e9f;
		float         bestAt = 0.0f;
		float         lastTry = 0.0f;
		bool          free = false;
		bool          again = false;
		std::uint32_t spell = 0;
	};
	std::unordered_map<std::uint32_t, Reviver>     g_revivers;      // companion -> state (game thread)
	std::mutex                                     g_reviveMx;
	std::unordered_set<std::uint32_t>              g_reviving;      // H3 reads it from AI threads
	std::unordered_map<std::uint32_t, std::string> g_reviveAnswer;  // decision callback -> game thread
	RE::TESIdleForm*                               g_kneelIdle = nullptr;
	constexpr float                                kReviveReach = 130.0f;   // touching distance

	bool IsReviving(std::uint32_t a_id)
	{
		std::lock_guard lk(g_reviveMx);
		return g_reviving.contains(a_id);
	}

	float HealthPct(RE::Actor* a)
	{
		auto* av = a->AsActorValueOwner();
		const float m = av->GetPermanentActorValue(RE::ActorValue::kHealth);
		return m > 0.0f ? av->GetActorValue(RE::ActorValue::kHealth) / m : 0.0f;
	}

	int HealthPotions(RE::Actor* a)
	{
		int n = 0;
		const auto inv = a->GetInventoryCounts([](RE::TESBoundObject& o) { return o.GetFormType() == RE::FormType::AlchemyItem; });
		for (const auto& [obj, count] : inv) {
			auto* alch = obj ? obj->As<RE::AlchemyItem>() : nullptr;
			if (!alch || count <= 0 || alch->IsFood() || alch->IsPoison()) continue;
			for (auto* e : alch->effects)
				if (e && e->baseEffect && e->baseEffect->HasKeywordString("MagicAlchRestoreHealth")) {
					n += count;
					break;
				}
		}
		return n;
	}

	// R1 fallback / setting: keep fighting only when clearly winning (one enemy left, the companion above half health
	// and healthier than it); otherwise revive
	bool RuleFight(RE::Actor* a_c, const FightState& a_f)
	{
		return a_f.hostiles.size() == 1 && HealthPct(a_c) >= 0.5f && HealthPct(a_c) > HealthPct(a_f.hostiles.front());
	}

	void AskRevive(RE::Actor* a_c, RE::PlayerCharacter* a_pc, const FightState& a_f, bool a_again)
	{
		nlohmann::json enemies = nlohmann::json::array();
		for (auto* h : a_f.hostiles) enemies.push_back({ { "name", NameOf(h) }, { "health", static_cast<int>(HealthPct(h) * 100.0f) } });
		auto* sp = HealSpell(a_c);
		std::string location;
		if (auto* loc = a_pc->GetCurrentLocation(); loc && loc->GetName()) location = loc->GetName();
		const auto ctx = utf8safe::Dump(nlohmann::json{ { "companionId", a_c->GetFormID() }, { "playerId", a_pc->GetFormID() }, { "playerName", NameOf(a_pc) },
			{ "location", location }, { "companionHealth", static_cast<int>(HealthPct(a_c) * 100.0f) }, { "enemies", enemies },
			{ "potions", HealthPotions(a_c) }, { "healSpell", sp ? sp->GetName() : "" }, { "again", a_again } });
		const auto id = a_c->GetFormID();
		const bool queued = PublicSendCustomDecisionToLLM("ded_downed/companion_revive", ctx.c_str(), 0,
			[id](const char*, const char* a_json, int a_success) {
				std::string choice;
				if (a_success == 1 && a_json) {
					const auto j = nlohmann::json::parse(a_json, nullptr, false);
					if (j.is_object() && j.contains("answers") && j["answers"].contains("action"))
						choice = Lower(Trim(j["answers"]["action"].value("choice", std::string{})));   // hard rule 9
				}
				std::lock_guard lk(g_reviveMx);
				g_reviveAnswer[id] = choice.empty() ? "?" : choice;
			});
		if (!queued) {
			std::lock_guard lk(g_reviveMx);
			g_reviveAnswer[id] = "?";
		}
	}

	void StopKneel(RE::Actor* a_c)
	{
		a_c->NotifyAnimationGraph("IdleForceDefaultState");
	}

	void EndRevive(RE::Actor* a_c, Reviver& a_r, const char* a_why)
	{
		{
			std::lock_guard lk(g_reviveMx);
			g_reviving.erase(a_c->GetFormID());
		}
		if (a_r.st == Reviver::St::Kneeling || a_r.st == Reviver::St::Healing) StopKneel(a_c);
		SKSE::log::info("{} REVIVE {}: stops ({}).", kTag, Name(a_c), a_why);
		a_r = Reviver{};
		a_r.st = Reviver::St::Fighting;   // back to the fight; it decides again later
		a_r.since = Now();
		a_r.again = true;
	}

	void StartApproach(RE::Actor* a_c, Reviver& a_r, const char* a_why)
	{
		{
			std::lock_guard lk(g_reviveMx);
			g_reviving.insert(a_c->GetFormID());
		}
		a_c->StopCombat();
		a_r.st = Reviver::St::Approaching;
		a_r.since = a_r.lastPath = a_r.bestAt = Now();
		a_r.bestDist = 1.0e9f;
		SendModEvent("DeD_ReviveApproach", a_c, "player");
		SKSE::log::info("{} REVIVE {}: breaks off and goes to the player ({}{}).", kTag, Name(a_c), a_why, a_r.free ? ", free after the win" : "");
	}

	// after a won fight (R6: replaces the instant help-up): the companion walks over and kneels; no potion needed
	void StartFreeRevive(RE::PlayerCharacter* a_pc, RE::Actor* a_c, const char* a_why)
	{
		if (!a_c || a_c->IsDead()) {   // nobody to come over: the old help-up stays the last resort
			auto* av = a_pc->AsActorValueOwner();
			const float max = av->GetPermanentActorValue(RE::ActorValue::kHealth);
			const float cur = av->GetActorValue(RE::ActorValue::kHealth);
			if (cur < max * 0.30f) av->RestoreActorValue(RE::ActorValue::kHealth, max * 0.30f - cur);
			g_api->Recover(a_pc->GetFormID(), true);
			SKSE::log::info("{} COMPANION-RESCUE helpup: nobody to come over -> up ({}).", kTag, a_why);
			return;
		}
		auto& r = g_revivers[a_c->GetFormID()];
		r.free = true;
		if (r.st == Reviver::St::Approaching || r.st == Reviver::St::Kneeling) {
			SKSE::log::info("{} REVIVE {}: the fight is won - the revive in progress is now free.", kTag, Name(a_c));
			return;
		}
		if (r.st == Reviver::St::Healing) {
			r.st = Reviver::St::Kneeling;   // the heal is no longer needed: finish as a free revive
			r.since = Now() - 10.0f;
			return;
		}
		StartApproach(a_c, r, a_why);
	}

	void FinishFree(RE::PlayerCharacter* a_pc, RE::Actor* a_c, Reviver& a_r)
	{
		auto* av = a_pc->AsActorValueOwner();
		const float max = av->GetPermanentActorValue(RE::ActorValue::kHealth);
		const float cur = av->GetActorValue(RE::ActorValue::kHealth);
		if (cur < max * 0.30f) av->RestoreActorValue(RE::ActorValue::kHealth, max * 0.30f - cur);
		g_api->Recover(a_pc->GetFormID(), true);
		Narrate("ded_companion_rescue", std::format("{} helps {} back to their feet.", NameOf(a_c), NameOf(a_pc)), a_c, a_pc);
		SKSE::log::info("{} COMPANION-RESCUE helpup: {} knelt beside the player and helped them up (free after the win, R6).", kTag, Name(a_c));
		EndRevive(a_c, a_r, "the player is up");
	}

	// called each second while the player is down and the fight goes on (UpdateEncounter): companions not yet deciding
	// start deciding
	void ReviveConsider(RE::PlayerCharacter* a_pc, const FightState& a_f)
	{
		const bool askAI = Setting("companions.revivedecision") >= 0.5f && g_skyrimNet && PublicSendCustomDecisionToLLM;
		for (auto* c : a_f.companionsUp) {
			const auto id = c->GetFormID();
			auto [it, fresh] = g_revivers.try_emplace(id);
			auto& r = it->second;
			const bool due = fresh || (r.st == Reviver::St::Fighting && Now() - r.since > 20.0f);
			if (!due) continue;
			if (!fresh) r.again = true;
			r.st = Reviver::St::Deciding;
			r.since = Now();
			if (askAI) {
				{
					std::lock_guard lk(g_reviveMx);
					g_reviveAnswer.erase(id);
				}
				r.asked = Now();
				AskRevive(c, a_pc, a_f, r.again);
				SKSE::log::info("{} REVIVE {}: asks SkyrimNet - finish the fight or revive the player{} (R1).", kTag, Name(c), r.again ? " (again)" : "");
			} else {
				const bool fight = RuleFight(c, a_f);
				SKSE::log::info("{} REVIVE {}: fixed rule -> {} (R1, setting).", kTag, Name(c), fight ? "fight" : "revive");
				if (fight) {
					r.st = Reviver::St::Fighting;
					r.since = Now();
				} else {
					StartApproach(c, r, "fixed rule");
				}
			}
		}
	}

	// every second (H4 tick): step each reviver
	void ReviveUpdate()
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!pc || g_revivers.empty()) return;
		const bool down = !pc->IsDead() && g_api->GetPhase(pc->GetFormID()) == DeDDowned::Phase::Downed;
		for (auto it = g_revivers.begin(); it != g_revivers.end();) {
			auto* c = RE::TESForm::LookupByID<RE::Actor>(it->first);
			auto& r = it->second;
			if (!down || !c || c->IsDead() || g_api->GetPhase(it->first) != DeDDowned::Phase::None) {
				if (c && (r.st == Reviver::St::Approaching || r.st == Reviver::St::Kneeling || r.st == Reviver::St::Healing))
					EndRevive(c, r, !down ? "the player is up" : "the companion is down or gone");
				{
					std::lock_guard lk(g_reviveMx);
					g_reviving.erase(it->first);
					g_reviveAnswer.erase(it->first);
				}
				it = g_revivers.erase(it);
				continue;
			}
			const float d = c->GetDistance(pc);
			switch (r.st) {
			case Reviver::St::Deciding:
				{
					std::string ans;
					{
						std::lock_guard lk(g_reviveMx);
						if (const auto a = g_reviveAnswer.find(it->first); a != g_reviveAnswer.end()) ans = a->second;
					}
					if (ans.empty() && Now() - r.asked < 10.0f) break;
					const auto f = Fight(pc);
					const bool ruled = ans != "revive" && ans != "fight";
					const bool fight = ruled ? RuleFight(c, f) : ans == "fight";
					SKSE::log::info("{} REVIVE {}: {} -> {} (R1).", kTag, Name(c), ruled ? "no usable answer, fixed rule" : "SkyrimNet decided",
						fight ? "fight" : "revive");
					if (fight) {
						r.st = Reviver::St::Fighting;
						r.since = Now();
						// S376 AB4: no combat target -> the nearest enemy still in the fight
						const auto ct = c->IsInCombat() ? c->GetActorRuntimeData().currentCombatTarget.get() : RE::NiPointer<RE::Actor>();
						if (!ct || ct->IsDead() || g_api->IsPacified(ct->GetFormID())) {
							RE::Actor* best = nullptr;
							float bd = 1.0e9f;
							for (auto* h : f.hostiles)
								if (h && !h->IsDead())
									if (const float dd = h->GetDistance(c); dd < bd) {
										bd = dd;
										best = h;
									}
							if (best) {
								c->StartCombat(best);
								SKSE::log::info("{} REVIVE {}: fights on - takes on {} (AB4).", kTag, Name(c), Name(best));
							}
						}
					} else {
						StartApproach(c, r, ruled ? "fixed rule" : "SkyrimNet decision");
					}
				}
				break;
			case Reviver::St::Fighting:
				break;   // ReviveConsider asks again after 20 s
			case Reviver::St::Approaching:
				if (r.free) {   // S369 Y1 suspenders: walking over after a "won" fight, and someone still fights the party
					if (const auto f = Fight(pc); !f.hostiles.empty()) {
						EndRevive(c, r, std::format("the fight is not over ({} still fighting)", f.hostiles.size()).c_str());
						g_enc.tried = false;   // the normal flow decides again (fight on, revive, or the encounter)
						SKSE::log::info("{} FIGHT not won after all: {} turns back, the down is decided again (Y1).", kTag, Name(c));
						break;
					}
				}
				if (d <= kReviveReach) {
					r.st = Reviver::St::Kneeling;
					r.since = Now();
					if (g_kneelIdle && c->GetActorRuntimeData().currentProcess)
						c->GetActorRuntimeData().currentProcess->PlayIdle(c, g_kneelIdle, pc);
					SKSE::log::info("{} REVIVE {}: beside the player, kneels ({}) (R3).", kTag, Name(c),
						g_kneelIdle ? g_kneelIdle->formEditorID.c_str() : "no idle");
					break;
				}
				if (d < r.bestDist - 50.0f) {
					r.bestDist = d;
					r.bestAt = Now();
				}
				if (Now() - r.bestAt > 20.0f) {
					EndRevive(c, r, std::format("stuck {:.0f} units away", d).c_str());
					break;
				}
				if (Now() - r.lastPath > 6.0f) {   // PathToReference gives up when interrupted: ask again
					r.lastPath = Now();
					SendModEvent("DeD_ReviveApproach", c, "player");
				}
				break;
			case Reviver::St::Kneeling:
				if (Now() - r.since < 2.5f) break;
				if (r.free) {
					FinishFree(pc, c, r);
					break;
				}
				if (d > kReviveReach * 1.5f) {   // pushed away: walk back
					StopKneel(c);
					StartApproach(c, r, "moved away");
					break;
				}
				// R4: a potion first, R5: else its healing spell
				if (g_api->GiveHealing && g_api->GiveHealing(it->first, pc->GetFormID()) == 1) {
					g_rescue = { it->first, "gives a healing draught to" };
					r.st = Reviver::St::Healing;
					r.since = r.lastTry = Now();
					r.spell = 0;
					SKSE::log::info("{} REVIVE {}: gives the player a potion (R4) - the heal plays out, up at 30%.", kTag, Name(c));
				} else if (auto* sp = HealSpell(c)) {
					g_rescue = { it->first, std::format("casts {} on", sp->GetName()) };
					r.st = Reviver::St::Healing;
					r.since = r.lastTry = Now();
					r.spell = sp->GetFormID();
					SKSE::log::info("{} REVIVE {}: casts {} on the player (R5).", kTag, Name(c), sp->GetName());
				} else {
					EndRevive(c, r, "no health potion and no healing spell");
				}
				break;
			case Reviver::St::Healing:
				if (r.spell) {   // R5: each cast needs range (touch: beside the player; others: 15 m and in sight) and magicka
					auto* sp = RE::TESForm::LookupByID<RE::SpellItem>(r.spell);
					const bool touch = sp && sp->GetDelivery() == RE::MagicSystem::Delivery::kTouch;
					bool losOut = false;
					const bool inRange = touch ? d <= kReviveReach * 1.5f : (d <= 1500.0f && c->HasLineOfSight(pc, losOut));
					auto* cav = c->AsActorValueOwner();
					const float cost = sp ? sp->CalculateMagickaCost(c) : 0.0f;
					if (!sp || !inRange || cav->GetActorValue(RE::ActorValue::kMagicka) < cost) {
						EndRevive(c, r, !sp ? "spell gone" : !inRange ? "out of range for the spell" : "out of magicka");
						break;
					}
					cav->DamageActorValue(RE::ActorValue::kMagicka, cost);
					if (auto* mc = c->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant))
						mc->CastSpellImmediate(sp, false, pc, 1.0f, false, 0.0f, c);
					if (Now() - r.since > 25.0f) EndRevive(c, r, "the spell did not bring the player round");
				} else if (Now() - r.lastTry > 12.0f) {   // R4: a weak potion left the player down - another one
					r.st = Reviver::St::Kneeling;
					r.since = Now() - 2.5f;
				}
				break;
			}
			++it;
		}
	}

	// spec 15 "Off": the party gives up with the player
	void PartySurrender(RE::PlayerCharacter* a_pc, std::uint32_t a_aggressor)
	{
		const auto f = Fight(a_pc);
		int n = 0;
		for (auto* c : f.companionsUp)
			if (g_api->DownActor(c->GetFormID(), a_aggressor, "surrender")) ++n;
		if (n > 0) Narrate("ded_party_surrender", std::format("With {} down, {} gives up the fight and goes down too.", NameOf(a_pc),
			n == 1 ? NameOf(f.companionsUp.front()) : std::string("the rest of the party")), a_pc, nullptr);
		SKSE::log::info("{} PARTY-SURRENDER count={}.", kTag, n);
	}

	// spec 7.1: a beaten enemy (hostile to the player when downed) decides at the end of Recovering
	std::unordered_set<std::uint32_t>        g_hostileAtDown;   // the party's enemies among the downed (S384: wider test)
	std::unordered_map<std::uint32_t, float> g_helped;          // S384: enemy -> when the player helped them up
	std::unordered_set<std::uint32_t>        g_helpedEver;      // S384: helped up this down (counts toward the stand-down)
	std::unordered_set<std::uint32_t>        g_bountied;        // S384: assault bounty given this down
	// S386: the party's enemy? The runtime set, or (after a load, when the set is empty) the saved kind "enemy".
	bool PartyEnemy(std::uint32_t a_id) { return g_hostileAtDown.contains(a_id) || KindOf(a_id) == "enemy"; }

	// ---- S388 (user: "The shortened down times are a problem too. The bleedout extension behavior should be reworked
	// into the DeD Downed module ... the 'stay down for the whole encounter' logic applies to groups of defeated enemies
	// too. However ... something like 2 minutes with no downed actions taken by the player of companions can allow their
	// timers to finish. Ongoing SL/OStim Scenes from downed actions should be taken as an ongoing downed action"; "That
	// two minutes needs to be an adjustable setting too"): while the party acts on the enemies it has beaten, the Downed
	// timer of EVERY beaten enemy waits. An act: a Baka action on one of them (Baka re-downs its target through DeD -
	// the old bleedout extension - which arrives here as a reset), the player's Help Up or forced struggle / scene, an
	// act from DeD's own menu on a downed target, a companion's spoils. A SexLab / OStim scene with one of them counts
	// as an act for as long as it runs. After time.enemyhold seconds (default 120, 0 = off) with none of that, the
	// timers run on from where they stood. Never while the player lies down; 30 minutes at most without a break.
	float                             g_partyActAt = 0.0f;       // the party's last act on a beaten enemy (0 = none)
	float                             g_enemyHoldSince = 0.0f;
	std::unordered_set<std::uint32_t> g_enemyHeld;               // whose Downed timer waits

	void NotePartyAction(std::uint32_t a_target, const char* a_what)
	{
		if (!g_api || !a_target || a_target == 0x14 || Setting("time.enemyhold") < 1.0f) return;
		auto* t = RE::TESForm::LookupByID<RE::Actor>(a_target);
		if (!t || t->IsDead() || IsCompanion(t) || !PartyEnemy(a_target) || g_api->GetPhase(a_target) == DeDDowned::Phase::None) return;
		if (g_api->GetPhase(0x14) != DeDDowned::Phase::None) return;   // the party is not the one in control
		g_partyActAt = Now();
		SKSE::log::info("{} ENEMY-HOLD act: {} on {} - the beaten enemies stay down, {:.0f} s from now without another act (time.enemyhold, S388).",
			kTag, a_what ? a_what : "", Name(t), Setting("time.enemyhold"));
	}

	void EnemyHoldClear(const char* a_why)
	{
		if (g_api && g_api->HoldTimer)
			for (const auto id : g_enemyHeld) g_api->HoldTimer(id, false);
		if (!g_enemyHeld.empty())
			SKSE::log::info("{} ENEMY-HOLD over ({}): the time down of {} beaten enem{} runs on (S388).", kTag, a_why, g_enemyHeld.size(),
				g_enemyHeld.size() == 1 ? "y" : "ies");
		g_enemyHeld.clear();
		g_enemyHoldSince = 0.0f;
	}

	void EnemyHoldTick()
	{
		static float next = 0.0f;
		if (!g_api || !g_api->HoldTimer || Now() < next) return;
		next = Now() + 1.0f;
		const float idle = Setting("time.enemyhold");
		const bool playerUp = g_api->GetPhase(0x14) == DeDDowned::Phase::None;
		std::vector<std::uint32_t> group;
		{
			std::lock_guard lk(g_mx);
			for (const auto& [id, at] : g_downAt)
				if (id != 0x14) group.push_back(id);
		}
		bool scene = false;
		std::erase_if(group, [&](std::uint32_t id) {
			auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
			if (!a || a->IsDead() || IsCompanion(a) || g_api->GetPhase(id) != DeDDowned::Phase::Downed || !PartyEnemy(id)) return true;
			if (InScene(a)) scene = true;
			return false;
		});
		if (scene && playerUp && idle >= 1.0f) {   // a running scene is a running act
			if (g_partyActAt <= 0.0f)
				SKSE::log::info("{} ENEMY-HOLD act: a scene with a beaten enemy runs - the beaten enemies stay down (S388).", kTag);
			g_partyActAt = Now();
		}
		const bool inWindow = idle >= 1.0f && playerUp && g_partyActAt > 0.0f && Now() - g_partyActAt < idle;
		if (!inWindow) g_partyActAt = 0.0f;
		bool on = inWindow && !group.empty();
		const char* why = idle < 1.0f ? "the setting is off" : !playerUp ? "you are down yourself" : group.empty() ? "none of them is down any more" : "nothing was done to them for the set time";
		if (on && g_enemyHoldSince > 0.0f && Now() - g_enemyHoldSince > 1800.0f) {   // the ceiling
			on = false;
			g_partyActAt = 0.0f;
			why = "30 minutes without a break";
		}
		if (!on) {
			EnemyHoldClear(why);
			return;
		}
		if (g_enemyHoldSince <= 0.0f) g_enemyHoldSince = Now();
		// S500 (audit: two users' NPCs stuck down for good): an enemy that left the group while still Downed (its reference
		// unloaded while another enemy kept the hold on, it became a companion, it is no longer the party's enemy) was dropped
		// here with its timer still held in DeDService - and a held Downed timer never counts down. Released first.
		std::erase_if(g_enemyHeld, [&](std::uint32_t id) {   // up, dead, gone
			if (std::find(group.begin(), group.end(), id) != group.end()) return false;
			g_api->HoldTimer(id, false);
			SKSE::log::info("{} ENEMY-HOLD dropped {:08X}: no longer one of the held - its time down runs on (S500).", kTag, id);
			return true;
		});
		for (const auto id : group)
			if (g_enemyHeld.insert(id).second) {
				g_api->HoldTimer(id, true);
				if (auto* a = RE::TESForm::LookupByID<RE::Actor>(id))
					SKSE::log::info("{} ENEMY-HOLD: {}'s time down waits while your party acts on the beaten ({} held) (S388).", kTag, Name(a), g_enemyHeld.size());
			}
	}
	// S523 (the user: "A downed victim, even an unaligned NPC, should not be able to get up during an ongoing encounter
	// with their victor right there"; Alvor's 180 s ran out beside the bandits): while a party defeat runs, the time down of
	// every downed bystander waits; it runs on from where it was when the encounter ends. 30 min at most.
	// S525 (the user: a bystander "must mean an NPC who is close, has been downed somehow, and would normally be hostile to
	// the victors"): read from the loaded actors near you and their phase, not from the blows' list (the [S523] run: Alvor,
	// downed without a blow, was missed); someone further off, or on no bad terms with any victor, gets up in their own time.
	constexpr float                   kBystanderReach = 1500.0f;
	std::unordered_set<std::uint32_t> g_bystanderSeen;   // logged once an encounter
	std::unordered_set<std::uint32_t> g_bystanderHeld;

	// Would a_one normally go for a_two: hostile now, or by their factions and a_one's own aggression (the base value too:
	// a calmed victor and a downed bystander read as peaceful while the encounter runs)
	bool NormallyHostile(RE::Actor* a_one, RE::Actor* a_two)
	{
		if (a_one->IsHostileToActor(a_two)) return true;
		const auto r = a_one->GetFactionReaction(a_two);
		if (r == RE::FIGHT_REACTION::kEnemy) return true;
		if (r != RE::FIGHT_REACTION::kNeutral) return false;   // an ally or a friend
		auto*       av = a_one->AsActorValueOwner();
		const float ag = std::max(av->GetActorValue(RE::ActorValue::kAggression), av->GetBaseActorValue(RE::ActorValue::kAggression));
		return ag >= 1.5f;   // "very aggressive" attacks neutrals
	}

	// the first victor they would fight, 0 = none (either way round)
	std::uint32_t BystanderFoe(RE::Actor* a_actor)
	{
		for (const auto vid : g_enc.victors) {
			auto* v = RE::TESForm::LookupByID<RE::Actor>(vid);
			if (!v || v == a_actor || v->IsDead()) continue;
			if (NormallyHostile(a_actor, v) || NormallyHostile(v, a_actor)) return vid;
		}
		return 0;
	}

	void BystanderHoldClear(const char* a_why)
	{
		g_bystanderSeen.clear();
		if (g_bystanderHeld.empty()) return;
		if (g_api && g_api->HoldTimer)
			for (const auto id : g_bystanderHeld) g_api->HoldTimer(id, false);
		SKSE::log::info("{} BYSTANDER-HOLD over ({}): the time down of {} bystander(s) runs on (S523).", kTag, a_why, g_bystanderHeld.size());
		g_bystanderHeld.clear();
	}

	void BystanderHoldTick()
	{
		static float next = 0.0f, since = 0.0f;
		if (!g_api || !g_api->HoldTimer || Now() < next) return;
		next = Now() + 1.0f;
		auto* pc = RE::PlayerCharacter::GetSingleton();
		const bool on = pc && g_enc.stage != Encounter::Stage::Idle && !g_enc.friendly && g_api->GetPhase(0x14) == DeDDowned::Phase::Downed;
		if (!on) since = 0.0f;
		else if (since <= 0.0f) since = Now();
		if (!on || Now() - since > 1800.0f) {
			BystanderHoldClear(on ? "30 minutes" : "the encounter is over");
			return;
		}
		std::unordered_set<std::uint32_t> down;
		if (auto* lists = RE::ProcessLists::GetSingleton())
			for (auto& h : lists->highActorHandles) {
				auto  ptr = h.get();
				auto* a = ptr.get();
				if (!a || a->IsPlayerRef() || a->IsDead()) continue;
				const auto id = a->GetFormID();
				if (g_api->GetPhase(id) != DeDDowned::Phase::Downed || IsCompanion(a) || PartyEnemy(id)) continue;
				if (std::find(g_enc.victors.begin(), g_enc.victors.end(), id) != g_enc.victors.end()) continue;
				const bool  held = g_bystanderHeld.contains(id);
				const float d = a->GetDistance(pc);
				if (d > (held ? kBystanderReach + 300.0f : kBystanderReach)) {   // the margin: a crawl at the edge
					if (!held && g_bystanderSeen.insert(id).second)
						SKSE::log::info("{} BYSTANDER-HOLD no: {} is down {:.0f} units away - too far, their time runs (S525).", kTag, Name(a), d);
					continue;
				}
				if (held) {
					down.insert(id);
					continue;
				}
				const auto foe = BystanderFoe(a);
				if (!foe) {
					if (g_bystanderSeen.insert(id).second)
						SKSE::log::info("{} BYSTANDER-HOLD no: {} is down {:.0f} units away but no enemy of the victors, their time runs (S525).", kTag, Name(a), d);
					continue;
				}
				down.insert(id);
				g_bystanderHeld.insert(id);
				g_api->HoldTimer(id, true);
				SKSE::log::info("{} BYSTANDER-HOLD: {}'s time down waits until the encounter ends - {:.0f} units away, {:.0f} s left, an enemy of {} (S523 / S525).",
					kTag, Name(a), d, g_api->GetTimeLeft(id), Name(RE::TESForm::LookupByID<RE::Actor>(foe)));
			}
		std::erase_if(g_bystanderHeld, [&](std::uint32_t id) {   // up, dead, far or gone: never left held (S500)
			if (down.contains(id)) return false;
			g_api->HoldTimer(id, false);
			SKSE::log::info("{} BYSTANDER-HOLD off: {:08X} is up, dead or away (S525).", kTag, id);
			return true;
		});
	}
	std::unordered_map<std::uint32_t, float> g_parley;   // asked -> when (game thread)

	void ParleyAnswer(std::uint32_t a_id, std::string a_decision, std::string a_reason)
	{
		if (!g_parley.erase(a_id)) return;   // timed out already
		g_api->ScenePacifyEnd(a_id);
		a_decision = Lower(Trim(a_decision));   // hard rule 9
		auto* a = RE::TESForm::LookupByID<RE::Actor>(a_id);
		const bool stand = a_decision == "stand_down" && a && !a->IsDead();
		SKSE::log::info("{} PARLEY {}: {} ({}).", kTag, a ? Name(a) : std::string("?"), stand ? "stand_down" : std::format("hostile [{}]", a_decision), a_reason);
		if (!stand) return;
		g_api->SetNonViolent(a_id, true);
		if (auto* pl = RE::ProcessLists::GetSingleton()) {
			pl->ForEachHighActor([&](RE::Actor* x) {
				if (x && (x->IsPlayerRef() || IsCompanion(x)) && x->GetActorRuntimeData().currentCombatTarget.get().get() == a) x->StopCombat();
				return RE::BSContainer::ForEachResult::kContinue;
			});
		}
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (PublicRegisterEvent && pc)
			PublicRegisterEvent("ded_downed_parley", std::format("{} has decided not to fight {} again{}.", NameOf(a), NameOf(pc),
				a_reason.empty() ? "" : " (" + a_reason + ")").c_str(), a_id, pc->GetFormID(), nullptr, 0);
	}

	void AskParley(RE::Actor* a)
	{
		const auto id = a->GetFormID();
		auto* pc = RE::PlayerCharacter::GetSingleton();
		// S384 (user ruling 4): asked only for an enemy the player spoke with or helped up; the last twelve lines between
		// them are the running conversation right up to this moment (it includes the talk while they lay beaten)
		std::string dialogue = PublicGetRecentDialogue ? PublicGetRecentDialogue(id, 12) : std::string();
		const bool helped = g_helpedEver.erase(id) > 0;
		if (dialogue.size() < 20 && !helped) {
			SKSE::log::info("{} PARLEY not asked for {}: nothing was said and no help was given - stays hostile, no LLM call (S384).", kTag, Name(a));
			return;
		}
		std::string location;
		if (auto* loc = pc ? pc->GetCurrentLocation() : nullptr; loc && loc->GetName()) location = loc->GetName();
		const nlohmann::json ctx{ { "npcId", id }, { "dialogue", dialogue }, { "location", location }, { "helped", helped } };
		g_api->ScenePacifyBegin(id);   // no attack while they decide
		g_parley[id] = Now();
		SKSE::log::info("{} PARLEY asked for {} ({} chars of recent dialogue{}).", kTag, Name(a), dialogue.size(), helped ? ", helped up by the player" : "");
		const bool queued = PublicSendCustomPromptToLLM && PublicSendCustomPromptToLLM("ded_downed_parley", "", utf8safe::Dump(ctx).c_str(),
			[id](const char* a_response, int a_success) {
				std::string decision, reason;
				if (a_success == 1 && a_response) {
					const std::string r = a_response;
					const auto b = r.find('{'), e = r.rfind('}');
					const auto j = (b != std::string::npos && e != std::string::npos && e > b) ?
					                   nlohmann::json::parse(r.substr(b, e - b + 1), nullptr, false) : nlohmann::json();
					if (j.is_object()) {
						decision = j.value("decision", std::string{});
						reason = j.value("reason", std::string{});
					}
				}
				SKSE::GetTaskInterface()->AddTask([id, decision, reason]() { ParleyAnswer(id, decision, reason); });
			});
		if (!queued) ParleyAnswer(id, "hostile", "no SkyrimNet prompt API");
	}

	void UpdateParleys()
	{
		std::vector<std::uint32_t> late;
		for (const auto& [id, t] : g_parley) if (Now() - t > 20.0f) late.push_back(id);
		for (const auto id : late) ParleyAnswer(id, "hostile", "no answer in 20 s");
	}

	// D-A32: attacking someone who stood down makes them an enemy again
	struct HitSink : RE::BSTEventSink<RE::TESHitEvent>
	{
		RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent* a_ev, RE::BSTEventSource<RE::TESHitEvent>*) override
		{
			if (!a_ev || !a_ev->target || !a_ev->cause || !Active()) return RE::BSEventNotifyControl::kContinue;
			auto* t = a_ev->target->As<RE::Actor>();
			auto* c = a_ev->cause->As<RE::Actor>();
			if (c && c->IsPlayerRef() && g_wakeGraceUntil > 0.0f) {   // S392
				g_wakeGraceUntil = 0.0f;
				SKSE::log::info("{} WAKE-GRACE over (you struck {}): you can be seen again (S392).", kTag, t ? Name(t) : std::string("someone"));
			}
			if (t && c && t != c && !IsBrawl(t, c)) {   // S363; S374: never a brawl's hit
				NoteHit(t->GetFormID(), c->GetFormID());
				NoteFoeHit(t, c);   // S381 AE1
			}
			if (!t || !c || !(c->IsPlayerRef() || IsCompanion(c)) || !g_api->IsNonViolent(t->GetFormID())) return RE::BSEventNotifyControl::kContinue;
			const auto id = t->GetFormID();
			SKSE::GetTaskInterface()->AddTask([id]() {
				g_api->SetNonViolent(id, false);
				SKSE::log::info("{} PARLEY undone: {:08X} was attacked by your side (D-A32).", kTag, id);
			});
			return RE::BSEventNotifyControl::kContinue;
		}
	};
	HitSink g_hitSink;

	void StartCompanions(RE::PlayerCharacter* a_pc, std::vector<RE::Actor*> a_comps)
	{
		std::sort(a_comps.begin(), a_comps.end(), [&](RE::Actor* x, RE::Actor* y) { return x->GetDistance(a_pc) < y->GetDistance(a_pc); });
		auto* nearest = a_comps.front();
		std::erase_if(a_comps, [](RE::Actor* a) { return a->IsChild(); });   // S432: a child only ever helps up
		if (a_comps.empty()) {
			HelpPlayerUp(a_pc, nearest, "your side won");
			return;
		}
		if (Setting("companions.advantage") < 0.5f || !g_skyrimNet || (!PublicSendCustomDecisionToLLM && !PublicSendCustomPromptToLLM)) {
			HelpPlayerUp(a_pc, a_comps.front(), "your side won");
			return;
		}
		if (a_comps.size() > 4) a_comps.resize(4);
		g_encounter = true;
		g_enc.friendly = true;
		g_enc.helper = 0;
		g_enc.stage = Encounter::Stage::Deciding;
		g_enc.targets.clear();
		g_enc.targets.emplace_back("t0", a_pc->GetFormID());
		g_enc.held = { a_pc->GetFormID() };
		g_api->ScenePacifyBegin(a_pc->GetFormID());
		const char* n = a_pc->GetDisplayFullName();
		g_enc.targetsJson = nlohmann::json::array({ { { "key", "t0" }, { "id", a_pc->GetFormID() }, { "name", (n && *n) ? n : "?" }, { "player", true } } });
		g_enc.location.clear();
		if (auto* loc = a_pc->GetCurrentLocation(); loc && loc->GetName()) g_enc.location = loc->GetName();
		g_enc.victors.clear();
		for (auto* c : a_comps) g_enc.victors.push_back(c->GetFormID());
		g_enc.decideStart = Now();
		SKSE::log::info("{} COMPANIONS after a won fight: {} companion(s) decide (Companions may take advantage).", kTag, g_enc.victors.size());
		for (const auto v : g_enc.victors) AskVictor(v, VictorCtx(v, false));
	}

	// ---- S374 AA6 (user design): a third party attacks the victors during a party defeat. The victors break off and
	// fight them; the party stays held with a timer that starts at the interruption ("Interrupted encounter hold").
	// At its end the party gets up hurt (no fade). The victors all gone: a hostile third party replaces them as the
	// encounter's victors, a third party that is not hostile to you rescues you. The third party gone: the victors
	// resume their turns. FENCED (D-AA5): the state is these fields only, entered only from a running party defeat by
	// the detection below (two checks 1 s apart), cleared in ONE place (ClearInterrupt) on every exit, never saved; a
	// watchdog ends it when nobody fights nearby for 10 s. Nothing outside reads the deadline.
	struct InterruptState
	{
		bool  on = false;
		float deadline = 0.0f;
		float candidateAt = 0.0f;
		float quietSince = 0.0f;
		std::vector<std::uint32_t> third;
	} g_int;

	void ClearInterrupt(const char* a_why)
	{
		if (g_int.on) SKSE::log::info("{} INTERRUPT cleared ({}) (AA6).", kTag, a_why);
		for (const auto id : g_int.third)
			if (RoleOf(id) == "third") SetRole(id, "");
		g_int = {};
	}

	bool IsVictor(std::uint32_t a_id) { return std::find(g_enc.victors.begin(), g_enc.victors.end(), a_id) != g_enc.victors.end(); }

	// S579 (the user, on the S574 calm: a calmed creature must not be left open to a rescuer or to a party member who gets up):
	// the creature victors (g_enc.beasts, S515) count with the people for the interruption - a blow on one (S391), a drawn
	// weapon near one (S518), and the fight that follows. Before, only g_enc.victors did, and a creature-only encounter
	// could not be interrupted at all.
	bool IsBeast(std::uint32_t a_id) { return std::find(g_enc.beasts.begin(), g_enc.beasts.end(), a_id) != g_enc.beasts.end(); }
	bool IsEncFighter(std::uint32_t a_id) { return IsVictor(a_id) || IsBeast(a_id); }
	std::vector<std::uint32_t> EncFighters()
	{
		std::vector<std::uint32_t> out = g_enc.victors;
		for (const auto b : g_enc.beasts)
			if (std::find(out.begin(), out.end(), b) == out.end()) out.push_back(b);
		return out;
	}

	// S391 (user: "She was not actually able to fight the bandits. I think that one of the victors taking combat damage would
	// be a better encounter interrupt reason"): a third party is someone who has HIT a victor in the last 10 s and is
	// fighting them - hostile to that victor, or with that victor as its combat target. Never: a captive or anyone
	// restrained, anyone in a scene, anyone DeD holds (down, unable to fight, stood down), a member of the party, a
	// victor. Being someone's combat target, or being hit by a victor, never makes anyone a third party (the rabbit, the
	// slaver camp's captive of S389 / S390).
	bool CanFightNow(RE::Actor* x)
	{
		if (!x || x->IsDead() || x->IsDisabled() || x->IsPlayerRef() || IsCompanion(x)) return false;
		if (x->AsActorState() && x->AsActorState()->GetLifeState() == RE::ACTOR_LIFE_STATE::kRestrained) return false;
		const auto id = x->GetFormID();
		if (g_api->GetPhase(id) != DeDDowned::Phase::None || g_api->IsPacified(id) || g_api->IsNonViolent(id) || g_api->IsRestrained(id)) return false;
		return !InScene(x);
	}

	std::vector<RE::Actor*> ThirdPartyNow(RE::PlayerCharacter* a_pc)
	{
		std::vector<RE::Actor*> out;
		static float lastSkipLog = -100.0f;
		std::lock_guard lk(g_hitMx);
		for (const auto& [victim, hit] : g_lastHit) {
			if (Now() - hit.at > 10.0f || !IsEncFighter(victim)) continue;   // S579: creature victors too
			auto* v = RE::TESForm::LookupByID<RE::Actor>(victim);
			auto* x = RE::TESForm::LookupByID<RE::Actor>(hit.by);
			if (!v || !x || x == v || IsEncFighter(hit.by) || RoleOf(hit.by) == "party" || x->GetDistance(a_pc) > 4096.0f) continue;
			if (!CanFightNow(x)) {
				if (Now() - lastSkipLog > 10.0f) {
					lastSkipLog = Now();
					SKSE::log::info("{} INTERRUPT not counted: {} hit {}, but cannot fight now (captive, restrained, in a scene or held) (S391).",
						kTag, Name(x), Name(v));
				}
				continue;
			}
			const auto ct = x->IsInCombat() ? x->GetActorRuntimeData().currentCombatTarget.get() : RE::NiPointer<RE::Actor>();
			if (!x->IsHostileToActor(v) && !(ct && ct.get() == v)) continue;   // a stray or friendly blow
			if (std::find(out.begin(), out.end(), x) == out.end()) out.push_back(x);
		}
		// S518 (the S517c kit run: Torvar fought a victor Baka had calmed, and the victor only fought back once hit; user: "I'd
		// prefer it not to take a hit to get the victors into combat again. A hit could mean instant death if the attacker is
		// strong enough. Could the trigger be a drawn weapon from a nearby (not downed) hostile?"): someone who can fight, is
		// not the party or a victor, has a weapon or spell drawn and is hostile to a victor (or has a victor as their combat
		// target) within 1500 units of that victor counts at once - no blow needed. A rabbit draws nothing.
		if (const auto fighters = EncFighters(); !fighters.empty()) {   // S579: creature victors too
			static std::unordered_map<std::uint32_t, float> drawnLog;
			if (auto* pl = RE::ProcessLists::GetSingleton())
				pl->ForEachHighActor([&](RE::Actor* x) {
					if (!x || x == a_pc || IsEncFighter(x->GetFormID()) || RoleOf(x->GetFormID()) == "party" || !CanFightNow(x))
						return RE::BSContainer::ForEachResult::kContinue;
					if (!x->AsActorState() || !x->AsActorState()->IsWeaponDrawn() || x->GetDistance(a_pc) > 4096.0f)
						return RE::BSContainer::ForEachResult::kContinue;
					if (std::find(out.begin(), out.end(), x) != out.end()) return RE::BSContainer::ForEachResult::kContinue;
					const auto ct = x->IsInCombat() ? x->GetActorRuntimeData().currentCombatTarget.get() : RE::NiPointer<RE::Actor>();
					for (const auto vid : fighters) {
						auto* v = RE::TESForm::LookupByID<RE::Actor>(vid);
						if (!v || v->IsDead() || v->GetDistance(x) > 1500.0f) continue;
						if (!x->IsHostileToActor(v) && !(ct && ct.get() == v)) continue;
						out.push_back(x);
						if (Now() - drawnLog[x->GetFormID()] > 10.0f) {
							drawnLog[x->GetFormID()] = Now();
							SKSE::log::info("{} THIRD-PARTY {}: weapon drawn, hostile to {} ({:.0f} units) - counts without a blow (S518){}.",
								kTag, Name(x), Name(v), v->GetDistance(x), IsBeast(vid) ? ", a creature victor (S579)" : "");
						}
						break;
					}
					return RE::BSContainer::ForEachResult::kContinue;
				});
		}
		return out;
	}

	bool AnyNear(const std::vector<std::uint32_t>& a_ids, RE::PlayerCharacter* a_pc)
	{
		for (const auto id : a_ids)
			if (auto* a = RE::TESForm::LookupByID<RE::Actor>(id); a && !a->IsDead() && a->GetDistance(a_pc) <= 4096.0f) return true;
		return false;
	}

	// D-AA2: a victor who robbed and dies during the interruption gives the goods back to their owner (straight to
	// them, with a notification), and the thief's objective ends as recovered
	void ReturnGoods(RE::Actor* a_thief)
	{
		auto* q = g_thiefQuest;
		auto* pc = RE::PlayerCharacter::GetSingleton();
		auto* gold = RE::TESForm::LookupByID<RE::TESBoundObject>(0xF);
		if (!q || !a_thief || !pc) return;
		for (int i = 0; i < kThiefSlots; ++i) {
			if (q->GetAliasedRef(static_cast<std::uint32_t>(i)).get().get() != a_thief) continue;
			std::string what;
			if (gold) {
				const auto give = CountOf(a_thief, gold) - static_cast<std::int32_t>(ThiefGet(i, "gbase"));
				if (give > 0) {
					a_thief->RemoveItem(gold, give, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, pc);
					what = std::format("{} gold", give);
				}
			}
			for (int k = 0; k < 3; ++k) {
				const auto id = (static_cast<std::uint32_t>(ThiefGet(i, std::format("it{}hi", k))) << 16) | static_cast<std::uint32_t>(ThiefGet(i, std::format("it{}lo", k)));
				auto* obj = id ? RE::TESForm::LookupByID<RE::TESBoundObject>(id) : nullptr;
				if (!obj) continue;
				const auto give = CountOf(a_thief, obj) - static_cast<std::int32_t>(ThiefGet(i, std::format("it{}base", k)));
				if (give <= 0) continue;
				a_thief->RemoveItem(obj, give, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, pc);
				what += (what.empty() ? "" : ", ") + std::string(obj->GetName());
			}
			ThiefRelease(i, a_thief, "done", "the thief died in the interruption - the goods went back to you (AA6)");
			if (!what.empty()) {
				PapyrusNotify(std::format("Your belongings taken by {} have been returned to you.", NameOf(a_thief)).c_str());   // draft (register 104)
				SKSE::log::info("{} GOODS returned from {}: {} (AA6 / D-AA2).", kTag, Name(a_thief), what);
			}
		}
	}

	void PartyUpHurt(RE::PlayerCharacter* a_pc, const char* a_why)
	{
		SKSE::log::info("{} INTERRUPT-HOLD over ({}): the party gets up hurt, no fade (AA6).", kTag, a_why);
		HistEnd("Someone else broke into the fight, and you got back up, hurt.");   // S377 (draft, register 106)
		std::vector<std::uint32_t> party;
		for (const auto id : g_enc.held) party.push_back(id);
		ClearInterrupt(a_why);
		ClearRoster();
		g_ownRecover = true;
		for (const auto id : party) {
			auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
			g_api->ScenePacifyEnd(id);
			if (!a || a->IsDead() || g_api->GetPhase(id) == DeDDowned::Phase::None) continue;
			if (a->IsPlayerRef()) {
				g_api->Recover(id, true);
				ApplyWound(a_pc);
				auto* av = a->AsActorValueOwner();
				const float max = av->GetPermanentActorValue(RE::ActorValue::kHealth), cur = av->GetActorValue(RE::ActorValue::kHealth);
				if (cur < max * 0.3f) av->RestoreActorValue(RE::ActorValue::kHealth, max * 0.3f - cur);
			} else {
				g_api->Recover(id, false);   // a companion: Recovering - the injured look
			}
		}
		g_ownRecover = false;
		g_enc.held.clear();
		g_enc.targets.clear();   // the companions keep their Recovering (EndEncounter would fully recover them)
		EndEncounter("the interruption hold ended");
	}

	// the third party won: hostile to you -> they become the encounter's victors; not hostile -> they rescue you (D-AA1)
	void ThirdPartyWins(RE::PlayerCharacter* a_pc)
	{
		std::vector<std::uint32_t> winners;
		bool hostile = false;
		for (const auto id : g_int.third)
			if (auto* a = RE::TESForm::LookupByID<RE::Actor>(id); a && !a->IsDead() && !a->IsChild() && a->GetDistance(a_pc) <= 4096.0f) {   // S432
				winners.push_back(id);
				if (WouldAttack(a, a_pc)) {   // S378 AD3: aggression-hostile winners too (was IsHostileToActor only)
					hostile = true;
					if (!a->IsHostileToActor(a_pc)) SKSE::log::info("{} INTERRUPT winner {} is hostile to you by its aggression (AD3).", kTag, Name(a));
				}
			}
		if (!hostile) {
			auto* r = winners.empty() ? nullptr : RE::TESForm::LookupByID<RE::Actor>(winners.front());
			SKSE::log::info("{} INTERRUPT rescued by {} (not hostile to you) (AA6).", kTag, Name(r));
			PartyUpHurt(a_pc, "rescued by the third party");
			return;
		}
		SKSE::log::info("{} INTERRUPT: the victors are gone - {} hostile winner(s) take over the encounter (AA6).", kTag, winners.size());
		ClearInterrupt("the third party replaces the victors");
		for (const auto v : g_enc.victors) SetRole(v, "");
		for (const auto b : g_enc.beasts) SetRole(b, "");   // S579: none was near, none keeps a turn
		g_enc.beasts.clear();
		g_enc.victors = winners;
		for (const auto v : winners) {
			SetRole(v, "victor");
			if (auto* wa = RE::TESForm::LookupByID<RE::Actor>(v)) SendModEvent("DeD_EncounterLock", wa, "start|victor");   // S518
		}
		g_enc.turns.clear();
		g_enc.turn = 0;
		g_enc.running = false;
		g_enc.vs.clear();
		{
			std::lock_guard lk(g_mx);
			g_enc.choices.clear();
		}
		g_enc.stage = Encounter::Stage::Deciding;
		g_enc.decideStart = Now();
		for (const auto v : g_enc.victors) {
			if (auto* a = RE::TESForm::LookupByID<RE::Actor>(v)) a->StopCombat();
			AskVictor(v, VictorCtx(v, false));
		}
	}

	// true while the interruption owns this second (UpdateEncounter does nothing else)
	bool InterruptTick(RE::PlayerCharacter* a_pc)
	{
		if (!g_encounter.load() || g_enc.friendly || g_enc.stage == Encounter::Stage::Idle) {
			if (g_int.on) ClearInterrupt("no party defeat");
			return false;
		}
		if (!g_int.on) {
			const auto third = ThirdPartyNow(a_pc);
			if (third.empty()) {
				g_int.candidateAt = 0.0f;
				return false;
			}
			if (g_int.candidateAt <= 0.0f) {   // the first check
				g_int.candidateAt = Now();
				return false;
			}
			if (Now() - g_int.candidateAt < 1.0f) return false;
			// the second check: interrupted
			g_int.on = true;
			g_int.deadline = Now() + std::clamp(Setting("time.downed"), 30.0f, 900.0f);   // S392 (user): your whole natural time down
			g_int.quietSince = 0.0f;
			std::string names;
			for (auto* a : third) {
				g_int.third.push_back(a->GetFormID());
				SetRole(a->GetFormID(), "third");
				names += (names.empty() ? "" : ", ") + Name(a);
			}
			SKSE::log::info("{} ENCOUNTER-INTERRUPTED by {} ({}): the victors break off; you stay down {:.0f} s (AA6).", kTag, names,
				third.size(), g_int.deadline - Now());
			if (g_enc.running) {   // the turn in progress stops; a robbery already done is not repeated
				const auto& cur = g_enc.turns[g_enc.turn];
				if (auto* tg = RE::TESForm::LookupByID<RE::Actor>(cur.target)) SendModEvent("DeD_EncounterInterrupted", tg, cur.action);
				if (cur.action == "rob") ++g_enc.turn;
				g_enc.running = false;
			}
			int beastsOn = 0;   // S579
			for (const auto v : EncFighters())
				if (auto* va = RE::TESForm::LookupByID<RE::Actor>(v); va && !va->IsDead()) {
					SandboxPackage(va, false);
					va->StopCombat();
					va->StartCombat(third.front());
					if (IsBeast(v)) ++beastsOn;
				}
			if (!g_enc.beasts.empty())
				SKSE::log::info("{} INTERRUPT: {} of {} creature victor(s) turn on {} too; Baka lets go of its calm (S579).", kTag, beastsOn,
					g_enc.beasts.size(), Name(third.front()));
			return true;
		}
		for (auto* a : ThirdPartyNow(a_pc))   // newcomers join the third party
			if (std::find(g_int.third.begin(), g_int.third.end(), a->GetFormID()) == g_int.third.end()) {
				g_int.third.push_back(a->GetFormID());
				SetRole(a->GetFormID(), "third");
			}
		const bool victors = AnyNear(EncFighters(), a_pc);   // S579: creature victors too
		const bool third = AnyNear(g_int.third, a_pc);
		// S392 (user: "If the fight goes on for your whole natural downed timer, I think it's fair that the party gets up, but
		// it needs to be a real fight with ongoing damage being taken by the victors ... constant damage from some source
		// that isn't actually a 3rd party ... would need to be guarded against"): a real fight = in the last 10 s a blow on
		// a victor by a third party able to fight AND a victor's health going down. A lingering fire, a trap, a poison from
		// a dead caster or a victor's own cloak has no live attacker able to fight, so it never makes a fight real.
		static std::unordered_map<std::uint32_t, float> hpSeen;
		static float hurtAt = 0.0f, hpSampleAt = 0.0f, realAt = 0.0f;
		if (Now() - hpSampleAt >= 0.5f) {
			hpSampleAt = Now();
			for (const auto v : EncFighters())
				if (auto* va = RE::TESForm::LookupByID<RE::Actor>(v); va && !va->IsDead()) {
					const float hp = va->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth);
					if (const auto it = hpSeen.find(v); it != hpSeen.end() && hp < it->second - 0.5f) hurtAt = Now();
					hpSeen[v] = hp;
				}
		}
		const auto blows = ThirdPartyNow(a_pc);
		bool fighting = !blows.empty();   // S391: a blow on a victor in the last 10 s
		if (fighting && Now() - hurtAt < 10.0f) realAt = Now();
		const bool realFight = Now() - realAt < 10.0f;
		for (const auto id : g_int.third)
			if (auto* a = RE::TESForm::LookupByID<RE::Actor>(id); a && CanFightNow(a) && a->IsInCombat()) fighting = true;
		for (const auto id : EncFighters())
			if (auto* a = RE::TESForm::LookupByID<RE::Actor>(id); a && !a->IsDead() && a->IsInCombat()) fighting = true;
		if (!victors && !third) {
			PartyUpHurt(a_pc, "nobody of either side is left nearby");
			return true;
		}
		if (!victors) {
			ThirdPartyWins(a_pc);
			return true;
		}
		if (!third) {
			SKSE::log::info("{} INTERRUPT over: the third party is gone - the victors resume their turns (AA6).", kTag);
			ClearInterrupt("the third party is gone");
			for (const auto v : EncFighters())
				if (auto* va = RE::TESForm::LookupByID<RE::Actor>(v); va && !va->IsDead()) va->StopCombat();
			return false;
		}
		// S391 (user: "a few more guards to prevent you getting up until the 3rd party fight is over"; the S390 lesson: the
		// watchdog stood the party up, hurt, among live victors): with a victor alive and near, the party never gets up
		// here. A quiet fight hands the encounter back to the victors; a fight that will not end ends in the fade.
		if (!fighting) {   // the watchdog: nobody fights for 10 s
			if (g_int.quietSince <= 0.0f) g_int.quietSince = Now();
			else if (Now() - g_int.quietSince >= 10.0f) {
				SKSE::log::info("{} INTERRUPT over: nobody fought for 10 s and the victors are still here - they resume their turns, "
								"the party stays down (S391).", kTag);
				ClearInterrupt("nobody fought for 10 s");
				for (const auto v : EncFighters())
					if (auto* va = RE::TESForm::LookupByID<RE::Actor>(v); va && !va->IsDead()) va->StopCombat();
				return false;
			}
		} else {
			g_int.quietSince = 0.0f;
		}
		if (Now() >= g_int.deadline && realFight) {   // S392: a real fight lasted your whole time down - you get up, hurt
			SKSE::log::info("{} INTERRUPT: a real fight went on for your whole time down ({:.0f} s; the victors still take blows and lose "
							"health) - the party gets up, hurt (S392).", kTag, Setting("time.downed"));
			hpSeen.clear();
			PartyUpHurt(a_pc, "a real fight lasted the whole time down");
			return true;
		}
		if (Now() >= g_int.deadline) {
			if (fighting && Now() < g_int.deadline + 480.0f) return true;   // S391: still fighting - the party stays down (10 min at most)
			SKSE::log::info("{} INTERRUPT over: {} - the fade, the party is carried off; nobody gets up among the victors (S391).", kTag,
				fighting ? "the fight around you would not end" : "the hold time is over");
			ClearInterrupt("the hold time is over");
			EndEncounter("the interruption would not end");
			return true;
		}
		return true;
	}

	// ---- S389 (user: "the bandits that beat us all went back about their business leaving us where we lay. They should
	// stay nearby looking at us, ready to approach when it's their turn"): nothing held a victor between turns - DeD only
	// stopped their combat, and their own packages took them back to the camp. Now everyone who beat the party (the
	// victors, and the other people on the fight roster within 4096 units) walks up to about 6 m, stands and watches
	// until the fade starts. The one whose turn runs, anyone in a scene or in a fight, is left alone. The walk
	// (PathToReference), the stand (the DoNothing hold package) and the look (SetLookAt) are done by DeD_MCM on the
	// DeD_VictorWatch event, which also keeps the list in the save and clears it at every load.
	// ---- S392: the wake grace. After "where you fell" the player stays unseen for 2 minutes - nobody's hostility is
	// changed; the grace ends at once when the player draws a weapon or a spell, or lands a blow.
	void WakeGraceTick()
	{
		if (g_wakeGraceUntil <= 0.0f) return;
		auto* pc = RE::PlayerCharacter::GetSingleton();
		const char* why = nullptr;
		if (Now() >= g_wakeGraceUntil) why = "2 minutes passed";
		else if (pc && pc->AsActorState() && pc->AsActorState()->IsWeaponDrawn()) why = "you drew a weapon or a spell";
		if (!why) return;
		g_wakeGraceUntil = 0.0f;
		SKSE::log::info("{} WAKE-GRACE over ({}): you can be seen again (S392).", kTag, why);
	}

	// ---- S405 (user, the [REV-215] test: "One bandit was downed when my party was defeated ... Is there a way that their
	// fellows could use the help-up action on them?" - "Fix all three"): a level setting, "Fellows help their own up". Once
	// per encounter for each beaten enemy of the party (kind "enemy": one the party beat) the level is rolled (Rarely 25%,
	// Sometimes 50%, Often 75%, Very often always). On a win, the nearest watcher who is no enemy of theirs - not in their
	// turn, a scene or a fight - leaves the watch, walks over (DeD_ReviveApproach to them), kneels 3 s and helps them all
	// the way up (no time unable to fight: they won). Both then watch. It takes no turn; the helper's own turn, a scene,
	// a fight, the down ending some other way or the encounter ending stop it.
	struct FellowHelp
	{
		std::uint32_t target = 0;
		bool          kneeling = false;
		float         since = 0.0f;
		float         lastPath = -100.0f;
		float         bestDist = 1.0e9f;
		float         bestAt = 0.0f;
	};
	std::unordered_map<std::uint32_t, FellowHelp> g_fellowHelp;     // helper -> state (game thread)
	std::unordered_set<std::uint32_t>             g_fellowRolled;   // beaten enemies whose roll is done this encounter
	std::unordered_set<std::uint32_t>             g_fellowWon;      // rolled and won, waiting for a free helper
	std::unordered_set<std::uint32_t>             g_fellowUp;       // helped up this encounter: they watch too

	struct VictorWatch
	{
		bool  held = false;
		float lastWalk = -100.0f;
		std::uint32_t focus = 0x14;   // S398: whom they watch - the player, or a downed companion
		int   slot = -1;              // S405: their place on the ring around the focus
		std::uint32_t sentFocus = 0;  // S405: the ring last asked for (focus, slot)
		int   sentSlot = -1;
		// S504 (a tester's report: a victor reached the watch and spun in place): walk, then settle - one control at a
		// time. While walking only the keep-offset steers them; once at the place, stood still near the ring, or out of
		// time, "settle" clears it and the stand-still hold alone keeps them. Asked again only when the focus moves.
		bool  settled = false;
		RE::NiPoint3 settledFocusAt{};   // where the focus was when they settled
		RE::NiPoint3 lastPos{};          // for "stood still"
		float stillSince = -1.0f;
		int   farAsks = 0;               // re-asks while stuck far off (3 at most)
		float traceAt = -100.0f;         // WATCH-TRACE (log only)
		float lastHeading = 0.0f;
		// S529: is the walk going anywhere?
		RE::NiPoint3 stepPos{};
		float stepHeading = 0.0f;
		float stillFor = 0.0f, turnFor = 0.0f, stepAt = -1.0f;
		bool  gaveUp = false;            // stands where the walk broke off: walks again only when the focus moves far
	};
	std::unordered_map<std::uint32_t, VictorWatch> g_watch;

	void VictorWatchOff(std::uint32_t a_id, const char* a_why)
	{
		const auto it = g_watch.find(a_id);
		if (it == g_watch.end()) return;
		g_watch.erase(it);
		if (auto* a = RE::TESForm::LookupByID<RE::Actor>(a_id)) {
			SendModEvent("DeD_VictorWatch", a, "off");
			SKSE::log::info("{} WATCH {}: released ({}) (S389).", kTag, Name(a), a_why);
		}
	}

	void VictorWatchClear(const char* a_why)
	{
		if (g_watch.empty()) return;
		SKSE::log::info("{} WATCH: all {} released ({}) (S389).", kTag, g_watch.size(), a_why);
		g_watch.clear();
		if (auto* pc = RE::PlayerCharacter::GetSingleton()) SendModEvent("DeD_VictorWatch", pc, "clear");
	}

	void FellowHelpStop(std::uint32_t a_helper, FellowHelp& a_h, const char* a_why)
	{
		if (auto* a = RE::TESForm::LookupByID<RE::Actor>(a_helper)) {
			if (a_h.kneeling) StopKneel(a);
			SKSE::log::info("{} FELLOW-HELP {}: stops helping {} ({}) (S405).", kTag, Name(a), Name(RE::TESForm::LookupByID<RE::Actor>(a_h.target)), a_why);
		}
	}

	void FellowHelpReset(const char* a_why)
	{
		for (auto& [id, h] : g_fellowHelp) FellowHelpStop(id, h, a_why);
		if (!g_fellowHelp.empty() || !g_fellowUp.empty() || !g_fellowRolled.empty())
			SKSE::log::info("{} FELLOW-HELP reset ({}): {} helping, {} helped up, {} rolled (S405).", kTag, a_why, g_fellowHelp.size(), g_fellowUp.size(), g_fellowRolled.size());
		g_fellowHelp.clear();
		g_fellowRolled.clear();
		g_fellowWon.clear();
		g_fellowUp.clear();
	}

	void FellowHelpTick()
	{
		static float next = 0.0f;
		if (!g_api || Now() < next) return;
		next = Now() + 0.5f;
		auto* pc = RE::PlayerCharacter::GetSingleton();
		const bool encounter = g_enc.stage != Encounter::Stage::Idle && !g_enc.friendly && !g_int.on && pc && !pc->IsDead();
		if (!encounter) {
			if (!g_fellowHelp.empty() || !g_fellowWon.empty()) FellowHelpReset("the encounter is over");
			return;
		}
		std::unordered_set<std::uint32_t> acting;
		if (g_enc.running && g_enc.turn < g_enc.turns.size())
			for (const auto v : g_enc.turns[g_enc.turn].victors) acting.insert(v);
		// step each helper
		for (auto it = g_fellowHelp.begin(); it != g_fellowHelp.end();) {
			auto* a = RE::TESForm::LookupByID<RE::Actor>(it->first);
			auto& h = it->second;
			auto* t = RE::TESForm::LookupByID<RE::Actor>(h.target);
			const char* why = nullptr;
			if (!a || a->IsDead() || a->IsDisabled()) why = "the helper is gone";
			else if (acting.contains(it->first)) why = "their own turn";
			else if (a->IsInCombat()) why = "a fight";
			else if (InScene(a)) why = "a scene";
			else if (!t || t->IsDead() || g_api->GetPhase(h.target) != DeDDowned::Phase::Downed) why = "the one they went to is no longer down";
			else if (InScene(t)) why = "the one they went to is in a scene";
			if (why) {
				FellowHelpStop(it->first, h, why);
				if (t && !t->IsDead() && g_api->GetPhase(h.target) == DeDDowned::Phase::Downed) g_fellowWon.insert(h.target);   // another may go
				it = g_fellowHelp.erase(it);
				continue;
			}
			const float d = a->GetDistance(t);
			if (!h.kneeling) {
				if (d <= kReviveReach + 20.0f) {
					h.kneeling = true;
					h.since = Now();
					if (g_kneelIdle && a->GetActorRuntimeData().currentProcess) a->GetActorRuntimeData().currentProcess->PlayIdle(a, g_kneelIdle, t);
					SKSE::log::info("{} FELLOW-HELP {}: beside {}, kneels (S405).", kTag, Name(a), Name(t));
				} else {
					if (d < h.bestDist - 50.0f) {
						h.bestDist = d;
						h.bestAt = Now();
					}
					if (Now() - h.bestAt > 20.0f) {
						FellowHelpStop(it->first, h, std::format("stuck {:.0f} units away", d).c_str());
						it = g_fellowHelp.erase(it);
						continue;
					}
					if (Now() - h.lastPath > 6.0f) {   // PathToReference gives up when interrupted: asked again
						h.lastPath = Now();
						SendModEvent("DeD_ReviveApproach", a, std::to_string(static_cast<std::int32_t>(h.target)));
					}
				}
			} else if (Now() - h.since >= 3.0f) {
				StopKneel(a);
				g_api->Recover(h.target, true);
				t->StopCombat();
				g_fellowUp.insert(h.target);
				Narrate("ded_fellow_helpup", std::format("{} helps {} back to their feet.", NameOf(a), NameOf(t)), a, t);   // draft (register 125)
				SKSE::log::info("{} FELLOW-HELP {}: helped {} all the way up - both watch now (S405).", kTag, Name(a), Name(t));
				it = g_fellowHelp.erase(it);
				continue;
			}
			++it;
		}
		// roll for each beaten enemy of the party, once per encounter
		const int lvl = Level("encounter.fellowhelp");
		if (lvl <= 0 || g_testQuiet || Now() - g_enc.decideStart < 10.0f) return;
		std::vector<RE::Actor*> beaten;
		if (auto* pl = RE::ProcessLists::GetSingleton())
			pl->ForEachHighActor([&](RE::Actor* a) {
				if (a && !a->IsDead() && !IsCompanion(a) && IsHumanoid(a) && g_api->GetPhase(a->GetFormID()) == DeDDowned::Phase::Downed &&
					KindOf(a->GetFormID()) == "enemy" && a->GetDistance(pc) <= 4096.0f)
					beaten.push_back(a);
				return RE::BSContainer::ForEachResult::kContinue;
			});
		static constexpr int kChance[] = { 0, 25, 50, 75, 100 };
		for (auto* b : beaten) {
			const auto bid = b->GetFormID();
			if (!g_fellowRolled.contains(bid)) {
				g_fellowRolled.insert(bid);
				const int roll = std::uniform_int_distribution<int>(0, 99)(g_rng);
				const bool won = roll < kChance[lvl];
				SKSE::log::info("{} FELLOW-HELP roll for {}: {} vs {}% -> {} (S405).", kTag, Name(b), roll, kChance[lvl], won ? "a fellow may help them up" : "left down");
				if (won) g_fellowWon.insert(bid);
			}
			if (!g_fellowWon.contains(bid) || InScene(b)) continue;
			bool taken = false;
			for (const auto& [hid, h] : g_fellowHelp)
				if (h.target == bid) taken = true;
			if (taken) continue;
			RE::Actor* best = nullptr;
			float bd = 3000.0f;
			for (const auto& [wid, w] : g_watch) {
				auto* a = RE::TESForm::LookupByID<RE::Actor>(wid);
				if (!a || a->IsDead() || acting.contains(wid) || g_fellowHelp.contains(wid) || a->IsInCombat() || InScene(a)) continue;
				if (a->IsHostileToActor(b) || b->IsHostileToActor(a)) continue;   // their own side only
				if (const float dd = a->GetDistance(b); dd < bd) {
					bd = dd;
					best = a;
				}
			}
			if (!best) continue;   // nobody free now: tried again next time
			g_fellowWon.erase(bid);
			VictorWatchOff(best->GetFormID(), "goes to help a fellow up");
			auto& h = g_fellowHelp[best->GetFormID()];
			h.target = bid;
			h.bestAt = Now();
			SKSE::log::info("{} FELLOW-HELP {}: leaves the watch to help {} up ({:.0f} units away) (S405).", kTag, Name(best), Name(b), bd);
		}
	}

	// S529: a line-of-sight ray for an actor's move (its own body is ignored); the hit fraction, 1 = nothing in the way
	float SpotRay(RE::Actor* a_who, const RE::NiPoint3& a_from, const RE::NiPoint3& a_to)
	{
		auto* cell = a_who->GetParentCell();
		auto* world = cell ? cell->GetbhkWorld() : nullptr;
		if (!world) return 0.0f;   // unknown = not clear
		const float sc = RE::bhkWorld::GetWorldScale();
		RE::bhkPickData pick;
		pick.rayInput.from = RE::hkVector4(a_from.x * sc, a_from.y * sc, a_from.z * sc, 0.0f);
		pick.rayInput.to = RE::hkVector4(a_to.x * sc, a_to.y * sc, a_to.z * sc, 0.0f);
		RE::CFilter own{};
		a_who->GetCollisionFilterInfo(own);
		pick.rayInput.filterInfo.filter = (own.filter & 0xFFFF0000) | static_cast<std::uint32_t>(RE::COL_LAYER::kLOS);
		world->PickObject(pick);
		return pick.rayOutput.HasHit() ? pick.rayOutput.hitFraction : 1.0f;
	}

	// S529 (the user: "if the NPC is interrupted in it's pathing, it should just teleport to the circle location if that spot is
	// clear. If there is an object in that location, then they can stand where they are"): why the spot cannot be used, nullptr =
	// clear. a_spot comes in at the focus's height and goes out on the ground there. From the one they watch outwards: an open
	// line at chest height, ground all the way without a step or a drop, room for a body on it, nobody standing there.
	const char* SpotBlocked(RE::Actor* a_who, RE::Actor* a_focus, RE::NiPoint3& a_spot)
	{
		if (!a_who->Is3DLoaded() || !a_focus->Is3DLoaded()) return "not loaded";
		if (auto* st = a_who->AsActorState(); a_who->IsInRagdollState() || (st && st->GetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal))
			return "not used - they are sitting, lying or knocked down";
		auto* wc = a_who->GetParentCell();
		auto* fc = a_focus->GetParentCell();
		if (!wc || !fc || (wc != fc && (wc->IsInteriorCell() || fc->IsInteriorCell()))) return "another place";
		const auto fp = a_focus->GetPosition();
		const auto floorAt = [&](float x, float y, float z, float& a_out) {
			const RE::NiPoint3 top{ x, y, z + 70.0f }, low{ x, y, z - 90.0f };
			const float f = SpotRay(a_who, top, low);
			if (f >= 1.0f || f <= 0.0f) return false;
			a_out = top.z - 160.0f * f;
			return true;
		};
		float z = fp.z;
		constexpr int kSteps = 8;
		for (int i = 1; i <= kSteps; ++i) {
			const float k = static_cast<float>(i) / kSteps;
			const float x = fp.x + (a_spot.x - fp.x) * k, y = fp.y + (a_spot.y - fp.y) * k;
			float g = 0.0f;
			if (!floorAt(x, y, z, g)) return "no ground on the way";
			if (std::abs(g - z) > 40.0f) return "a step, a drop or an object on the way";
			const float px = fp.x + (a_spot.x - fp.x) * (k - 1.0f / kSteps), py = fp.y + (a_spot.y - fp.y) * (k - 1.0f / kSteps);
			if (SpotRay(a_who, { px, py, z + 75.0f }, { x, y, g + 75.0f }) < 1.0f) return "a wall or an object on the way";
			z = g;
		}
		a_spot.z = z;
		for (int i = 0; i < 8; ++i) {   // room for a body: rays in from the edge and out again, knee and chest high
			const float r = static_cast<float>(i) * 0.785398f;
			for (const float h : { 35.0f, 90.0f }) {
				const RE::NiPoint3 c{ a_spot.x, a_spot.y, z + h }, e{ a_spot.x + 45.0f * std::sin(r), a_spot.y + 45.0f * std::cos(r), z + h };
				if (SpotRay(a_who, e, c) < 1.0f || SpotRay(a_who, c, e) < 1.0f) return "an object is there";
			}
		}
		bool taken = false;
		const auto occupies = [&](RE::Actor* a) {
			if (!a || a == a_who || a->IsDisabled()) return;
			const auto ap = a->GetPosition();
			if (std::hypot(ap.x - a_spot.x, ap.y - a_spot.y) < 70.0f && std::abs(ap.z - z) < 120.0f) taken = true;
		};
		occupies(RE::PlayerCharacter::GetSingleton());
		if (auto* pl = RE::ProcessLists::GetSingleton())
			pl->ForEachHighActor([&](RE::Actor* a) {
				occupies(a);
				return taken ? RE::BSContainer::ForEachResult::kStop : RE::BSContainer::ForEachResult::kContinue;
			});
		return taken ? "somebody is there" : nullptr;
	}

	void VictorWatchTick()
	{
		static float next = 0.0f;
		if (!g_api || Now() < next) return;
		next = Now() + 0.25f;   // S529: was 0.5 - a broken walk is seen within a second
		auto* pc = RE::PlayerCharacter::GetSingleton();
		const bool encounter = g_enc.stage != Encounter::Stage::Idle && !g_enc.friendly && !g_int.on && !g_tie.waiting;   // S432
		const bool linger = g_after.stage == 3 || g_after.stage == 4;
		std::unordered_set<std::uint32_t> want;
		if (pc && !pc->IsDead() && (encounter || linger) && Setting("encounter.watch") >= 0.5f && !g_testQuiet) {
			std::vector<std::uint32_t> ids = encounter ? g_enc.victors : g_after.victors;
			// S519 (the S518 kit runs: a wolf waiting its turn wandered 9783 units off and its turn on the player was skipped;
			// the user: "The ring method should work with any creature that's involved in a defeat encounter"): the creature
			// victors keep a ring place too - KeepOffsetFromActor + the stand package + the look work on any skeleton
			std::unordered_set<std::uint32_t> beastIds;
			if (encounter)
				for (const auto b : g_enc.beasts) {
					ids.push_back(b);
					beastIds.insert(b);
				}
			for (const auto id : RosterNow()) ids.push_back(id);
			for (const auto id : g_fellowUp) ids.push_back(id);   // S405: helped up by a fellow - they watch too
			std::unordered_set<std::uint32_t> acting;
			if (encounter && g_enc.running && g_enc.turn < g_enc.turns.size())
				for (const auto v : g_enc.turns[g_enc.turn].victors) acting.insert(v);
			for (const auto id : ids) {
				if (want.size() >= 12 || acting.contains(id) || g_fellowHelp.contains(id) || want.contains(id)) continue;
				auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
				if (!a || a->IsDead() || a->IsDisabled() || IsCompanion(a) || (!IsHumanoid(a) && !beastIds.contains(id)) || a->IsInCombat() || InScene(a)) continue;
				if (beastIds.contains(id) && !g_watch.contains(id))
					SKSE::log::info("{} WATCH {}: a creature victor keeps a ring place until its turn (S519).", kTag, Name(a));
				if (g_api->GetPhase(id) != DeDDowned::Phase::None || a->GetDistance(pc) > 4096.0f) continue;
				want.insert(id);
			}
		}
		// S392 the leash (in place of the S391 calm): during the encounter a victor fighting someone who is neither the party
		// nor a proven third party (one who hit a victor) - a rabbit, a captive, a passer-by - is called off (StopCombat, at
		// most every 5 s each). Nobody's aggression or hostility is changed.
		if (encounter && pc) {
			static std::unordered_map<std::uint32_t, float> leashAt;
			const auto third = ThirdPartyNow(pc);
			for (const auto v : g_enc.victors) {
				auto* a = RE::TESForm::LookupByID<RE::Actor>(v);
				if (!a || a->IsDead() || !a->IsInCombat() || InScene(a)) continue;
				const auto ct = a->GetActorRuntimeData().currentCombatTarget.get();
				if (!ct || ct.get() == pc || IsCompanion(ct.get()) || std::find(third.begin(), third.end(), ct.get()) != third.end()) continue;
				if (g_int.on && std::find(g_int.third.begin(), g_int.third.end(), ct->GetFormID()) != g_int.third.end()) continue;
				if (Now() - leashAt[v] < 5.0f) continue;
				leashAt[v] = Now();
				a->StopCombat();
				SKSE::log::info("{} LEASH {}: called off {} - not the party, never struck a victor (S392).", kTag, Name(a), Name(ct.get()));
			}
		}
		std::vector<std::uint32_t> drop;
		for (const auto& [id, w] : g_watch)
			if (!want.contains(id)) drop.push_back(id);
		for (const auto id : drop)
			VictorWatchOff(id, !(encounter || linger) ? "the encounter is over" : "their turn, a scene, a fight or gone");
		// S398 (user: "I'd like some victors to stand around your defeated companions too. Most to the player, but a few to
		// companions"): every third watcher (one at least, when two or more watch) stands by a downed companion of the
		// defeat instead, the companions taken in turn; the rest by the player. A watcher keeps its choice while it
		// watches; one whose companion is up again goes back to the player.
		std::vector<std::uint32_t> comps;
		if (encounter || linger) {
			for (const auto& [key, cid] : g_enc.targets)
				if (auto* c = RE::TESForm::LookupByID<RE::Actor>(cid); c && c != pc && !c->IsDead() && IsCompanion(c) &&
					g_api->GetPhase(cid) == DeDDowned::Phase::Downed) comps.push_back(cid);
			for (const auto cid : g_after.held)
				if (std::find(comps.begin(), comps.end(), cid) == comps.end()) comps.push_back(cid);
		}
		const auto focusOk = [&](std::uint32_t f) { return f == 0x14 || std::find(comps.begin(), comps.end(), f) != comps.end(); };
		int byComp = 0;
		for (const auto& [wid, ww] : g_watch)
			if (want.contains(wid) && ww.focus != 0x14 && focusOk(ww.focus)) ++byComp;
		const int wantComp = comps.empty() ? 0 : std::max(want.size() >= 2 ? 1 : 0, static_cast<int>(want.size()) / 3);
		for (const auto id : want) {
			auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
			const bool fresh = !g_watch.contains(id);
			auto& w = g_watch[id];
			if (!focusOk(w.focus)) {
				w.focus = 0x14;
				w.held = false;
				w.lastWalk = -100.0f;
				w.slot = -1;
			}
			if (fresh && byComp < wantComp) {
				w.focus = comps[static_cast<std::size_t>(byComp) % comps.size()];
				++byComp;
			}
			auto* f = RE::TESForm::LookupByID<RE::Actor>(w.focus);
			if (!f) f = pc;
			// S405 (the [REV-215] test: the orc's scene ended at once - SexLab "Animation synchronization failed" while the
			// watchers walked up to the player, into the scene's spot): no watcher walks up to anyone any more. Each keeps a
			// place on a ring around the one it watches (KeepOffsetFromActor), 380 or 470 units out, the places spread by
			// the golden angle so any number stand apart; the place follows the focus, it is never on it, and a scene
			// there is never walked into. Asked once per place; again only when one is stuck far off for 10 s.
			if (w.slot < 0) {
				std::unordered_set<int> used;
				for (const auto& [wid, ww] : g_watch)
					if (wid != id && ww.focus == w.focus && ww.slot >= 0) used.insert(ww.slot);
				int s = 0;
				while (used.contains(s)) ++s;
				w.slot = s;
			}
			const std::string whom = f == pc ? std::string("you") : Name(f);
			const float ring = (w.slot % 2) ? 470.0f : 380.0f;
			const float deg = std::fmod(static_cast<float>(w.slot) * 137.5f, 360.0f);
			const float rad = deg * 3.14159265f / 180.0f;
			const float d = a->GetDistance(f);
			// S504: the place in the world (KeepOffsetFromActor's offset is in the focus's own frame: x right, y forward)
			const float ox = ring * std::sin(rad), oy = ring * std::cos(rad);
			const float fh = f->GetAngleZ();
			const auto fp = f->GetPosition();
			const RE::NiPoint3 place{ fp.x + ox * std::cos(fh) + oy * std::sin(fh), fp.y - ox * std::sin(fh) + oy * std::cos(fh), fp.z };
			const auto ap = a->GetPosition();
			const float dPlace = std::hypot(ap.x - place.x, ap.y - place.y);
			const bool newPlace = w.sentFocus != f->GetFormID() || w.sentSlot != w.slot;
			const bool focusMoved = w.settled && std::hypot(fp.x - w.settledFocusAt.x, fp.y - w.settledFocusAt.y) > (w.gaveUp ? 600.0f : 150.0f);   // S529: gave up once - only a long way counts
			// S529 (a player's log: the engine turned them about 90 degrees every 3 s on one spot, for up to a minute and a half):
			// a walk that does not move is broken off here, turning after 1 s, standing still after 2 s
			if (w.settled || w.stepAt < 0.0f) {
				w.stillFor = w.turnFor = 0.0f;
			} else {
				const float dt = std::min(Now() - w.stepAt, 0.5f);
				const float ah = a->GetAngleZ();
				const float turn = std::abs(std::fmod((ah - w.stepHeading) * 57.2958f + 540.0f, 360.0f) - 180.0f);
				if (std::hypot(ap.x - w.stepPos.x, ap.y - w.stepPos.y) > 24.0f * dt) {   // a slow walk is about 80 units a second
					w.stillFor = w.turnFor = 0.0f;
				} else {
					w.stillFor += dt;
					w.turnFor = turn > 12.0f * dt ? w.turnFor + dt : 0.0f;
				}
			}
			w.stepAt = Now();
			w.stepPos = ap;
			w.stepHeading = a->GetAngleZ();
			const bool farAgain = !w.settled && d > ring + 500.0f && Now() - w.lastWalk > 10.0f;
			if (newPlace || focusMoved || (farAgain && w.farAsks < 3)) {
				if (farAgain && !newPlace && !focusMoved) ++w.farAsks;
				else w.farAsks = 0;
				w.lastWalk = Now();
				w.held = false;
				w.settled = false;
				w.gaveUp = false;   // S529
				w.stillFor = w.turnFor = 0.0f;
				w.stillSince = -1.0f;
				w.lastPos = ap;
				w.sentFocus = f->GetFormID();
				w.sentSlot = w.slot;
				SendModEvent("DeD_VictorWatch", a, std::format("ring|{}|{:.0f}|{:.0f}|{:.0f}", static_cast<std::int32_t>(f->GetFormID()),
					ox, oy, std::fmod(deg + 180.0f, 360.0f)));
				const std::string why = newPlace ? std::string("takes a place") :
				                        focusMoved ? std::string("the one they watch moved - walks to the place again (S504)") :
				                                     std::format("far from the place, asked again ({} of 3, S504)", w.farAsks);
				SKSE::log::info("{} WATCH {}: {} - keeps a place {:.0f} units from {} (place {}, {:.0f} deg), {:.0f} units away now (S405).",
					kTag, Name(a), why, ring, whom, w.slot, deg, d);
			} else if (!w.settled) {
				if (std::hypot(ap.x - w.lastPos.x, ap.y - w.lastPos.y) > 25.0f) {
					w.lastPos = ap;
					w.stillSince = Now();
				} else if (w.stillSince < 0.0f) {
					w.stillSince = Now();
				}
				const bool nearRing = d <= ring + 150.0f;
				const char* why = nullptr;
				if (dPlace <= 120.0f) why = "at the place";
				else if (Now() - w.lastWalk >= 1.0f && (w.turnFor >= 1.0f || w.stillFor >= 2.0f)) {   // S529
					RE::NiPoint3 spot{ place.x, place.y, fp.z };
					const char* blocked = SpotBlocked(a, f, spot);
					const bool turning = w.turnFor >= 1.0f;
					if (!blocked) {
						a->SetPosition(spot, true);
						a->SetAngle({ a->GetAngleX(), 0.0f, std::atan2(fp.x - spot.x, fp.y - spot.y) });
						why = turning ? "turned on one spot - put at the place" : "the walk broke off - put at the place";
					} else {
						w.gaveUp = true;
						why = turning ? "turned on one spot - stays there" : "the walk broke off - stays there";
					}
					SKSE::log::info("{} WATCH-BREAK {}: {} after {:.1f} s, {:.0f} units from the place; the place is {} (S529).", kTag, Name(a),
						turning ? "turning on one spot" : "standing still", Now() - w.lastWalk, dPlace, blocked ? blocked : "clear");
				}
				if (why) {
				} else if (nearRing && Now() - w.stillSince >= 3.0f) why = "stood still near the ring";
				else if (nearRing && Now() - w.lastWalk >= 20.0f) why = "out of time near the ring";
				else if (farAgain && w.farAsks >= 3) why = "stuck far off after 3 asks - left where they stand";
				if (why) {
					w.settled = true;
					w.held = true;
					w.settledFocusAt = fp;
					SendModEvent("DeD_VictorWatch", a, std::format("settle|{}", static_cast<std::int32_t>(f->GetFormID())));
					SKSE::log::info("{} WATCH {}: settles ({}) - {:.0f} units from the place, {:.0f} from {} - stands and watches, nothing steers "
									"them now ({} watching) (S504).", kTag, Name(a), why, dPlace, d, whom, g_watch.size());
				}
			}
			if (Now() - w.traceAt >= 3.0f) {   // S504 WATCH-TRACE (log only): is anyone turning on the spot?
				const float ah = a->GetAngleZ();
				float turned = std::fmod((ah - w.lastHeading) * 57.2958f + 540.0f, 360.0f) - 180.0f;
				if (w.traceAt < 0.0f) turned = 0.0f;
				w.lastHeading = ah;
				w.traceAt = Now();
				SKSE::log::info("{} WATCH-TRACE {}: {} | {:.0f} u from the place, {:.0f} u from {} | heading {:.0f} deg (turned {:+.0f} in 3 s), "
								"{}'s heading {:.0f} deg (S504).", kTag, Name(a), w.settled ? "settled" : "walking", dPlace, d, whom,
					ah * 57.2958f, turned, whom, fh * 57.2958f);
			}
		}
	}

	// ---- S389 (your log 18:46:34 - 18:48:37: the game stood still for two minutes - a menu or the desktop - and turn 5
	// ended on its time cap in the same frame the game came back, so its scene started together with turn 6's): the
	// clocks are real time. A gap of more than 2 s between two frames moves the encounter's own clocks on by it.
	void PauseGapTick()
	{
		static float last = 0.0f;
		const float now = Now();
		const float gap = last > 0.0f ? now - last : 0.0f;
		last = now;
		if (gap < 2.0f || g_enc.stage == Encounter::Stage::Idle) return;
		g_enc.turnStart += gap;
		g_enc.decideStart += gap;
		if (g_enc.outcomeDoneAt > 0.0f) g_enc.outcomeDoneAt += gap;
		for (auto& [v, st] : g_enc.vs) st.askedAt += gap;
		if (g_int.on) g_int.deadline += gap;
		SKSE::log::info("{} PAUSE: the game stood still for {:.0f} s - the encounter's clocks move on by it (S389).", kTag, gap);
	}

	// S388 (user: "If there are no enemies left and you go down, you should not have to wait out the timer, but be careful
	// with this. I don't want to create bug in our intended combat behavior by making it possible for lulls in fights to
	// allow the player to get up."): the player comes to where they lie, with no fade and no move, only when ALL of this
	// holds for 12 s without a break (checked every 3 s; one failed check starts the 12 s again):
	//  - a party defeat with no encounter, no "after", no creature wait and no scene; nobody of the party stands near;
	//  - the fight roster of this down is known (after a load it is empty: then the timer decides, as before);
	//  - EVERYONE on it, and the one who downed the player, is dead, gone from the game, or held by DeD (downed, unable
	//    to fight, stood down). An enemy who is alive - out of sight, out of reach, fled, calmed by another mod, simply
	//    not in combat this second - keeps the player down. A lull is never enough;
	//  - nobody within 4096 units (or the encounter radius, if larger) is hostile to the party, and nobody anywhere in
	//    the loaded area is in combat with it; the player is not in combat.
	// Called only from the "nobody near" branch below (no hostile, no roster foe and no companion in reach).
	bool ComeToCheck(RE::PlayerCharacter* a_pc, float a_sinceDown)
	{
		static float clearSince = 0.0f, lastOk = 0.0f, lastLog = -100.0f;
		auto no = [&](const std::string& a_why) {
			if (clearSince > 0.0f || Now() - lastLog > 30.0f) {
				lastLog = Now();
				SKSE::log::info("{} COME-TO not now: {} (S388).", kTag, a_why);
			}
			clearSince = 0.0f;
			return false;
		};
		if (Setting("after.cometo") < 0.5f || g_testQuiet || g_tie.on) return false;   // S432: bound - the knots first
		if (KindOf(0x14) != "party" || g_creature.on || AfterActive() || InScene(a_pc) || g_int.on) return false;
		if (a_sinceDown < 12.0f) return false;
		if (a_pc->IsInCombat()) return no("you are still in combat");
		const auto roster = RosterNow();
		if (roster.empty()) return no("the fight roster of this down is not known (a load, or nobody was noted) - your timer decides");
		auto standing = [&](std::uint32_t a_id) -> RE::Actor* {
			auto* a = a_id && a_id != 0x14 ? RE::TESForm::LookupByID<RE::Actor>(a_id) : nullptr;
			if (!a || a->IsDead() || a->IsDisabled() || a->IsDeleted() || IsCompanion(a)) return nullptr;
			if (g_api->GetPhase(a_id) != DeDDowned::Phase::None || g_api->IsNonViolent(a_id)) return nullptr;
			return a;
		};
		for (const auto id : roster)
			if (auto* a = standing(id)) return no(std::format("{} of the fight is alive ({:.0f} m away)", Name(a), a->GetDistance(a_pc) / 70.0f));
		if (auto* a = standing(g_api->GetAggressor(0x14))) return no(std::format("{}, who downed you, is alive", Name(a)));
		RE::Actor* threat = nullptr;
		const float radius = std::max(Setting("encounter.radius"), 4096.0f);
		if (auto* pl = RE::ProcessLists::GetSingleton()) {
			pl->ForEachHighActor([&](RE::Actor* a) {
				if (!a || a == a_pc || !standing(a->GetFormID())) return RE::BSContainer::ForEachResult::kContinue;
				const auto ct = a->IsInCombat() ? a->GetActorRuntimeData().currentCombatTarget.get() : RE::NiPointer<RE::Actor>();
				const bool fightsParty = ct && (ct.get() == a_pc || IsCompanion(ct.get()));
				const bool hostileNear = a->GetDistance(a_pc) <= radius && (a->IsHostileToActor(a_pc) || WouldAttack(a, a_pc));
				if (fightsParty || hostileNear) {
					threat = a;
					return RE::BSContainer::ForEachResult::kStop;
				}
				return RE::BSContainer::ForEachResult::kContinue;
			});
		}
		if (threat) return no(std::format("{} is hostile and near, or fighting your party ({:.0f} m away)", Name(threat), threat->GetDistance(a_pc) / 70.0f));
		if (clearSince <= 0.0f || Now() - lastOk > 5.0f) {
			clearSince = Now();
			SKSE::log::info("{} COME-TO: everyone of the fight ({} on the roster) is dead or beaten and nobody hostile is near - checking for 12 s (S388).",
				kTag, roster.size());
		}
		lastOk = Now();
		if (Now() - clearSince < 12.0f) return false;
		clearSince = 0.0f;
		SKSE::log::info("{} COME-TO: it held for 12 s - you come to where you lie, hurt, no fade ({} on the roster, {:.0f} s after the down) (S388).",
			kTag, roster.size(), a_sinceDown);
		HistEnd("Nobody who fought you was left standing. You came round where you lay.");   // draft (register 117)
		std::vector<std::uint32_t> comps;
		{
			std::lock_guard lk(g_mx);
			for (const auto& [id, at] : g_downAt)
				if (id != 0x14) comps.push_back(id);
		}
		for (const auto id : comps)
			if (auto* c = RE::TESForm::LookupByID<RE::Actor>(id); c && !c->IsDead() && IsCompanion(c) && g_api->GetPhase(id) == DeDDowned::Phase::Downed) {
				SKSE::log::info("{} COME-TO: {} gets up with you (S388).", kTag, Name(c));
				g_api->Recover(id, true);
			}
		g_api->Recover(0x14, true);
		ApplyWound(a_pc);
		auto* av = a_pc->AsActorValueOwner();
		const float max = av->GetPermanentActorValue(RE::ActorValue::kHealth), cur = av->GetActorValue(RE::ActorValue::kHealth);
		if (cur < max * 0.3f) av->RestoreActorValue(RE::ActorValue::kHealth, max * 0.3f - cur);
		return true;
	}

	void UpdateEncounter()
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!player) return;
		const bool down = g_api->GetPhase(player->GetFormID()) == DeDDowned::Phase::Downed && !player->IsDead();
		if (g_enc.stage == Encounter::Stage::Idle) {
			if (g_bakaUpgraded.exchange(false) && g_enc.tried) {   // S398: "a baka down - no encounter" no longer holds
				g_enc.tried = false;
				SKSE::log::info("{} ENCOUNTER: the Baka down became a party defeat - DeD looks for an encounter (S398).", kTag);
			}
			if (!down) {
				g_enc.tried = false;
				FightHold(false, "you are no longer down");   // S381 AE4
				return;
			}
			float since = 0.0f;
			{
				std::lock_guard lk(g_mx);
				if (const auto it = g_downAt.find(player->GetFormID()); it != g_downAt.end()) since = Now() - it->second;
				else since = 99.0f;
			}
			static float retryAt = 0.0f;   // S381 AE3
			if (!g_enc.tried && since >= 3.0f && Now() >= retryAt && !InScene(player)) {   // S359: not while a scene (e.g. Baka's) holds the player
				if (const auto kind = KindOf(player->GetFormID()); kind == "baka" || kind == "other") {   // S374 AA10
					g_enc.tried = true;
					SKSE::log::info("{} ENCOUNTER: a {} down - {}, no encounter (AA10).", kTag, kind,
						kind == "baka" ? "Baka's options" : "the other mod's rules");
					return;
				}
				// S352 (spec 15): the encounter waits until the fight is lost; companions still up may heal the player
				const auto f = Fight(player);
				const bool resist = Setting("companions.resist") >= 0.5f;
				if (!f.hostiles.empty() && !f.companionsUp.empty() && resist) {
					FightHold(f.companionFighting, f.companionFighting ? "a companion still fights for you" : "no companion is fighting");   // S381 AE4
					ReviveConsider(player, f);   // S363 R1: replaces the remote heal
					return;
				}
				FightHold(false, "the fight is decided");   // S381 AE4
				// S369 Y1 belt: "won" must hold for 3 s (two checks) before the companions act on it
				static float wonSince = 0.0f;
				if (f.hostiles.empty() && !f.companionsUp.empty()) {
					if (wonSince <= 0.0f) {
						wonSince = Now();
						SKSE::log::info("{} FIGHT looks won - checking again in 3 s before the companions act (Y1).", kTag);
						return;
					}
					if (Now() - wonSince < 3.0f) return;
				}
				wonSince = 0.0f;
				g_enc.tried = true;
				// S381 AE1 / AE3: with nobody of yours standing, the ones who fought you and still stand near are the
				// victors, hostile this second or not; and when nothing starts DeD looks again every 3 s
				static float nobodyLog = -100.0f;
				if (!f.hostiles.empty() || (f.companionsUp.empty() && !f.foes.empty())) {
					static float rosterLog = -100.0f;   // S388 B4: every 3 s without SkyrimNet's decision API
					if (f.hostiles.empty() && Now() - rosterLog > 30.0f) {
						rosterLog = Now();
						SKSE::log::info("{} ENCOUNTER: nobody is hostile this second, {} from the fight roster stand near - they are the victors (AE1).",
							kTag, f.foes.size());
					}
					if (g_skyrimNet) StartEncounter(player);
					if (g_enc.stage == Encounter::Stage::Idle && !g_creature.on && !AfterActive()) {   // nothing started
						g_enc.tried = false;
						retryAt = Now() + 3.0f;
					}
				} else if (!f.companionsUp.empty()) {
					StartCompanions(player, f.companionsUp);
				} else {
					g_enc.tried = false;
					retryAt = Now() + 3.0f;
					if (ComeToCheck(player, since)) return;   // S388
					if (Now() - nobodyLog > 30.0f) {
						nobodyLog = Now();
						SKSE::log::info("{} DOWNED: nobody near - DeD looks again every 3 s until your timer (AE3).", kTag);
					}
				}
			}
			return;
		}
		if (!down) {
			// S374 AA1 (test of [S369b]: Baka's Release stood the player up mid-encounter, the encounter ended and the fight
			// restarted): while the roster holds the player, a stand-up DeD did not make puts them back down (3 at most)
			if (!player->IsDead() && RoleOf(player->GetFormID()) == "party" && g_redowns < 3) {
				++g_redowns;
				SKSE::log::info("{} ENCOUNTER-HOLD re-down {}: up mid-encounter without DeD ({} of 3) (AA1).", kTag, Name(player), g_redowns);
				g_api->DownActor(player->GetFormID(), g_api->GetAggressor(player->GetFormID()), "lethal");
				return;
			}
			EndEncounter(player->IsDead() ? "the player died" : "the player is no longer down");
			return;
		}
		if (g_esc.on) return;   // S583: you are breaking free - no new turn, no end
		if (InterruptTick(player)) return;   // S374 AA6
		if (g_enc.stage == Encounter::Stage::Deciding) {
			std::size_t answered = 0;
			{
				std::lock_guard lk(g_mx);
				for (const auto& [v, c] : g_enc.choices)
					if (c.done) ++answered;
			}
			if (answered >= g_enc.victors.size() || Now() - g_enc.decideStart > 25.0f) PlanTurns();
			return;
		}
		TakeAgainAnswers();
		SaleTick();   // S444b
		// Running: no turn in progress -> the next queued one, else wait for keep-going answers, else the end
		if (!g_enc.running) {
			if (InScene(player)) return;   // S359: a scene the encounter did not start: no new turn and no end until it is over
			if (g_enc.turn < g_enc.turns.size()) StartTurn();
			if (g_turnWaiting) return;   // S376 AB5: a turn waits for its victors to finish fighting
			if (!g_enc.running && !AnyPending()) {
				if (g_tie.on || g_tie.asking) {   // S432: they are done with you, but you are still bound - no fade yet
					if (g_tie.on && !g_bound.started && BoundStart(player)) return;   // S444: first the extra turns
					if (!g_sales.empty()) return;   // S444b: a sale is coming - no fade
					if (!g_tie.waiting) {
						g_tie.waiting = true;
						g_bound.lastAt = Now();
						SKSE::log::info("{} TIE: the victors have had their turns and you are bound - they drift off; everything fades in {:.0f} min unless you get loose (S432, S444).",
							kTag, std::clamp(Setting("tie.wait"), 1.0f, 10.0f));
					}
					// S444: the wait counts only while the game runs (no pause, no menu)
					auto* ui = RE::UI::GetSingleton();
					const float dt = Now() - g_bound.lastAt;
					g_bound.lastAt = Now();
					if (dt > 0.0f && dt < 1.0f && !(ui && ui->GameIsPaused()) && !g_tie.asking) g_bound.waited += dt;
					if (!g_tie.on || g_tie.asking || g_bound.waited < std::clamp(Setting("tie.wait"), 1.0f, 10.0f) * 60.0f) return;
					if (!g_bound.logged) {
						g_bound.logged = true;
						SKSE::log::info("{} TIE fade: bound {:.0f} s after the last turn, not loose, not sold - the encounter ends as usual (S444).", kTag, g_bound.waited);
						HistAct("they left you bound until everything went dark");   // draft (register 135)
					}
				}
				if (!g_sales.empty()) return;   // S444b: a bound companion's sale is coming - the encounter waits for it
				// S374 26.4: the last victor finishes speaking first (no beat for 4 s and nobody busy), at most 20 s
				static float waitStart = 0.0f;
				if (waitStart <= 0.0f) waitStart = Now();
				bool busy = false;
				if (PublicIsActorBusy)
					for (const auto v : g_enc.victors)
						if (PublicIsActorBusy(v)) busy = true;
				const bool quiet = Now() - g_lastBeatAt >= 4.0f && !busy;
				if (!quiet && Now() - waitStart < 20.0f) return;
				SKSE::log::info("{} ENCOUNTER: the victors are done{} (26.4).", kTag, quiet ? " and quiet" : " (20 s cap)");
				waitStart = 0.0f;
				EndEncounter("every turn done");
			}
			return;
		}
		const auto& cur = g_enc.turns[g_enc.turn];
		auto* target = RE::TESForm::LookupByID<RE::Actor>(cur.target);
		const bool inScene = target && InScene(target);
		if (inScene) g_enc.sceneSeen = true;
		const float t = Now() - g_enc.turnStart;
		const char* why = nullptr;
		if (cur.action != "sex") {   // S349 / S351: timed turns
			if (t > TurnLength(cur.action)) why = "done";
			else if (g_enc.outcomeDoneAt > 0.0f && Now() - g_enc.outcomeDoneAt >= 6.0f) why = "its outcome is done";   // S377 AC4 (b)
			if (!why && g_enc.beatWaits && t > 10.0f) {   // S377 AC4: Baka never said what it applied - the general line
				g_enc.beatWaits = false;
				auto* v = cur.victors.empty() ? nullptr : RE::TESForm::LookupByID<RE::Actor>(cur.victors.front());
				if (v && target) {
					const std::string line = cur.action == "tattoo" ? std::format("{} marks the beaten {} with ink and mocks them.", NameOf(v), NameOf(target)) :
					                                                  std::format("{} paints the beaten {}'s face and mocks them.", NameOf(v), NameOf(target));
					Beat(("speak." + cur.action).c_str(), "ded_downed_beat", g_enc.beatPrefix.empty() ? line : g_enc.beatPrefix + " " + line, v, target, "a victor's turn");
				}
			}
			if (!why && !g_enc.gloated && t >= 10.0f && Now() - g_lastBeatAt >= 10.0f && !inScene) {   // S377 AC4 (c): a quiet turn
				auto* v = cur.victors.empty() ? nullptr : RE::TESForm::LookupByID<RE::Actor>(cur.victors.front());
				const bool busy = v && PublicIsActorBusy && PublicIsActorBusy(v->GetFormID());
				if (v && target && !v->IsDead() && !busy) {
					g_enc.gloated = true;
					Beat("speak.gloat", "ded_downed_gloat", std::format("{} gloats over the beaten {}, taunting and threatening them.", NameOf(v), NameOf(target)),
						v, target, "the turn went quiet");   // draft (register 106)
				}
			}
		} else if (g_enc.sceneSeen && !inScene) why = "scene over";
		else if (!g_enc.sceneSeen && t > (g_enc.curStruggle ? 90.0f : (cur.beast ? 30.0f : 15.0f))) why = "no scene started";   // S363 flow: the struggle first; S515: 30 s for a creature's scene
		if (!g_enc.endNow.empty()) why = g_enc.endNow.c_str();
		else if (t > Setting("encounter.turncap")) why = "turn time cap";
		if (why) {
			SKSE::log::info("{} ENCOUNTER turn {} ({}) ends ({}, {:.0f} s).", kTag, g_enc.turn + 1, cur.action, why, t);
			const auto ended = cur;
			const bool escaped = g_enc.endNow == "the victim won the struggle";
			if (ended.action == "sex" && g_enc.sceneSeen) {   // S377 the defeat history (draft, register 106)
				std::vector<std::string> ns;
				for (const auto v : ended.victors)
					if (auto* va = RE::TESForm::LookupByID<RE::Actor>(v)) ns.push_back(NameOf(va));
				HistAct(std::format("{} took {} by force", HistJoin(nlohmann::json(ns)), HistWho(target)));
			}
			g_enc.running = false;
			++g_enc.turn;
			if (escaped && ended.victors.size() > 1) {   // S363 V4
				EncTurn rest{ {}, ended.target, ended.action };
				rest.beast = ended.beast;   // S515
				for (const auto v : ended.victors)
					if (!g_enc.blocked.contains(PairKey(v, ended.target))) rest.victors.push_back(v);
				if (!rest.victors.empty()) {
					g_enc.turns.insert(g_enc.turns.begin() + static_cast<std::ptrdiff_t>(g_enc.turn), rest);
					SKSE::log::info("{} ENCOUNTER: the struggle was won against one victor - {} other victor(s) of that turn get it back (V4).", kTag, rest.victors.size());
				}
			}
			if (ended.beast) {   // S515: a creature has had its turn - no keep-going ask (no LLM)
			} else if (g_bound.started) {   // S444: the bound stretch - only the extra turns
				for (const auto v : ended.victors) BoundAsk(v);
			} else if (Setting("encounter.keepgoing") >= 0.5f && ended.action != "rob") {
				for (const auto v : ended.victors) AskAgain(v);
			}
			if (g_enc.turn < g_enc.turns.size()) StartTurn();
		}
	}

	// S363 (log only): for 6 s after a lethal call or a bleedout entry, sample the actor every 0.2 s (per frame check)
	void DiagWatchTick()
	{
		std::vector<std::pair<std::uint32_t, float>> due;
		{
			std::lock_guard lk(g_diagMx);
			if (g_diagWatch.empty()) return;
			const float now = Now();
			for (auto it = g_diagWatch.begin(); it != g_diagWatch.end();) {
				if (now - it->second > 6.0f) {
					g_diagLast.erase(it->first);
					it = g_diagWatch.erase(it);
					continue;
				}
				auto& last = g_diagLast[it->first];
				if (now - last >= 0.2f) {
					last = now;
					due.emplace_back(it->first, now - it->second);
				}
				++it;
			}
		}
		for (const auto& [id, t] : due) {
			auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
			if (!a) continue;
			bool posed = false;
			{
				std::lock_guard lk(g_mx);
				posed = g_posed.contains(id);
			}
			SKSE::log::info("{} DIAG WATCH {} +{:.1f}s phase={} posed={} | {}", kTag, Name(a), t,
				static_cast<int>(g_api->GetPhase(id)), posed, DiagState(a));
		}
	}

	// ---- S363 M5 (test 6: Ronja regenerates fast, HealRateMult 25, and the engine ended her bleedout as soon as health
	// rose - 3.6 health at +1.2 s): a downed actor's health stays at the floor every frame, so the engine never sees it
	// climb. A helper's heal (a potion handed over, Press E's potion, someone else's heal spell) is banked instead; at
	// 30% of maximum health DeD sets health to 30% and stands the actor up. Regeneration is undone at once.
	std::unordered_map<std::uint32_t, float> g_healBank;   // game thread
	std::unordered_map<std::uint32_t, float> g_healBase;   // S374 AA8: health DeD last accepted (visible healing)
	std::unordered_set<std::uint32_t>        g_healBanked; // S374 AA8: actors switched to the banked count this down
	std::unordered_set<std::uint32_t>        g_leakLogged; // S374 AA8: HEAL-LEAK logged this down
	std::unordered_map<std::uint32_t, float> g_bankLog, g_regenSum, g_floorLog;

	// S398 (user: "I want players to be able to go down and come up from pure baka downs with full health if that's what they
	// have"; the 0.6.3 feedback: "his health was reduced to zero when he went down"): a pure Baka down (kind "baka") is
	// stunned and overpowered, not injured. DeD's health hold - the floor every down was pulled to, and the 30% heal rule -
	// is for downs by a blow. The health the Baka down started with is kept; P1's buffer at the down is given back after 2 s.
	std::unordered_map<std::uint32_t, float> g_bakaHp;        // actor -> health at a Baka down (until P1's buffer is undone)
	std::unordered_set<std::uint32_t>        g_bakaHeld;      // actors whose health hold was skipped as a Baka down

	std::unordered_set<std::uint32_t> g_sceneFloorLog;   // S506: NPCs on the 5% scene floor (game thread)

	void HoldDownedFrame()
	{
		std::vector<std::uint32_t> ids;
		{
			std::lock_guard lk(g_mx);
			ids.assign(g_posed.begin(), g_posed.end());
		}
		for (const auto id : ids) {
			if (g_api->GetPhase(id) != DeDDowned::Phase::Downed || InHandback(id)) continue;
			auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
			if (!a || a->IsDead() || !a->Is3DLoaded()) continue;
			auto* av = a->AsActorValueOwner();
			const float max = av->GetPermanentActorValue(RE::ActorValue::kHealth);
			const float cur = av->GetActorValue(RE::ActorValue::kHealth);
			if (max <= 0.0f) continue;
			// S363 T3 (test 11b: a -5 tick with no attacker mid-scene took the player from 1 to -3 -> the engine's bleedout):
			// the player is held at 5% of maximum health, so small damage that gets past the hooks cannot reach 0
			// S506 (a tester: Ronja's first scene stage broke into a stumble and the bleedout fall): a downed NPC taken into a
			// scene got the same small dip under 1 point the player got in S363 T3 -> the engine's bleedout again. While
			// their turn animates or a scene has them, an NPC is held at 5% too.
			const bool sceneFloor = !a->IsPlayerRef() && (TurnAnimates(id) || InScene(a));
			const float floorHp = (a->IsPlayerRef() || sceneFloor) ? std::max(1.0f, max * 0.05f) : 1.0f;
			if (sceneFloor && !g_sceneFloorLog.contains(id)) {
				g_sceneFloorLog.insert(id);
				SKSE::log::info("{} SCENE-FLOOR {}: held at 5% ({:.0f} / {:.0f}) while the scene has them, so no dip can drop them into the bleedout fall (S506).",
					kTag, Name(a), floorHp, max);
			} else if (!sceneFloor && g_sceneFloorLog.erase(id)) {
				SKSE::log::info("{} SCENE-FLOOR {}: the scene let them go; the 1-point floor again (S506).", kTag, Name(a));
			}
			if (KindOf(id) == "baka") {   // S398: never pulled to the floor, no heal rule
				g_bakaHeld.insert(id);
				if (cur < floorHp && (a->IsPlayerRef() || IsCompanion(a))) {   // the floor still guards from below
					if (cur < 1.0f) RestoreToFloor(a);
					if (const float now = av->GetActorValue(RE::ActorValue::kHealth); now < floorHp) av->RestoreActorValue(RE::ActorValue::kHealth, floorHp - now);
				}
				if (const auto it = g_bakaHp.find(id); it != g_bakaHp.end()) {
					float since = 99.0f;
					{
						std::lock_guard lk(g_mx);
						if (const auto d = g_downAt.find(id); d != g_downAt.end()) since = Now() - d->second;
					}
					if (since >= 2.0f) {   // P1's buffer back off: the health it had
						const float target = std::max(floorHp, std::min(it->second, max));
						if (cur > target + 0.5f) {
							SelfDamage guard;
							av->DamageActorValue(RE::ActorValue::kHealth, cur - target);
						}
						SKSE::log::info("{} BAKA-DOWN health kept: {} at {:.0f} / {:.0f} (not pulled to the floor) (S398).", kTag, Name(a),
							av->GetActorValue(RE::ActorValue::kHealth), max);
						g_bakaHp.erase(it);
					}
				}
				continue;
			}
			if (g_bakaHeld.erase(id)) {   // S398: a Baka down that became a defeat - heals count from the health it has now
				g_healBase[id] = std::max(floorHp, cur);
				SKSE::log::info("{} BAKA-DOWN -> defeat: {}'s health hold starts at {:.0f} / {:.0f} (S398).", kTag, Name(a), cur, max);
			}
			if (cur < floorHp) {   // M2: never under the floor
				if (a->IsPlayerRef() || IsCompanion(a)) {
					if (cur < 1.0f) RestoreToFloor(a);
					if (const float now = av->GetActorValue(RE::ActorValue::kHealth); now < floorHp)
						av->RestoreActorValue(RE::ActorValue::kHealth, floorHp - now);
					if (cur < 1.0f && Now() - g_floorLog[id] > 2.0f) {
						g_floorLog[id] = Now();
						SKSE::log::info("{} FLOOR {}: {:.1f} -> {:.1f} (per frame) (M2 / T3).", kTag, Name(a), cur, floorHp);
					}
				}
				continue;
			}
			// S374 AA8 H3: counted heals raise health for real (the bar fills) while the pose holds them down; at 30% they
			// get up. g_healBase is the health DeD last accepted; an NPC the engine stands up below 30% switches once to
			// the banked count (health at the floor, heals added up) for the rest of this down.
			auto& base = g_healBase.try_emplace(id, floorHp).first->second;
			if (base < floorHp) base = floorHp;
			if (cur < base) base = std::max(floorHp, cur);
			const bool banked = g_healBanked.contains(id);
			const float gain = cur - (banked ? floorHp : base);
			if (gain <= 0.001f) continue;
			std::uint32_t given = g_api->GivenPotion ? g_api->GivenPotion(id) : 0;
			if (!given) given = LocalGivenPotion(id, 120.0f);   // S363 J1: Press E to Heal Followers
			const auto landed = g_healLanded.find(id);
			const bool healing = HealingActive(a, given) || (landed != g_healLanded.end() && Now() - landed->second < 1.5f);   // S374: no windows
			if (healing && !banked) {
				base = cur;
				if (!a->IsPlayerRef() && !Standing(id) && a->AsActorState() && !a->AsActorState()->IsBleedingOut() && !TurnAnimates(id) && !InScene(a) &&
					cur < max * 0.30f) {
					g_healBanked.insert(id);
					g_healBank[id] = cur - floorHp;
					SelfDamage guard;
					av->DamageActorValue(RE::ActorValue::kHealth, cur - floorHp);
					base = floorHp;
					SKSE::log::info("{} HEAL-MODE banked for {}: the engine stood them up at {:.0f}% (AA8).", kTag, Name(a), cur / max * 100.0f);
					ReposeIfHeld(id, "a heal stood them up (AA8)");
					continue;
				}
				if (cur >= max * 0.30f) {
					const bool party = a->IsPlayerRef() || IsCompanion(a);
					g_healBase.erase(id);
					SKSE::log::info("{} HEALED {}: {:.0f}% -> up (AA8) -> {}.", kTag, Name(a), cur / max * 100.0f, party ? "back in the fight" : "Recovering");
					g_api->Recover(id, party);
					if (a->IsPlayerRef()) RescueNarrate(a->As<RE::PlayerCharacter>());
					continue;
				}
				if (Now() - g_bankLog[id] > 1.0f) {
					g_bankLog[id] = Now();
					SKSE::log::info("{} HEAL-PROGRESS {}: {:.0f}% health (up at 30%) (AA8).", kTag, Name(a), cur / max * 100.0f);
				}
				continue;
			}
			if (healing) {
				const float bank = (g_healBank[id] += gain);
				if (bank >= max * 0.30f) {
					const bool party = a->IsPlayerRef() || IsCompanion(a);   // S346 (D-A62): companions too
					g_healBank.erase(id);
					// S363 N2: everything banked, not exactly 30% (a big heal keeps its overshoot); heals still running carry
					// on at their own rate once DeD stops holding health
					const float target = std::min(max, floorHp + bank);
					if (cur < target) av->RestoreActorValue(RE::ActorValue::kHealth, target - cur);
					SKSE::log::info("{} HEALED {}: {:.0f} banked -> up at {:.0f} / {:.0f} health -> {} (M5 / N2).", kTag, Name(a), bank,
						av->GetActorValue(RE::ActorValue::kHealth), max, party ? "back in the fight" : "Recovering");
					g_api->Recover(id, party);
					if (a->IsPlayerRef()) RescueNarrate(a->As<RE::PlayerCharacter>());   // S363 F8: the rescue, once it worked
					continue;
				}
				if (Now() - g_bankLog[id] > 1.0f) {
					g_bankLog[id] = Now();
					SKSE::log::info("{} HEAL-PROGRESS {}: {:.0f} / {:.0f} banked, held at the floor (M5).", kTag, Name(a), bank, max * 0.30f);
				}
			} else {   // S374 AA8 H4: the sources are stopped - anything still raising health is a leak, logged once per down
				auto& sum = g_regenSum[id];
				sum += gain;
				float since = 99.0f;
				{
					std::lock_guard lk(g_mx);
					if (const auto it = g_downAt.find(id); it != g_downAt.end()) since = Now() - it->second;
				}
				if (since < 1.5f) sum = 0.0f;   // S363 P1's buffer coming back to the floor, not a leak
				if (!g_leakLogged.contains(id) && sum > 1.0f) {
					g_leakLogged.insert(id);
					SKSE::log::info("{} HEAL-LEAK {}: +{:.1f} health with no counted heal - undone (AA8).", kTag, Name(a), sum);
					LogRegenSources(a, sum);   // S363 L4
					sum = 0.0f;
				}
			}
			SelfDamage guard;   // passes the downed shields (F3 / L1)
			av->DamageActorValue(RE::ActorValue::kHealth, gain);   // back to the floor
		}
	}

	// M3: called from the player's bleedout entry. DeD owns the fall when it already holds the player, or when its own
	// down roll downs them for it (D-M1: a roll for death is left to Respawn).
	void StartHandback(RE::Actor* a_pc)
	{
		if (g_handback.on) return;
		const auto id = a_pc->GetFormID();
		const bool held = g_api->GetPhase(id) != DeDDowned::Phase::None || g_encounter.load() || AfterActive() || Now() < g_afterGuardUntil;
		if (!held) {
			auto* by = RecentAttacker(a_pc, 30.0f);
			if (!by) {
				SKSE::log::info("{} HANDBACK no: DeD does not hold the player and there is no attacker -> Respawn (M3).", kTag);
				return;
			}
			MarkDecided(id);
			t_inHook = true;
			const auto r = Decide(a_pc, by, Health(a_pc), "engine bleedout");
			t_inHook = false;
			if (r == Lethal::Kill) {
				SKSE::log::info("{} HANDBACK no: the roll says death -> Respawn (D-M1).", kTag);
				return;
			}
		}
		g_handback = { true, false, Now() };
		SKSE::log::info("{} HANDBACK start: the engine's bleedout on the player - DeD takes them out of it before Respawn's check (M3).", kTag);
	}

	// M3, every frame while on: keep the engine's recovery allowed (Respawn sets SetNoBleedoutRecovery(true) at its
	// start), health at 30%, and once the engine has the player up, DeD's own down again at once.
	void HandbackFrame()
	{
		if (!g_handback.on) return;
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!pc || pc->IsDead()) {
			g_handback.on = false;
			return;
		}
		pc->GetActorRuntimeData().boolFlags.reset(RE::Actor::BOOL_FLAGS::kNoBleedoutRecovery);
		auto* av = pc->AsActorValueOwner();
		const float max = av->GetPermanentActorValue(RE::ActorValue::kHealth);
		const float cur = av->GetActorValue(RE::ActorValue::kHealth);
		if (max > 0.0f && cur < max * 0.3f) av->RestoreActorValue(RE::ActorValue::kHealth, max * 0.3f - cur);
		const float t = Now() - g_handback.started;
		const bool bleeding = pc->AsActorState()->IsBleedingOut();
		if (!bleeding) {
			g_handback.on = false;
			SKSE::log::info("{} HANDBACK done after {:.1f} s{}: the player is out of the engine's bleedout - Respawn stands aside (M3).", kTag, t,
				g_handback.forced ? " (forced)" : "");
			if (g_api->GetPhase(pc->GetFormID()) == DeDDowned::Phase::Downed) {
				if (InScene(pc) || TurnAnimates(pc->GetFormID())) {   // S363 T3: never re-pose mid-scene; P3 resumes after it
					g_rawHold = true;
					g_rawPaused = true;
					SKSE::log::info("{} HANDBACK: a scene or an animated turn has the player - the hold resumes after it (T3).", kTag);
				} else {
					PoseDown(pc);   // back in DeD's down at once
				}
			}
			return;
		}
		if (t > 4.0f && !g_handback.forced) {   // the engine did not stand the player up by itself: end its bleedout
			g_handback.forced = true;
			pc->SetLifeState(RE::ACTOR_LIFE_STATE::kAlive);
			pc->NotifyAnimationGraph("BleedOutStop");
			SKSE::log::info("{} HANDBACK forcing: life state -> alive after {:.1f} s (M3).", kTag, t);
		}
		if (t > 7.0f) {
			g_handback.on = false;
			SKSE::log::warn("{} HANDBACK FAILED: still bleeding out after {:.1f} s - Respawn will act (M3).", kTag, t);
		}
	}

	// S363 P3: every frame while the player is held down
	bool TurnAnimates(std::uint32_t a_id)
	{
		if (!g_enc.running || g_enc.turn >= g_enc.turns.size()) return false;
		const auto& t = g_enc.turns[g_enc.turn];
		return t.target == a_id && t.action != "rob" && t.action != "threaten";
	}

	bool PlayerTurnAnimated() { return TurnAnimates(0x14); }

	void PlayerPoseFrame()
	{
		if (!g_rawHold) return;
		auto* pc = RE::PlayerCharacter::GetSingleton();
		auto* st = pc ? pc->AsActorState() : nullptr;
		if (!pc || !st || pc->IsDead() || InHandback(0x14)) return;
		const bool busy = InScene(pc) || PlayerTurnAnimated();   // a scene or Baka's animated outcome needs the player free
		const bool tied = TiePose(0x14);                         // S432: so does the bound pose
		const bool pause = busy || tied;
		if (busy && g_tie.poseStep > 0) {   // S432: asked again once they are done
			g_tie.poseStep = 0;
			g_tie.spotSet = false;   // S443
			g_tie.poseFails = 0;
			g_tie.poseAt = Now() + 0.5f;
		}
		if (pause) {
			if (!g_rawPaused) {
				g_rawPaused = true;
				if (st->IsBleedingOut()) st->actorState1.lifeState = RE::ACTOR_LIFE_STATE::kAlive;
				SKSE::log::info("{} PLAYER-POSE paused: {} (P3).", kTag, busy ? "a scene or an animated turn" : "you are bound (S432)");
			}
			if (tied && !busy) {
				TieHoldControls();   // S443
				TiePoseHold(pc);
			}
			return;
		}
		if (g_rawPaused) {
			g_rawPaused = false;
			if (Setting("camera.free") < 0.5f) st->actorState1.lifeState = RE::ACTOR_LIFE_STATE::kBleedout;   // S397
			PlayBleedout(pc, true);
			SKSE::log::info("{} PLAYER-POSE resumed after the scene / turn (P3).", kTag);
			return;
		}
		TieHoldControls("DOWN", "S582");   // Baka's clean-up after a companion's scene and Devious Devices turn them back on: Jump then jumped
		if (!st->IsBleedingOut() && Setting("camera.free") < 0.5f) {   // S397: not with the free camera
			static float lastLog = 0.0f;
			st->actorState1.lifeState = RE::ACTOR_LIFE_STATE::kBleedout;
			if (Now() - lastLog > 2.0f) {
				lastLog = Now();
				SKSE::log::info("{} PLAYER-POSE re-held: something set the player alive (P3).", kTag);
			}
		}
		if (g_iStateBleedout >= 0) SetActiveGraphInt(pc, "iState", g_iStateBleedout);   // S369 Y3: never the first-person graph
	}

	// ---- S369 Y4 (user: crawling claimed but not working): the engine ignores the player's movement input in its
	// bleedout state, but the vanilla behaviour has a full bleedout locomotion block (BleedOut_Stationary_State /
	// BleedOut_Moving_State, the BleedOut_Forward / Backward / Left / Right clips, read from 0_master.hkx). DeD drives it:
	// every frame it reads the move input, turns the player toward the camera-relative direction, sends moveStart /
	// moveStop and sets Speed / Direction so the crawl clips play, and moves the player itself - a wall ray ahead and a
	// ground ray under the next step, so no crawling through walls or off ledges. If the engine moves the player on its
	// own (another behaviour / mod), DeD stops adding its step (adaptive).
	bool PlayerHoldOn();   // below (O1's AI-driven hold is on)

	struct CrawlState
	{
		bool         moving = false;
		RE::NiPoint3 last;
		bool         haveLast = false;
		float        logAt = 0.0f;
		float        engineMoved = 0.0f;   // distance the engine moved the player while crawling (diagnostic)
		float        dedMoved = 0.0f;      // distance DeD moved the player
		int          blocked = 0;
	} g_crawl;

	// a line-of-sight ray in the player's cell, ignoring the player's own collision group; returns the hit fraction
	float CrawlRay(RE::PlayerCharacter* a_pc, const RE::NiPoint3& a_from, const RE::NiPoint3& a_to)
	{
		auto* cell = a_pc->GetParentCell();
		auto* world = cell ? cell->GetbhkWorld() : nullptr;
		if (!world) return 1.0f;
		const float sc = RE::bhkWorld::GetWorldScale();
		RE::bhkPickData pick;
		pick.rayInput.from = RE::hkVector4(a_from.x * sc, a_from.y * sc, a_from.z * sc, 0.0f);
		pick.rayInput.to = RE::hkVector4(a_to.x * sc, a_to.y * sc, a_to.z * sc, 0.0f);
		RE::CFilter own{};
		a_pc->GetCollisionFilterInfo(own);
		pick.rayInput.filterInfo.filter = (own.filter & 0xFFFF0000) | static_cast<std::uint32_t>(RE::COL_LAYER::kLOS);
		world->PickObject(pick);
		return pick.rayOutput.HasHit() ? pick.rayOutput.hitFraction : 1.0f;
	}

	void CrawlStop(RE::PlayerCharacter* a_pc, const char* a_why)
	{
		if (!g_crawl.moving) return;
		g_crawl.moving = false;
		SetActiveGraphFloat(a_pc, "Speed", 0.0f);
		a_pc->NotifyAnimationGraph("moveStop");
		SKSE::log::info("{} CRAWL stop ({}): DeD moved {:.0f} units, the engine {:.0f} (Y4).", kTag, a_why, g_crawl.dedMoved, g_crawl.engineMoved);
		g_crawl.dedMoved = g_crawl.engineMoved = 0.0f;
	}

	// ---- S374 AA5 (test of [S369b]: no CRAWL start in the whole run; the camera could not be turned): in the bleedout
	// life state the engine runs neither its movement nor its look handling for the player, so DeD reads the input
	// events itself - the keys mapped to Forward / Back / Strafe, both sticks, the mouse - and is the ONLY writer of the
	// crawl and of the camera's look while the player is down (no state switching, nothing to wrestle).
	struct RawInput
	{
		bool  f = false, b = false, l = false, r = false;
		bool  jump = false;   // S397: the escape key
		std::uint32_t lKey = 0, rKey = 0;   // S537: the physical key behind l / r (device << 16 | id), 0 = none
		int   pressL = 0, pressR = 0;       // S537: fresh key-downs, taken by the bound chain
		int   byName = 0, byKey = 0, byWin = 0;   // S538: how each press was heard (TIE-LISTEN)
		float lx = 0.0f, ly = 0.0f, rx = 0.0f, ry = 0.0f;
		float mdx = 0.0f, mdy = 0.0f;
	} g_in;

	// ---- S397: an encounter ended outright - by the escape key or by Panic Reset. The party is stood up first (DeD's own
	// stand-up, no re-down), then the encounter ends: with the player up there is no fade and no move.
	std::vector<std::uint32_t> AbortParty(RE::PlayerCharacter* a_pc)   // S583: whom an abort stands up
	{
		std::vector<std::uint32_t> party{ a_pc->GetFormID() };
		for (const auto id : g_enc.held) party.push_back(id);
		{
			std::lock_guard lk(g_mx);
			for (const auto& [id, at] : g_downAt)
				if (auto* a = RE::TESForm::LookupByID<RE::Actor>(id); a && IsCompanion(a)) party.push_back(id);
		}
		std::sort(party.begin(), party.end());
		party.erase(std::unique(party.begin(), party.end()), party.end());
		return party;
	}

	void EncounterAbort(const char* a_why, float a_health, bool a_told = false)   // a_told: the running turn was already told to stop
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!pc) return;
		g_esc = EscapeWait{};   // S583
		const auto party = AbortParty(pc);
		g_ownRecover = true;
		int n = 0;
		for (const auto id : party) {
			auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
			if (!a || a->IsDead()) continue;
			if (g_api->GetPhase(id) != DeDDowned::Phase::None) {
				g_api->Recover(id, true);
				++n;
			}
			if (a_health > 0.0f) {
				auto* av = a->AsActorValueOwner();
				const float max = av->GetPermanentActorValue(RE::ActorValue::kHealth), cur = av->GetActorValue(RE::ActorValue::kHealth);
				if (cur < max * a_health) av->RestoreActorValue(RE::ActorValue::kHealth, max * a_health - cur);
			}
		}
		g_ownRecover = false;
		VictorWatchClear(a_why);
		EnemyHoldClear(a_why);
		BystanderHoldClear(a_why);   // S523
		FightHold(false, a_why);
		const bool enc = g_enc.stage != Encounter::Stage::Idle;
		if (!a_told && enc && g_enc.running && g_enc.turn < g_enc.turns.size()) {   // S582: the turn in progress stops too, a companion's as well
			const auto& cur = g_enc.turns[g_enc.turn];
			if (auto* tg = RE::TESForm::LookupByID<RE::Actor>(cur.target)) {
				SendModEvent("DeD_EncounterInterrupted", tg, cur.action);
				SKSE::log::info("{} ENCOUNTER-ABORT: the running turn ({} on {}) is told to stop (S582).", kTag, cur.action, Name(tg));
			}
		}
		if (enc) EndEncounter(a_why);
		ClearRoster();
		ScheduleRestore(a_why);
		SKSE::log::info("{} ENCOUNTER-ABORT ({}): {} of the party stood up{}{} (S397).", kTag, a_why, n,
			a_health > 0.0f ? std::format(" at {:.0f}% health or more", a_health * 100.0f) : std::string(), enc ? ", the encounter ended - no fade, no move" : "");
	}

	// S397 (user: "Holding space for 10 seconds should get the player and their party up and give them back half health ...
	// Any ongoing scene/encounter is interrupted by it ... on by default ... for downs through combat and pure baka ...
	// must not be available within a SL/OStim scene"): Jump held 10 s while down
	void EscapeDone(bool a_baka, bool a_told)
	{
		EncounterAbort(a_baka ? "the escape key (a Baka down)" : "the escape key", a_baka ? 0.0f : 0.5f, a_told);
		PapyrusNotify("You break free and stagger to your feet.");   // draft (register 124)
	}

	// S583: the first of the party who is in a SexLab / OStim scene
	RE::Actor* AbortPartyInScene(RE::PlayerCharacter* a_pc)
	{
		for (const auto id : AbortParty(a_pc))
			if (auto* a = RE::TESForm::LookupByID<RE::Actor>(id); a && !a->IsDead() && InScene(a)) return a;
		return nullptr;
	}

	// S583: up 1 s after the scene has let go of everyone; 8 s at most
	void EscapeWaitTick(RE::PlayerCharacter* a_pc)
	{
		const float dt = std::clamp(Now() - g_esc.last, 0.0f, 0.1f);   // a pause does not count
		g_esc.last = Now();
		g_esc.ran += dt;
		auto* still = AbortPartyInScene(a_pc);
		if (still) g_esc.clear = 0.0f;
		else g_esc.clear += dt;
		if (g_esc.clear < 1.0f && g_esc.ran < 8.0f) return;
		SKSE::log::info("{} ESCAPE-WAIT over after {:.1f} s: {} - now the party stands up (S583).", kTag, g_esc.ran,
			still ? Name(still) + " is STILL in the scene" : std::string("the scene has let everyone go"));
		EscapeDone(g_esc.baka, true);
	}

	void EscapeTick()
	{
		static float heldSince = 0.0f, lastHint = -100.0f;
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (g_esc.on) {   // S583
			heldSince = 0.0f;
			if (pc) EscapeWaitTick(pc);
			return;
		}
		const bool can = pc && !pc->IsDead() && Setting("escape.on") >= 0.5f && g_api->GetPhase(0x14) == DeDDowned::Phase::Downed &&
						 !AfterActive() && !InScene(pc) && !PlayerTurnAnimated() &&   // S582: a companion's struggle no longer blocks it
						 !(RE::PlayerCamera::GetSingleton() && RE::PlayerCamera::GetSingleton()->IsInFreeCameraMode());
		if (!can || !g_in.jump) {
			static float lastNo = -100.0f;
			if (g_in.jump && !can && pc && g_api->GetPhase(0x14) == DeDDowned::Phase::Downed && Now() - lastNo > 5.0f) {   // S582
				lastNo = Now();
				SKSE::log::info("{} ESCAPE: Jump held, not possible now (switched on {}, your scene {}, your turn {}, the after {}) (S582).", kTag,
					Setting("escape.on") >= 0.5f, InScene(pc), PlayerTurnAnimated(), AfterActive());
			}
			heldSince = 0.0f;
			return;
		}
		if (heldSince <= 0.0f) {
			heldSince = Now();
			if (Now() - lastHint > 20.0f) {
				lastHint = Now();
				PapyrusNotify("Keep holding to break free...");   // draft (register 124)
			}
			SKSE::log::info("{} ESCAPE: Jump held while down - 10 s to break free (S397).", kTag);
			return;
		}
		if (Now() - heldSince < 10.0f) return;
		heldSince = 0.0f;
		SKSE::log::info("{} ESCAPE: held for 10 s - the party breaks free (S397).", kTag);
		HistEnd("You fought your way back to your feet.");   // draft (register 124)
		const bool baka = KindOf(0x14) == "baka";   // S398: a pure Baka down gets up with the health it has
		if (auto* in = AbortPartyInScene(pc)) {   // S583: the scene first
			std::string act = "scene";
			if (g_enc.stage != Encounter::Stage::Idle && g_enc.running && g_enc.turn < g_enc.turns.size()) {
				const auto& cur = g_enc.turns[g_enc.turn];
				act = cur.action;
				if (auto* tg = RE::TESForm::LookupByID<RE::Actor>(cur.target)) in = tg;
			}
			g_esc = EscapeWait{};
			g_esc.on = true;
			g_esc.baka = baka;
			g_esc.last = Now();
			SendModEvent("DeD_EncounterInterrupted", in, act + "|escape");
			SKSE::log::info("{} ESCAPE-WAIT: {} on {} is told to stop; the party stands up when it is over (S583).", kTag, act, Name(in));
			return;
		}
		EscapeDone(baka, false);
	}

	// S538: is this button the one the player mapped to the control (on its own device)?
	bool MappedTo(const RE::BSFixedString& a_ctl, RE::ButtonEvent* a_bt)
	{
		auto* map = RE::ControlMap::GetSingleton();
		if (!map || !a_bt) return false;
		const auto dev = a_bt->GetDevice();
		if (dev != RE::INPUT_DEVICE::kKeyboard && dev != RE::INPUT_DEVICE::kGamepad) return false;
		const std::uint32_t k = map->GetMappedKey(std::string_view(a_ctl.c_str()), dev);
		return k != 0xFF && k != 0xFFFFFFFF && k == a_bt->GetIDCode();
	}

	struct InputSink : RE::BSTEventSink<RE::InputEvent*>
	{
		RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_ev, RE::BSTEventSource<RE::InputEvent*>*) override
		{
			auto* names = RE::UserEvents::GetSingleton();
			auto* ui = RE::UI::GetSingleton();
			const bool menu = ui && (ui->GameIsPaused() || ui->IsMenuOpen(RE::CursorMenu::MENU_NAME));
			for (auto* e = a_ev ? *a_ev : nullptr; e && names; e = e->next) {
				switch (e->GetEventType()) {
				case RE::INPUT_EVENT_TYPE::kButton: {
					auto* bt = e->AsButtonEvent();
					const auto& ue = bt->QUserEvent();
					const bool down = bt->IsPressed() && !menu;
					const std::uint32_t key = (static_cast<std::uint32_t>(bt->GetDevice()) << 16) | (bt->GetIDCode() & 0xFFFF);   // S537
					if (!bt->IsPressed()) {   // S537: a release clears the side this key held, whatever event name it carries now
						if (g_in.lKey == key) { g_in.l = false; g_in.lKey = 0; }
						if (g_in.rKey == key) { g_in.r = false; g_in.rKey = 0; }
					}
					// S538: with movement switched off (bound) the engine sends these keys without their event name, so the
					// physical key mapped to the control counts as well
					const auto is = [&](const RE::BSFixedString& a_ctl) {
						if (ue == a_ctl) return 1;
						return MappedTo(a_ctl, bt) ? 2 : 0;
					};
					if (is(names->forward)) g_in.f = down;
					else if (is(names->back)) g_in.b = down;
					else if (const int how = is(names->strafeLeft)) {
						if (down && !g_in.l) { ++g_in.pressL; ++(how == 1 ? g_in.byName : g_in.byKey); }   // S538: the rising edge
						g_in.l = down;
						g_in.lKey = down ? key : 0;
					} else if (const int how2 = is(names->strafeRight)) {
						if (down && !g_in.r) { ++g_in.pressR; ++(how2 == 1 ? g_in.byName : g_in.byKey); }   // S538
						g_in.r = down;
						g_in.rKey = down ? key : 0;
					} else if (is(names->jump)) g_in.jump = down;   // S397, S538: also by key
					break;
				}
				case RE::INPUT_EVENT_TYPE::kMouseMove:
					if (!menu) {
						auto* m = static_cast<RE::MouseMoveEvent*>(e);
						g_in.mdx += static_cast<float>(m->mouseInputX);
						g_in.mdy += static_cast<float>(m->mouseInputY);
					}
					break;
				case RE::INPUT_EVENT_TYPE::kThumbstick: {
					auto* t = static_cast<RE::ThumbstickEvent*>(e);
					if (t->IsLeft()) {
						g_in.lx = menu ? 0.0f : t->xValue;
						g_in.ly = menu ? 0.0f : t->yValue;
					} else if (t->IsRight()) {
						g_in.rx = menu ? 0.0f : t->xValue;
						g_in.ry = menu ? 0.0f : t->yValue;
					}
					break;
				}
				default:
					break;
				}
			}
			return RE::BSEventNotifyControl::kContinue;
		}
	} g_inputSink;

	// S537: a held keyboard key that Windows says is up (its release never reached the sink) is let go
	bool KeyUpInWindows(std::uint32_t a_key)
	{
		if ((a_key >> 16) != static_cast<std::uint32_t>(RE::INPUT_DEVICE::kKeyboard)) return false;
		std::uint32_t sc = a_key & 0xFFFF;
		if (sc & 0x80) sc = 0xE000 | (sc & 0x7F);   // DirectInput's extended keys (arrows and so on)
		const unsigned int vk = MapVirtualKeyW(sc, 3);   // MAPVK_VSC_TO_VK_EX
		return vk != 0 && (GetAsyncKeyState(static_cast<int>(vk)) & 0x8000) == 0;
	}

	void UnstickKeys()
	{
		for (auto [held, key, side] : { std::tuple{ &g_in.l, &g_in.lKey, "left" }, std::tuple{ &g_in.r, &g_in.rKey, "right" } }) {
			if (!*held || !KeyUpInWindows(*key)) continue;
			SKSE::log::info("{} KEY-STUCK: the {} key (id {}) was still held in DeD's record but is up in Windows - let go (S537).", kTag, side, *key & 0xFFFF);
			*held = false;
			*key = 0;
		}
	}

	// S538: while the bound bar shows, a press Windows sees on the mapped Strafe keys counts even if the game sent no event
	bool GameInFront()
	{
		unsigned long pid = 0;
		GetWindowThreadProcessId(GetForegroundWindow(), &pid);
		return pid == GetCurrentProcessId();
	}
	bool WinDown(std::uint32_t a_scan)
	{
		if (a_scan == 0 || a_scan == 0xFF) return false;
		std::uint32_t sc = a_scan;
		if (sc & 0x80) sc = 0xE000 | (sc & 0x7F);
		const unsigned int vk = MapVirtualKeyW(sc, 3);
		return vk != 0 && (GetAsyncKeyState(static_cast<int>(vk)) & 0x8000) != 0;
	}
	void WinBackstop()
	{
		static bool wasL = false, wasR = false;
		auto* map = RE::ControlMap::GetSingleton();
		if (!map || !GameInFront()) {
			wasL = wasR = false;
			return;
		}
		const bool l = WinDown(map->GetMappedKey("Strafe Left", RE::INPUT_DEVICE::kKeyboard));
		const bool r = WinDown(map->GetMappedKey("Strafe Right", RE::INPUT_DEVICE::kKeyboard));
		if (l && !wasL && !g_in.l) { ++g_in.pressL; ++g_in.byWin; }   // the game sent nothing for this press
		if (r && !wasR && !g_in.r) { ++g_in.pressR; ++g_in.byWin; }
		wasL = l;
		wasR = r;
	}

	RE::NiPoint2 RawMove()
	{
		UnstickKeys();   // S537: the crawl and the chain both read this
		RE::NiPoint2 v{ (g_in.r ? 1.0f : 0.0f) - (g_in.l ? 1.0f : 0.0f) + g_in.lx, (g_in.f ? 1.0f : 0.0f) - (g_in.b ? 1.0f : 0.0f) + g_in.ly };
		const float m = std::hypot(v.x, v.y);
		if (m > 1.0f) v = { v.x / m, v.y / m };
		return v;
	}

	// ---- S432: the player's bonds. Left and right in turn (keys or stick) = pulling at the knots; eight pulls are one try.
	// A try loosens them or fails; a failed one may be noticed by a victor near, and the AI decides what that victor does.
	std::mutex                             g_tieMx;
	int                                    g_tieGen = 0;        // under g_tieMx: the open question
	bool                                   g_tieAnswered = false;
	std::unordered_map<std::string, float> g_tieProbs;          // empty = no usable answer

	float DaysNow()
	{
		auto* cal = RE::Calendar::GetSingleton();
		return cal ? cal->GetDaysPassed() : 0.0f;
	}

	std::vector<RE::Actor*> TieVictorsNear(RE::PlayerCharacter* a_pc, float a_max)
	{
		std::vector<RE::Actor*> out;
		if (g_enc.stage == Encounter::Stage::Idle || g_enc.friendly) return out;
		for (const auto v : g_enc.victors) {
			auto* a = RE::TESForm::LookupByID<RE::Actor>(v);
			if (!a || a->IsDead() || a->IsDisabled() || a->IsChild() || !IsHumanoid(a) || !a->Is3DLoaded() || a->IsInCombat() || InScene(a)) continue;
			if (g_api->GetPhase(v) != DeDDowned::Phase::None || a->GetDistance(a_pc) > a_max) continue;
			if (g_enc.running && g_enc.turn < g_enc.turns.size()) {
				const auto& vs = g_enc.turns[g_enc.turn].victors;
				if (std::find(vs.begin(), vs.end(), v) != vs.end()) continue;
			}
			out.push_back(a);
		}
		std::sort(out.begin(), out.end(), [&](RE::Actor* x, RE::Actor* y) { return x->GetDistance(a_pc) < y->GetDistance(a_pc); });
		return out;
	}

	bool TieUseAllowed(std::uint32_t a_victor)
	{
		const int cap = TurnCap();
		return g_tie.uses < 2 && g_enc.stage == Encounter::Stage::Running && Level("out.sex") > 0 && NeedMet(NeedOf("out.sex")) &&
		       !g_enc.blocked.contains(PairKey(a_victor, 0x14)) && (cap == 0 || g_turnsStarted < cap);
	}

	// a_free: the player is loose and this victor sees it (grab again / let go); else a failed try was noticed
	void TieAsk(RE::PlayerCharacter* a_pc, RE::Actor* a_victor, bool a_free)
	{
		g_tie.asking = true;
		g_tie.askFree = a_free;
		g_tie.asker = a_victor->GetFormID();
		g_tie.askedAt = Now();
		int gen = 0;
		{
			std::lock_guard lk(g_tieMx);
			gen = ++g_tieGen;
			g_tieAnswered = false;
			g_tieProbs.clear();
		}
		const bool use = !a_free && TieUseAllowed(g_tie.asker);
		const auto ctx = utf8safe::Dump(nlohmann::json{ { "victorId", g_tie.asker }, { "playerId", a_pc->GetFormID() }, { "playerName", NameOf(a_pc) },
			{ "location", g_enc.location }, { "free", a_free }, { "loose", static_cast<int>(g_tie.loose * 100.0f) }, { "use", use } });
		bool queued = false;
		if (!g_testQuiet && Setting("encounter.weighted") >= 0.5f && PublicSendCustomDecisionToLLM)
			queued = PublicSendCustomDecisionToLLM("ded_downed/tied_choice", ctx.c_str(), 0, [gen](const char*, const char* a_json, int a_success) {
				std::unordered_map<std::string, float> probs;
				if (a_success == 1 && a_json) {
					const auto j = nlohmann::json::parse(a_json, nullptr, false);
					if (j.is_object() && j.contains("answers") && j["answers"].is_object() && j["answers"].contains("action") && j["answers"]["action"].is_object()) {
						const auto& an = j["answers"]["action"];
						if (an.contains("probabilities") && an["probabilities"].is_object())
							for (auto& [k, v] : an["probabilities"].items())
								if (v.is_number()) probs[Lower(Trim(k))] = std::max(v.get<float>(), 0.0f);   // hard rule 9
						if (probs.empty() && an.contains("choice") && an["choice"].is_string()) probs[Lower(Trim(an["choice"].get<std::string>()))] = 1.0f;
					}
				}
				std::lock_guard lk(g_tieMx);
				if (gen != g_tieGen) return;
				g_tieProbs = std::move(probs);
				g_tieAnswered = true;
			});
		if (!queued) {   // the AI is off or not there: the fixed odds in TieAnswer
			std::lock_guard lk(g_tieMx);
			g_tieAnswered = true;
		}
		SKSE::log::info("{} TIE ask {}: {} ({}) (S432).", kTag, Name(a_victor), a_free ? "you are loose - grab again or let go" : "a failed try was noticed",
			queued ? "the AI decides" : "fixed odds");
	}

	// loose: what comes next. Turns still to come: you stay down for them. Victors near: their usual end (the fade).
	// Nobody near: you get up where you lie, hurt, with your companions.
	void TieRelease(RE::PlayerCharacter* a_pc, const char* a_why)
	{
		if (g_api->GetPhase(0x14) != DeDDowned::Phase::Downed || AfterActive()) return;
		if (g_int.on) {
			SKSE::log::info("{} TIE release ({}): the interrupted encounter's own hold decides when you get up (S432).", kTag, a_why);
			return;
		}
		if (g_enc.stage != Encounter::Stage::Idle) {
			const bool more = g_enc.stage == Encounter::Stage::Deciding || g_enc.running || g_enc.turn < g_enc.turns.size() || AnyPending();
			const bool close = !TieVictorsNear(a_pc, 2000.0f).empty();
			if (more || close) {
				SKSE::log::info("{} TIE release ({}): {} (S432).", kTag, a_why, more ? "the encounter goes on" : "victors are near - the encounter ends as usual");
				return;
			}
		} else if (!Fight(a_pc).hostiles.empty()) {
			SKSE::log::info("{} TIE release ({}): enemies are near and no encounter runs - you stay down (S432).", kTag, a_why);
			return;
		}
		SKSE::log::info("{} TIE release ({}): nobody near - you get up where you lie, hurt, no fade (S432).", kTag, a_why);
		HistEnd("You worked yourself loose and got away.");   // draft (register 128)
		EncounterAbort("loose, and nobody near", 0.3f);
		ApplyWound(a_pc);
		PapyrusNotify("You are free, and nobody is watching. You get to your feet.");   // draft (register 128)
	}

	// S443 (user's 0.6.5 test: "getting loose from being tied should restart combat"): loose while victors are near and
	// nobody binds you again - DeD lets the whole party up and the victors near attack.
	void TieFight(RE::PlayerCharacter* a_pc, const char* a_why, const std::vector<RE::Actor*>& a_foes)
	{
		if (g_api->GetPhase(0x14) != DeDDowned::Phase::Downed || AfterActive() || g_int.on) {
			TieRelease(a_pc, a_why);
			return;
		}
		std::vector<std::uint32_t> ids;
		std::string names;
		for (auto* a : a_foes) {
			ids.push_back(a->GetFormID());
			names += (names.empty() ? "" : ", ") + Name(a);
		}
		SKSE::log::info("{} TIE fight ({}): you are loose and {} near - the fight starts again (S443).", kTag, a_why, names);
		HistEnd("You got loose, and the fight began again.");   // draft (register 134)
		EncounterAbort("loose - the fight starts again", 0.3f);
		int n = 0;
		for (const auto id : ids)
			if (auto* a = RE::TESForm::LookupByID<RE::Actor>(id); a && !a->IsDead() && !a->IsDisabled()) {
				a->StartCombat(a_pc);
				++n;
			}
		SKSE::log::info("{} TIE fight: {} of them turned on you (S443).", kTag, n);
		PapyrusNotify("You are loose, and they have seen it.");   // draft (register 134)
	}

	// a_escaped (S443): you got loose yourself, or the bonds gave - victors near fight; false: let go (a victor's pity,
	// "Never") - the encounter ends as before
	void TieFree(RE::PlayerCharacter* a_pc, const char* a_why, bool a_mayGrab, bool a_escaped = true)
	{
		TieOff(a_why);
		const auto close = TieVictorsNear(a_pc, 2000.0f);
		if (a_mayGrab && !g_tie.grabbed && !close.empty() && Level("out.tie") > 0 && !g_int.on) {
			TieAsk(a_pc, close.front(), true);
			return;
		}
		if (a_escaped && !close.empty()) {
			TieFight(a_pc, a_why, close);
			return;
		}
		TieRelease(a_pc, a_why);
	}

	// from ModEventSink: Baka reports the tying of the player done
	void TieStart(RE::Actor* a_by)
	{
		const bool grabbed = g_tie.grabbed;
		const int uses = g_tie.uses;
		const bool again = g_tie.regrabBy != 0;
		g_tie = TieState{};
		g_tie.on = true;
		g_tie.grabbed = grabbed || again;
		g_tie.uses = uses;
		g_tie.loose = again ? 0.3f : 0.0f;
		const float hours = std::clamp(Setting("tie.hours"), 1.0f, 24.0f);
		g_tie.endDay = DaysNow() + hours / 24.0f;
		g_api->SetRestrained(0x14, true, "baka_tie", hours);
		g_api->SetSetting("tie.loose", g_tie.loose);
		g_api->SetSetting("tie.grabbed", g_tie.grabbed ? 1.0f : 0.0f);
		SKSE::log::info("{} TIE on: {} bound you, {:.0f} game h at most{} (S432).", kTag, Name(a_by), hours, again ? ", the second and last grab" : "");
	}

	void TieTry(RE::PlayerCharacter* a_pc, bool a_self = false)   // a_self (S529): no bar, the knots work loose by themselves
	{
		g_tie.nextTry = Now() + (a_self ? 10.0f : 4.0f);
		std::uniform_real_distribution<float> u(0.0f, 1.0f);
		if (u(g_rng) < 0.6f) {
			g_tie.loose = std::min(1.0f, g_tie.loose + 0.15f + 0.1f * u(g_rng));
			g_api->SetSetting("tie.loose", g_tie.loose);
			SKSE::log::info("{} TIE try: gives, {:.0f}% loose (S432).", kTag, g_tie.loose * 100.0f);
			if (g_tie.loose >= 0.995f) {
				PapyrusNotify("The knots come undone. Your hands are free.");   // draft (register 128)
				TieFree(a_pc, "you worked the knots loose", true);
			} else {
				PapyrusNotify(std::format("The knots give a little. ({:.0f}% loose)", g_tie.loose * 100.0f).c_str());   // draft
			}
			return;
		}
		if (a_self) {   // nobody catches you at something you did not do
			SKSE::log::info("{} TIE try by itself: holds, {:.0f}% loose (S529).", kTag, g_tie.loose * 100.0f);
			return;
		}
		PapyrusNotify("The knots hold.");   // draft
		RE::Actor* seen = nullptr;
		if (Now() - g_tie.noticedAt >= 25.0f)
			for (auto* a : TieVictorsNear(a_pc, 1500.0f)) {
				bool los = false;
				const bool sees = a->HasLineOfSight(a_pc, los);
				if (sees && u(g_rng) < (a->GetDistance(a_pc) < 600.0f ? 0.7f : 0.4f)) {
					seen = a;
					break;
				}
			}
		SKSE::log::info("{} TIE try: fails, {:.0f}% loose; noticed by {} (S432).", kTag, g_tie.loose * 100.0f, seen ? Name(seen) : std::string("nobody"));
		if (seen) {
			g_tie.noticedAt = Now();
			TieAsk(a_pc, seen, false);
		}
	}

	void TieAnswer(RE::PlayerCharacter* a_pc)
	{
		std::unordered_map<std::string, float> probs;
		{
			std::lock_guard lk(g_tieMx);
			if (!g_tieAnswered && Now() - g_tie.askedAt < 25.0f) return;
			probs = g_tieProbs;
			++g_tieGen;   // a late answer is dropped
		}
		g_tie.asking = false;
		auto* v = RE::TESForm::LookupByID<RE::Actor>(g_tie.asker);
		const bool able = v && !v->IsDead() && !v->IsInCombat() && g_api->GetPhase(g_tie.asker) == DeDDowned::Phase::None;
		std::vector<std::pair<std::string, float>> w;
		if (g_tie.askFree) {
			w = { { "grab", 0.5f }, { "fight", 0.5f } };   // S443: let_go -> fight
			if (const auto it = probs.find("let_go"); it != probs.end() && !probs.contains("fight")) probs["fight"] = it->second;   // an older prompt
		} else {
			w = { { "taunt", 0.4f }, { "tighten", 0.3f }, { "leave", 0.2f }, { "loosen", 0.03f } };
			if (TieUseAllowed(g_tie.asker)) w.emplace_back("use", 0.1f);
		}
		float aiSum = 0.0f;
		for (const auto& [k, x] : w)
			if (const auto it = probs.find(k); it != probs.end()) aiSum += it->second;
		const bool ai = aiSum > 0.0f;
		float sum = 0.0f;
		for (auto& [k, x] : w) {
			if (ai) x = probs.contains(k) ? probs[k] : 0.0f;
			if (k == "use") x *= kLevelMult[Level("out.sex")];
			sum += x;
		}
		std::string act = g_tie.askFree ? "fight" : "leave";
		if (able && sum > 0.0f) {
			float r = std::uniform_real_distribution<float>(0.0f, sum)(g_rng);
			for (const auto& [k, x] : w) {
				if (x <= 0.0f) continue;
				act = k;
				if ((r -= x) <= 0.0f) break;
			}
		}
		SKSE::log::info("{} TIE answer {}: {} ({}) (S432).", kTag, Name(v), act, !able ? "no longer able" : ai ? "the AI" : "fixed odds");
		const std::string vn = v ? NameOf(v) : std::string("They"), pn = NameOf(a_pc);
		if (g_tie.askFree) {
			if (act == "grab" && g_enc.stage == Encounter::Stage::Running && g_api->GetPhase(0x14) == DeDDowned::Phase::Downed && !AfterActive()) {
				g_tie.grabbed = true;
				g_tie.regrabBy = g_tie.asker;
				g_tieGiven.erase(0x14);
				const auto at = std::min(g_enc.turn + (g_enc.running ? 1 : 0), g_enc.turns.size());
				g_enc.turns.insert(g_enc.turns.begin() + static_cast<std::ptrdiff_t>(at), EncTurn{ { g_tie.asker }, 0x14, "tie" });
				Beat("speak.tie", "ded_downed_beat", std::format("{} sees that {} has slipped the knots and comes to bind them again.", vn, pn), v, a_pc, "the second grab");
				PapyrusNotify(std::format("{} has seen that you are loose.", vn).c_str());   // draft (register 128)
			} else {
				const auto close = TieVictorsNear(a_pc, 2000.0f);   // S443: not bound again - the fight starts again
				if (!close.empty()) TieFight(a_pc, act == "grab" ? "they could not bind you again" : "they did not bind you again", close);
				else TieRelease(a_pc, "let go");
			}
			return;
		}
		if (!g_tie.on) return;   // the bonds ended while the question was out
		if (act == "taunt") {
			Beat("speak.tie", "ded_downed_beat", std::format("{} catches the bound {} working at the knots and taunts them for it.", vn, pn), v, a_pc, "caught at the knots");
		} else if (act == "tighten") {
			g_tie.loose = std::max(0.0f, g_tie.loose - 0.2f);
			g_api->SetSetting("tie.loose", g_tie.loose);
			Beat("speak.tie", "ded_downed_beat", std::format("{} catches the bound {} working at the knots and pulls them tight again.", vn, pn), v, a_pc, "the knots tightened");
			PapyrusNotify(std::format("{} pulls the knots tight again. ({:.0f}% loose)", vn, g_tie.loose * 100.0f).c_str());   // draft
		} else if (act == "use") {
			++g_tie.uses;
			g_enc.vs[g_tie.asker].finished = true;   // this one act, no "keep going" ask after it
			g_enc.turns.push_back({ { g_tie.asker }, 0x14, "sex" });
			g_tie.waiting = false;
		} else if (act == "loosen") {
			Beat("speak.tie", "ded_downed_beat", std::format("{} looks at the bound {} for a while, then cuts them loose.", vn, pn), v, a_pc, "cut loose by a victor");
			HistAct(std::format("{} cut you loose", vn));   // draft
			PapyrusNotify(std::format("{} cuts you loose.", vn).c_str());   // draft
			TieFree(a_pc, "a victor cut you loose", false, false);
		}
	}

	// S530 Lazy Escape: one press = the next break in the chain, always. The steps are the chain picture's own.
	void TieLazy(RE::PlayerCharacter* a_pc)
	{
		g_tie.nextTry = Now() + 6.0f;
		++g_tie.lazySteps;
		for (const float s : { 0.32f, 0.62f, 0.92f, 1.0f })
			if (g_tie.loose < s - 0.005f) {
				g_tie.loose = s;
				break;
			}
		g_api->SetSetting("tie.loose", g_tie.loose);
		SKSE::log::info("{} TIE Lazy Escape: press {}, {:.0f}% loose (S530).", kTag, g_tie.lazySteps, g_tie.loose * 100.0f);
		if (g_tie.loose < 0.995f) return;
		if (g_ui && g_ui->InvokeView) g_ui->InvokeView("downed", "bound", "window.dedBoundBreak && window.dedBoundBreak()");
		PapyrusNotify("The knots come undone. Your hands are free.");   // draft (register 128)
		TieFree(a_pc, "you worked the knots loose", true);
	}

	void TieTick()   // every frame
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!pc || !g_api) return;
		const bool down = !pc->IsDead() && g_api->GetPhase(0x14) == DeDDowned::Phase::Downed;
		static float slow = 0.0f;
		if (Now() >= slow) {
			slow = Now() + 0.25f;
			const bool held = TiedByDeD(0x14);
			if (!g_tie.on && held) {
				if (down && !AfterActive()) {   // after a load: the restraint is in the save
					g_tie = TieState{};
					g_tie.on = true;
					g_tie.loose = std::clamp(g_api->GetSetting("tie.loose", 0.0f), 0.0f, 0.95f);
					g_tie.grabbed = g_api->GetSetting("tie.grabbed", 0.0f) >= 0.5f;
					g_tie.poseAt = Now() + 2.0f;
					g_tieGiven.insert(0x14);
					SKSE::log::info("{} TIE resumed: you are bound in this save, {:.0f}% loose (S432).", kTag, g_tie.loose * 100.0f);
				} else {
					if (g_tie.upSince <= 0.0f) g_tie.upSince = Now();
					if (Now() - g_tie.upSince > 3.0f) TieOff("up, and still marked as bound");
				}
			} else if (g_tie.on) {
				if (pc->IsDead() || AfterActive()) {
					TieOff(pc->IsDead() ? "you died" : "the \"after\" runs");
				} else if (!down) {   // a stand-up DeD did not make is put back down within a second or two (AA1)
					if (g_tie.upSince <= 0.0f) g_tie.upSince = Now();
					if (Now() - g_tie.upSince > 3.0f) TieOff("you are up");
				} else {
					g_tie.upSince = 0.0f;
					if (Level("out.tie") == 0) {
						PapyrusNotify("Your bonds fall away.");   // draft
						TieFree(pc, "Tie up was set to Never", false, false);
					} else if (!held) {
						const bool time = g_tie.endDay > 0.0f && DaysNow() >= g_tie.endDay - 0.0005f;
						PapyrusNotify(time ? "The knots give at last. Your hands are free." : "Your hands are free.");   // draft
						TieFree(pc, time ? "the longest time bound is over" : "the restraint ended (cut loose or over)", time);
					}
				}
			} else {
				g_tie.upSince = 0.0f;
			}
			if (g_tie.asking) {
				if (!down || AfterActive()) {
					std::lock_guard lk(g_tieMx);
					++g_tieGen;
					g_tie.asking = false;
				} else {
					TieAnswer(pc);
				}
			}
		}
		if (!g_tie.on || !down) {
			if (g_tie.hudLoose >= 0) TieHud(-1.0f);   // S443
			g_in.pressL = g_in.pressR = 0;   // S537
			return;
		}
		auto* ui = RE::UI::GetSingleton();
		auto* cam = RE::PlayerCamera::GetSingleton();
		const bool can = !AfterActive() && !InScene(pc) && !PlayerTurnAnimated() && !g_tie.asking && !(ui && ui->GameIsPaused());
		// S530 (a player's log: the knots stood at 72% from the moment a free camera opened): the keys steer that camera, so
		// the bar waits - and the knots work loose by themselves meanwhile
		const bool freeCam = cam && cam->IsInFreeCameraMode();
		if (!can) {
			g_tie.pulls = 0;
			g_in.pressL = g_in.pressR = 0;   // S537
			TieHud(-1.0f);   // S443
			return;
		}
		const int mode = TieBarMode();
		if (mode == 0 || freeCam) {   // S529: no bar, no tapping - a try by itself every 10 s; S530: in a free camera too
			if (g_tie.hudLoose >= 0) TieHud(-1.0f);
			g_tie.pulls = 0;
			if (!g_tie.selfTry) {
				g_tie.selfTry = true;
				g_tie.nextTry = std::max(g_tie.nextTry, Now() + 10.0f);
				SKSE::log::info("{} TIE: {} - the knots work loose by themselves, a try every 10 s (S530).", kTag, mode == 0 ? "the bound bar is off" : "a free camera is open");
			}
			if (mode == 0 && g_tie.hintAt < -50.0f) {
				g_tie.hintAt = Now();
				PapyrusNotify("You are bound. The knots will work loose in time.");   // draft (register 191)
			}
			if (Now() >= g_tie.nextTry) TieTry(pc, true);
			return;
		}
		g_tie.selfTry = false;
		TieHud(g_tie.loose);   // S443: the bound prompt
		if (g_tie.hintAt < -50.0f) {   // S443: once, as a fallback without Magelight (was every 90 s)
			g_tie.hintAt = Now();
			if (mode == 2) PapyrusNotify(std::format("You are bound. Press {} to break free, one link at a time.", TieKeyCaps().first).c_str());   // S530, draft (register 192)
			else PapyrusNotify(std::format("You are bound. Tap {} in turn to work at the knots.", TieKeys()).c_str());   // draft (register 128 / 134)
		}
		UnstickKeys();   // S537
		const float x = RawMove().x;
		const int side = x > 0.5f ? 1 : x < -0.5f ? -1 : 0;
		if (mode == 2) {   // S530: either side, a fresh press; S537: key-downs counted, not the held state
			WinBackstop();   // S538
			{
				static float lastListen = -100.0f;
				if (Now() - lastListen >= 1.0f) {
					lastListen = Now();
					bool mv = false;
					if (auto* map = RE::ControlMap::GetSingleton()) mv = map->IsMovementControlsEnabled();
					SKSE::log::info("{} TIE-LISTEN: presses heard by name {}, by key {}, by Windows {}; movement controls {} (S538).", kTag, g_in.byName,
						g_in.byKey, g_in.byWin, mv ? "on" : "off");
				}
			}
			const int keys = g_in.pressL + g_in.pressR;
			g_in.pressL = g_in.pressR = 0;
			const float sx = g_in.lx;
			const int stick = sx > 0.5f ? 1 : sx < -0.5f ? -1 : 0;
			const bool press = keys > 0 || (stick && !g_tie.side);
			g_tie.side = stick;
			if (press) {
				const bool ready = Now() >= g_tie.nextTry;
				SKSE::log::info("{} KEY-PRESS on the chain: {} key press(es), stick {}, {} (S537, S538).", kTag, keys, stick, ready ? "counted" : "too soon - the chain is not ready");
				if (ready) TieLazy(pc);
			}
			return;
		}
		if (side && side != g_tie.side) {
			g_tie.side = side;
			TieHudPress(side);   // S443: the pressed keycap lights
			g_tie.pullAt = Now();
			++g_tie.pulls;
		}
		if (g_tie.pulls > 0 && Now() - g_tie.pullAt > 2.0f) g_tie.pulls = 0;
		if (g_tie.pulls >= 8 && Now() >= g_tie.nextTry) {
			g_tie.pulls = 0;
			TieTry(pc);
		}
	}

	float IniFloat(const char* a_name, float a_def)
	{
		if (auto* ini = RE::INISettingCollection::GetSingleton())
			if (auto* st = ini->GetSetting(a_name)) return st->GetFloat();
		return a_def;
	}

	bool IniBool(const char* a_name, bool a_def)
	{
		if (auto* ini = RE::INISettingCollection::GetSingleton())
			if (auto* st = ini->GetSetting(a_name)) return st->GetBool();
		return a_def;
	}

	float GmstFloat(const char* a_name, float a_def)
	{
		if (auto* gs = RE::GameSettingCollection::GetSingleton())
			if (auto* st = gs->GetSetting(a_name)) return st->GetFloat();
		return a_def;
	}

	// the camera: DeD feeds the third-person camera's own look handling (HandleLookInput, free rotation) from the raw
	// input; it never switches camera states. Fail-safe: if the engine's own look input is live (it handles looking
	// itself after all), DeD stops feeding for this down - never two writers.
	// ---- S393 (user: "It seems really important that we have control"): Cinemacam's camera hand-off. Its API (the MIT
	// file CinemacamAPI.h of its source download, version 1) is five plain C exports of Cinemacam.dll; DeD looks them up
	// with GetProcAddress. While the player is down - and through the "after" until the wake-up - DeD holds the camera:
	// Cinemacam then changes nothing (its Bleedout shot included) and the camera is Skyrim's own, which DeD's look turns.
	// A borrow outlasts a load, so DeD gives it back at every load and whenever the down is over.
	struct Cinemacam
	{
		using ReqFn = bool (*)(const char*);
		bool   looked = false, held = false;
		ReqFn  request = nullptr, release = nullptr;
	} g_cinema;
	constexpr const char* kCinemaName = "DeD Defeat";

	bool CinemacamFound()
	{
		if (!g_cinema.looked) {
			g_cinema.looked = true;
			if (const auto dll = ::GetModuleHandleW(L"Cinemacam.dll")) {
				using VerFn = int (*)();
				const auto ver = reinterpret_cast<VerFn>(::GetProcAddress(dll, "Cinemacam_GetApiVersion"));
				const int v = ver ? ver() : 0;
				if (v == 1) {
					g_cinema.request = reinterpret_cast<Cinemacam::ReqFn>(::GetProcAddress(dll, "Cinemacam_RequestCamera"));
					g_cinema.release = reinterpret_cast<Cinemacam::ReqFn>(::GetProcAddress(dll, "Cinemacam_ReleaseCamera"));
				}
				SKSE::log::info("{} CINEMACAM found, API version {}: {} (S393).", kTag, v,
					g_cinema.request && g_cinema.release ? "DeD borrows the camera while you are down" : "not the version DeD knows - no hand-off");
			}
		}
		return g_cinema.request && g_cinema.release;
	}

	void CinemacamHold(bool a_on, const char* a_why)
	{
		if (!CinemacamFound() || g_cinema.held == a_on) return;
		const bool ok = a_on ? g_cinema.request(kCinemaName) : g_cinema.release(kCinemaName);
		g_cinema.held = a_on;
		SKSE::log::info("{} CINEMACAM camera {} ({}){} (S393).", kTag, a_on ? "borrowed" : "given back", a_why, ok ? "" : " - Cinemacam said no");
	}

	struct LookState
	{
		bool  on = false, yielded = false, savedFree = false;
		bool  noYield = false;                      // S393: taken back once this down - never yielded again until the stand-up
		float logAt = 0.0f;
		float liveSince = 0.0f, lastLive = 0.0f;   // S377 AC3: the engine's look input seen fresh, since / last
		RE::NiPoint2 lastRot{};                     // S377 AC3: the free rotation DeD left last frame
		bool  haveRot = false;
	} g_look;

	// S377 AC2: the waiting bleedout starts (c) and the anchored actors (b), every frame
	void ReposeFrame()
	{
		StandFrame();   // S582
		if (!g_posePending.empty()) {
			const float now = Now();
			for (auto it = g_posePending.begin(); it != g_posePending.end();) {
				if (now < it->second) {
					++it;
					continue;
				}
				const auto id = it->first;
				it = g_posePending.erase(it);
				auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
				if (!a || a->IsDead() || g_api->GetPhase(id) != DeDDowned::Phase::Downed) continue;
				{
					std::lock_guard lk(g_reposeMx);
					g_poseSettle.erase(id);   // S534
				}
				bool ib = false;
				a->GetGraphVariableBool("IsBleedingOut", ib);
				SKSE::log::info("{} REPOSE-WAIT over {}: the get-up is done - {} (AC2).", kTag, Name(a),
					ib ? "already in the bleedout pose (the graph watch put it back)" : "bleedout start now");
				if (!ib) {
					HoldBleedoutVars(a);
					PlayBleedout(a, true);
				}
			}
		}
		for (auto& [id, pos] : g_anchor) {
			auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
			if (!a || a->IsDead() || g_api->GetPhase(id) != DeDDowned::Phase::Downed || Standing(id)) continue;   // S582: StandFrame holds them
			if (a->IsPlayerRef() && g_crawl.moving) {   // the crawl moves you on purpose: the hold follows
				pos = a->GetPosition();
				continue;
			}
			if (InScene(a) || TurnAnimates(id)) {   // a scene / an animated turn has the actor: never fight it
				pos = a->GetPosition();
				continue;
			}
			if (a->GetPosition().GetDistance(pos) > 10.0f) a->SetPosition(pos, true);
		}
	}

	bool LookAllowed();   // below (needs the crawl gates)
	void CameraYieldFrame();   // below (S381 AE8)

	void LookFrame(float a_dt)
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		auto* cam = RE::PlayerCamera::GetSingleton();
		auto* ctl = RE::PlayerControls::GetSingleton();
		const float mdx = g_in.mdx, mdy = g_in.mdy;
		g_in.mdx = g_in.mdy = 0.0f;
		if (!pc || !cam || !ctl || REL::Module::IsVR()) return;
		{   // S390 (a tester: "camera is still locked" with po3 Photo Mode; Photo Mode refuses to open while FaderMenu,
			// LootMenu or CustomMenu is open, or while the top input context is not gameplay / free camera / console /
			// cursor): log only - every 10 s while down, what Photo Mode would see
			static float camAuditAt = 0.0f;
			if (g_api->GetPhase(0x14) == DeDDowned::Phase::Downed && Now() - camAuditAt > 10.0f) {
				camAuditAt = Now();
				auto* ui = RE::UI::GetSingleton();
				auto* cm = RE::ControlMap::GetSingleton();
				std::string menus;
				for (const char* m : { "FaderMenu", "LootMenu", "CustomMenu", "Dialogue Menu", "Sleep/Wait Menu" })
					if (ui && ui->IsMenuOpen(m)) menus += (menus.empty() ? "" : ", ") + std::string(m);
				using CTX = RE::UserEvents::INPUT_CONTEXT_ID;
				const int ctx = cm && !cm->GetRuntimeData().contextPriorityStack.empty() ? static_cast<int>(cm->GetRuntimeData().contextPriorityStack.back()) : -1;
				const bool ctxOk = ctx == static_cast<int>(CTX::kGameplay) || ctx == static_cast<int>(CTX::kTFCMode) ||
								   ctx == static_cast<int>(CTX::kConsole) || ctx == static_cast<int>(CTX::kCursor);
				SKSE::log::info("{} CAMERA-AUDIT while down: camera state {}, top input context {} ({}), blocking menus [{}], DeD look {}{} - "
								"Photo Mode can open: {} (S390).", kTag, cam->currentState ? static_cast<int>(cam->currentState->id) : -1, ctx,
					ctx == static_cast<int>(CTX::kGameplay) ? "gameplay" : ctx == static_cast<int>(CTX::kTFCMode) ? "free camera" : ctxOk ? "console / cursor" : "other", menus, g_look.on ? "on" : "off", g_look.yielded ? ", yielded to the engine" : "",
					menus.empty() && ctxOk ? "yes" : "NO");
			}
		}
		RE::ThirdPersonState* tps = nullptr;
		if (cam->currentState && (cam->currentState->id == RE::CameraStates::kThirdPerson || cam->currentState->id == RE::CameraStates::kBleedout))
			tps = static_cast<RE::ThirdPersonState*>(cam->currentState.get());
		if (!LookAllowed() || !tps || (Setting("camera.look") < 0.5f && !g_testQuiet)) {   // S397: "DeD turns the camera", default off (the Downed test checks it)
			if (g_look.on) {
				if (tps) tps->freeRotationEnabled = g_look.savedFree;
				g_look.on = false;
				SKSE::log::info("{} CAMERA-LOOK off (AA5).", kTag);
			}
			if (g_api->GetPhase(0x14) != DeDDowned::Phase::Downed) {
				g_look.yielded = false;
				g_look.noYield = false;   // S393
				g_look.liveSince = g_look.lastLive = 0.0f;
			}
			g_look.haveRot = false;
			return;
		}
		if (g_look.yielded) {
			// S393 the never-locked check: DeD stood aside because something else turns the camera. If the player's own
			// mouse / stick moves for a second and the camera does not turn at all, nothing is looking after the player:
			// DeD takes the camera back and keeps it for the rest of this down.
			static float moveSince = 0.0f, lastMove = 0.0f;
			static RE::NiMatrix3 rot0{};
			const bool moving = std::hypot(mdx, mdy) > 2.0f || std::hypot(g_in.rx, g_in.ry) > 0.3f;
			auto* root = cam->cameraRoot.get();
			if (moving && root) {
				if (moveSince <= 0.0f) {
					moveSince = Now();
					rot0 = root->world.rotate;
				}
				lastMove = Now();
				float diff = 0.0f;
				for (int r = 0; r < 3; ++r)
					for (int c = 0; c < 3; ++c) diff = std::max(diff, std::abs(root->world.rotate.entry[r][c] - rot0.entry[r][c]));
				if (diff > 0.002f) {
					moveSince = 0.0f;   // it turns: the engine (or a camera mod) looks after the player
				} else if (Now() - moveSince >= 1.0f) {
					moveSince = 0.0f;
					g_look.yielded = false;
					g_look.noYield = true;
					g_look.liveSince = g_look.lastLive = 0.0f;
					SKSE::log::info("{} CAMERA-LOOK takes the camera back: your mouse moved for 1 s and nothing turned it - DeD keeps it "
									"for the rest of this down (S393).", kTag);
				}
			} else if (Now() - lastMove > 0.3f) {
				moveSince = 0.0f;
			}
			if (g_look.yielded) return;
		}
		// S377 AC3 (your fight 15:29:20: DeD yielded on the first frame of the down - the engine's look input still held
		// the last mouse move of the fight, and the engine does not update it while the controls are off): DeD clears
		// the value after reading it each frame; only an input the engine keeps writing fresh for 0.5 s is a live
		// engine camera, and only that makes DeD stand aside.
		const bool turnedByOther = g_look.haveRot && std::hypot(tps->freeRotation.x - g_look.lastRot.x, tps->freeRotation.y - g_look.lastRot.y) > 0.0005f;
		const auto keepRot = [tps]() {
			g_look.lastRot = tps->freeRotation;
			g_look.haveRot = true;
		};
		if (std::hypot(ctl->data.lookInputVec.x, ctl->data.lookInputVec.y) > 0.0001f) {
			const float now = Now();
			if (!turnedByOther) g_look.liveSince = 0.0f;   // input the engine does not turn the camera with: not a live engine camera
			if (turnedByOther && (g_look.liveSince <= 0.0f || now - g_look.lastLive > 0.15f)) g_look.liveSince = now;
			g_look.lastLive = now;
			ctl->data.lookInputVec = RE::NiPoint2{ 0.0f, 0.0f };
			if (g_look.liveSince > 0.0f && now - g_look.liveSince >= 0.5f && !g_look.noYield) {   // the engine looks itself
				g_look.yielded = true;
				SKSE::log::info("{} CAMERA-LOOK yields: the engine writes its own look input (0.5 s) - it handles looking this down (AA5 / AC3).", kTag);
				return;
			}
		}
		if (!g_look.on) {
			g_look.on = true;
			g_look.savedFree = tps->freeRotationEnabled;
			SKSE::log::info("{} CAMERA-LOOK on: DeD turns the camera from the mouse / right stick while you are down (AA5).", kTag);
		}
		const float sens = IniFloat("fMouseHeadingSensitivity:Controls", 0.0125f);
		const float xs = GmstFloat("fMouseHeadingXScale", 0.02f), ys = GmstFloat("fMouseHeadingYScale", 0.85f);
		const float inv = IniBool("bInvertYValues:Controls", false) ? -1.0f : 1.0f;
		// S389 (user: "they seem to be up/down inverted", bInvertYValues 0): the raw mouse Y grows downward, the stick's
		// Y upward; the look input wants "up is positive". The mouse's Y is turned round here.
		RE::NiPoint2 look{ mdx * sens * xs * 50.0f + g_in.rx * 2.5f * a_dt, (-mdy * sens * xs * ys * 50.0f + g_in.ry * 1.5f * a_dt) * inv };
		if (std::hypot(look.x, look.y) < 0.00001f) {
			keepRot();
			return;
		}
		tps->freeRotationEnabled = true;
		tps->HandleLookInput(look);
		keepRot();
	}

	void CrawlFrame(float a_dt)
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!pc) return;
		const bool can = g_rawHold && !g_rawPaused && !PlayerHoldOn() && Setting("crawl.on") >= 0.5f && !pc->IsDead() &&
						 g_api->GetPhase(0x14) == DeDDowned::Phase::Downed && !InScene(pc) && !PlayerTurnAnimated() && !AfterActive() &&
						 !InHandback(0x14) && !g_encounter.load() && a_dt > 0.0f && a_dt < 0.25f &&   // S374 D-AA3: not in an encounter
						 !(RE::PlayerCamera::GetSingleton() && RE::PlayerCamera::GetSingleton()->IsInFreeCameraMode());   // S381 AE8: the keys fly the free camera
		{   // S374 AA5: the audit - a key held while down, every 5 s: what lets the crawl run or stops it
			static float auditAt = 0.0f;
			const auto raw = RawMove();
			if (g_api->GetPhase(0x14) == DeDDowned::Phase::Downed && std::hypot(raw.x, raw.y) >= 0.15f && Now() - auditAt > 5.0f) {
				auditAt = Now();
				auto* cam2 = RE::PlayerCamera::GetSingleton();
				std::uint32_t en = 0, st2 = 0;
				if (auto* map = RE::ControlMap::GetSingleton()) map->GetControlsState(en, st2);
				SKSE::log::info("{} CRAWL-AUDIT gates [raw hold {} paused {} AI hold {} crawl.on {} scene {} turn {} after {} handback {} encounter {}] "
								"-> {}; input raw ({:.2f}, {:.2f}) / engine ({:.2f}, {:.2f}), camera state {}, controls 0x{:03X} (AA5).",
					kTag, g_rawHold, g_rawPaused, PlayerHoldOn(), Setting("crawl.on") >= 0.5f, InScene(pc), PlayerTurnAnimated(), AfterActive(),
					InHandback(0x14), g_encounter.load(), can ? "crawls" : "held", raw.x, raw.y,
					RE::PlayerControls::GetSingleton() ? RE::PlayerControls::GetSingleton()->data.moveInputVec.x : 0.0f,
					RE::PlayerControls::GetSingleton() ? RE::PlayerControls::GetSingleton()->data.moveInputVec.y : 0.0f,
					cam2 && cam2->currentState ? static_cast<int>(cam2->currentState->id) : -1, en & 0xFFF);
			}
		}
		if (!can) {
			CrawlStop(pc, "not crawling now");
			g_crawl.haveLast = false;
			return;
		}
		auto* ctl = RE::PlayerControls::GetSingleton();
		auto* cam = RE::PlayerCamera::GetSingleton();
		if (!ctl || !cam) return;
		const auto pos = pc->GetPosition();
		if (g_crawl.moving && g_crawl.haveLast) g_crawl.engineMoved += std::hypot(pos.x - g_crawl.last.x, pos.y - g_crawl.last.y);
		RE::NiPoint2 in = ctl->data.moveInputVec;   // the engine's own, when it has any
		if (std::hypot(in.x, in.y) < 0.15f) in = RawMove();   // S374 AA5: else the raw keys / stick
		const float mag = std::min(1.0f, std::hypot(in.x, in.y));
		if (mag < 0.15f) {
			CrawlStop(pc, "no input");
			g_crawl.last = pos;
			g_crawl.haveLast = true;
			return;
		}
		// the camera's heading (its node's forward axis), then the input relative to it
		float camYaw = pc->GetAngleZ();
		if (cam->cameraRoot) {
			const auto& r = cam->cameraRoot->world.rotate;
			camYaw = std::atan2(r.entry[0][1], r.entry[1][1]);
		}
		const float want = camYaw + std::atan2(in.x, in.y);
		float delta = std::remainder(want - pc->GetAngleZ(), 6.2831853f);
		const float maxTurn = 2.6f * a_dt;   // about 150 degrees a second
		const float turn = std::clamp(delta, -maxTurn, maxTurn);
		pc->SetHeading(pc->GetAngleZ() + turn);
		// S376 AB2 (user: "The keys seemed to control the camera as well as movement"): the free-rotation camera is an
		// offset from the body's heading - turn it back by the same amount, so only the mouse turns the camera
		if (cam->currentState && (cam->currentState->id == RE::CameraStates::kThirdPerson || cam->currentState->id == RE::CameraStates::kBleedout))
			if (auto* tps = static_cast<RE::ThirdPersonState*>(cam->currentState.get()); tps && tps->freeRotationEnabled) tps->freeRotation.x -= turn;
		const float speed = 120.0f * std::clamp(Setting("crawl.speed"), 10.0f, 60.0f) / 100.0f * mag;   // 30% -> 36 units a second
		if (!g_crawl.moving) {
			g_crawl.moving = true;
			pc->NotifyAnimationGraph("moveStart");
			SKSE::log::info("{} CRAWL start: {:.0f} units/s (Y4).", kTag, speed);
		}
		SetActiveGraphFloat(pc, "Speed", speed);
		SetActiveGraphFloat(pc, "Direction", 0.0f);
		// the engine moved the player at least half a step itself this frame: no DeD step on top (adaptive)
		const float step = speed * a_dt;
		const float engineStep = g_crawl.haveLast ? std::hypot(pos.x - g_crawl.last.x, pos.y - g_crawl.last.y) : 0.0f;
		if (std::fabs(delta) < 1.0f && engineStep < step * 0.5f) {
			const float h = pc->GetAngleZ();
			const RE::NiPoint3 dir{ std::sin(h), std::cos(h), 0.0f };
			RE::NiPoint3 next = pos + dir * step;
			// a wall within 40 units ahead, at knee height (from outside the player's own capsule)
			const RE::NiPoint3 a = pos + dir * 30.0f + RE::NiPoint3{ 0.0f, 0.0f, 25.0f };
			const RE::NiPoint3 b = pos + dir * (30.0f + step + 40.0f) + RE::NiPoint3{ 0.0f, 0.0f, 25.0f };
			const bool wall = CrawlRay(pc, a, b) < 1.0f;
			// the ground under the step: 60 above to 120 below
			const RE::NiPoint3 up = next + RE::NiPoint3{ 0.0f, 0.0f, 60.0f };
			const RE::NiPoint3 dn = next - RE::NiPoint3{ 0.0f, 0.0f, 120.0f };
			const float g = CrawlRay(pc, up, dn);
			if (wall || g >= 1.0f) {
				if (++g_crawl.blocked % 60 == 1)
					SKSE::log::info("{} CRAWL blocked: {} (Y4).", kTag, wall ? "a wall ahead" : "no ground under the next step");
			} else {
				next.z = up.z + (dn.z - up.z) * g;
				pc->SetPosition(next, true);
				g_crawl.dedMoved += step;
				g_crawl.blocked = 0;
			}
		}
		g_crawl.last = pc->GetPosition();
		g_crawl.haveLast = true;
		if (Now() - g_crawl.logAt > 3.0f) {
			g_crawl.logAt = Now();
			SKSE::log::info("{} CRAWL moving: DeD {:.0f} units, the engine {:.0f} so far (Y4).", kTag, g_crawl.dedMoved, g_crawl.engineMoved);
		}
	}

	// ---- S374 AA5: while DeD holds the player, the bleedout camera state's own update (its orbit) is replaced by the
	// third-person one, so an engine / other-mod SetLifeState cannot take the camera over. No state switching.
	using CamUpdateFn = void (*)(RE::ThirdPersonState*, RE::BSTSmartPointer<RE::TESCameraState>&);
	CamUpdateFn g_tpsUpdate = nullptr;

	struct BleedoutCamUpdate
	{
		static void thunk(RE::BleedoutCameraState* a_this, RE::BSTSmartPointer<RE::TESCameraState>& a_next)
		{
			if (g_tpsUpdate && Active() && g_api && g_api->GetPhase(0x14) == DeDDowned::Phase::Downed) {
				static float logAt = 0.0f;
				if (Now() - logAt > 30.0f) {
					logAt = Now();
					SKSE::log::info("{} CAMERA: the bleedout camera behaves as third person while DeD holds you (AA5).", kTag);
				}
				g_tpsUpdate(a_this, a_next);
				return;
			}
			func(a_this, a_next);
		}
		static inline REL::Relocation<decltype(thunk)> func;
	};

	// ---- S374 AA4 (test of [S369b]: after LoreRim's respawn, first person with no controls - the engine's own
	// essential bleedout leaves the first-person graph in bleedout, and DeD's cure ran only after its own wake-ups):
	// belt: after ANY player bleedout ends and after a cell change within 60 s of a defeat, the full restore runs;
	// suspenders: a graph watch every 2 s (a graph at the bleedout iState for 2 s while alive and not down -> cleaned),
	// and for 120 s after a defeat the audit runs every 2 s and restores once more if something is still wrong.
	void RestoreAfterWake(const char* a_why, bool a_full);   // below (S369 W1)

	struct PostDefeat
	{
		bool  wasBleed = false;
		bool  wasDown = false;
		const RE::TESObjectCELL* cell = nullptr;
		float defeatAt = -1.0e9f;
		float graphBadSince = 0.0f;
		float nextCheck = 0.0f;
		int   extraRestores = 0;
	} g_pd;

	void NoteDefeatEnd(const char* a_why)
	{
		g_pd.defeatAt = Now();
		g_pd.extraRestores = 0;
		ScheduleRestore(a_why, true);
		SKSE::log::info("{} POST-DEFEAT watch: {} - the restore runs, the audit watches for 120 s (AA4).", kTag, a_why);
	}

	bool AnyGraphBleedout(RE::PlayerCharacter* a_pc)
	{
		if (g_iStateBleedout < 0) {
			std::int32_t v = -1;
			if (a_pc->GetGraphVariableInt("iState_NPCBleedout", v) && v >= 0) g_iStateBleedout = v;
		}
		if (g_iStateBleedout < 0) return false;
		auto mgr = GraphsOf(a_pc);
		if (!mgr) return false;
		for (const auto& g : mgr->graphs) {
			int v = -1;
			if (g && g->GetGraphVariableInt("iState", v) && v == g_iStateBleedout) return true;
		}
		return false;
	}

	void PostDefeatTick()
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!pc || pc->IsDead()) return;
		auto* st = pc->AsActorState();
		const bool bleed = st && st->IsBleedingOut() && !g_rawHold;   // the engine's / another mod's bleedout, not DeD's hold
		const bool down = g_api->GetPhase(0x14) != DeDDowned::Phase::None;
		if (g_pd.wasBleed && !bleed && !down) NoteDefeatEnd("a bleedout ended (the engine's or a respawn)");
		else if (g_pd.wasDown && !down && !AfterActive()) g_pd.defeatAt = Now();   // DeD's own ends run their own restore
		g_pd.wasBleed = bleed;
		g_pd.wasDown = down;
		const auto* cell = pc->GetParentCell();
		if (cell != g_pd.cell) {
			if (g_pd.cell && Now() - g_pd.defeatAt < 60.0f && !down) NoteDefeatEnd("a cell change after a defeat");
			g_pd.cell = cell;
			// S386 (user: "Baka applied pacification can also be cleared early if the player leaves the cell that holds the
			// pacified actor. This is not true of the DeD combat Downed states"): everyone held in a Baka down (kind "baka",
			// saved since S386) who is not in the player's new cell - an interior, or more than 6000 units away outdoors -
			// is released. The party is never touched here.
			std::vector<std::uint32_t> ids;
			{
				std::lock_guard lk(g_mx);
				ids.insert(ids.end(), g_posed.begin(), g_posed.end());
				for (const auto& [id, at] : g_downAt) ids.push_back(id);
				ids.insert(ids.end(), g_recovering.begin(), g_recovering.end());
			}
			std::sort(ids.begin(), ids.end());
			ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
			for (const auto id : ids) {
				if (id == 0x14 || g_api->GetPhase(id) == DeDDowned::Phase::None || KindOf(id) != "baka") continue;
				auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
				if (!a || a->IsDead() || IsCompanion(a)) continue;
				if (g_api->IsRestrained(id)) {   // S388 A2: a tied captive stays down for the time of their restraint
					SKSE::log::info("{} BAKA-DOWN kept: {} is restrained - leaving their cell does not free them (S388 A2).", kTag, Name(a));
					continue;
				}
				const auto* ac = a->GetParentCell();
				const bool inside = (cell && cell->IsInteriorCell()) || (ac && ac->IsInteriorCell());
				if (ac == cell || (!inside && a->GetDistance(pc) <= 6000.0f)) continue;
				SKSE::log::info("{} BAKA-DOWN released: {} - you left their cell (a Baka down does not outlast that; DeD's own downs do) (S386).", kTag, Name(a));
				g_api->Release(id);
			}
		}
		if (Now() < g_pd.nextCheck) return;
		g_pd.nextCheck = Now() + 2.0f;
		auto* ui = RE::UI::GetSingleton();
		if (down || bleed || InScene(pc) || (ui && ui->GameIsPaused())) {
			g_pd.graphBadSince = 0.0f;
			return;
		}
		if (AnyGraphBleedout(pc)) {
			if (g_pd.graphBadSince <= 0.0f) g_pd.graphBadSince = Now();
			else if (Now() - g_pd.graphBadSince >= 2.0f) {
				CleanPlayerGraphs("graph watch (AA4)");
				g_pd.graphBadSince = 0.0f;
			}
		} else {
			g_pd.graphBadSince = 0.0f;
		}
		if (Now() - g_pd.defeatAt < 120.0f && g_pd.extraRestores < 2) {   // the audit window: at most two more restores
			auto* cam = RE::PlayerCamera::GetSingleton();
			const int camId = cam && cam->currentState ? static_cast<int>(cam->currentState->id) : -1;
			std::uint32_t en = 0, sto = 0;
			if (auto* map = RE::ControlMap::GetSingleton()) map->GetControlsState(en, sto);
			const bool freeCam = cam && cam->IsInFreeCameraMode();   // S381 AE8: a free camera owns the camera and its controls
			const bool camBad = !freeCam && camId == RE::CameraStates::kBleedout;   // only DeD's own leftover
			const bool ctlBad = !freeCam && (en & 0x3) != 0x3;   // movement + looking
			if (camBad || ctlBad || AnyGraphBleedout(pc)) {
				++g_pd.extraRestores;
				SKSE::log::info("{} POST-DEFEAT audit: {}{}{} - restore again ({} of 2) (AA4).", kTag, camBad ? "camera stuck " : "",
					ctlBad ? "movement / looking off " : "", AnyGraphBleedout(pc) ? "a graph in bleedout" : "", g_pd.extraRestores);
				RestoreAfterWake("post-defeat audit (AA4)", true);
			}
		}
	}

	// ---- S374 27.6 (user: "I'd like there to be settings and functions that encourage them to perform these
	// actions"): companions and beaten enemies. Once a fight is won (no fight going on for 3 s) and enemies lie downed
	// (kind "enemy") near you: one persistent, non-forcing event per beaten enemy so the companions see the chance (it
	// informs, it forces no reply), and for each companion one roll of "Companions act on beaten enemies" -> one DeD
	// decision (companion_spoils) -> the outcome, through Baka when it is installed. While that decision runs the
	// companion is marked busy in SkyrimNet (one decision round).
	struct SpoilsState
	{
		float wonSince = 0.0f;
		std::unordered_set<std::uint32_t> asked;   // companions rolled this won fight
		std::unordered_set<std::uint32_t> told;    // enemies announced this won fight
		std::unordered_map<std::uint32_t, float> pending;   // companion -> asked at
		std::vector<std::pair<std::string, std::uint32_t>> targets;
		// S534 (the [S531] test: three companions rolled in the same tick and all went for the same man): a beaten enemy a
		// companion acts on is theirs for the rest of this won fight; leaving frees the enemy for the next companion
		std::unordered_map<std::uint32_t, std::uint32_t> claimed;   // enemy -> companion
		float actedAt = -100.0f;   // the last act: the next companion decides 3 s later
	} g_sp;

	const char* const kSpoils[] = { "sex", "harass", "tie", "strip", "rob", "execute", "leave" };

	void LootFor(RE::Actor* a_from, RE::PlayerCharacter* a_pc, RE::Actor* a_by)
	{
		auto* gold = RE::TESForm::LookupByID<RE::TESBoundObject>(0xF);
		std::int32_t g = 0;
		RE::TESBoundObject* best = nullptr;
		std::int32_t bestV = 0;
		for (auto& [obj, data] : a_from->GetInventory()) {
			if (!obj || data.first <= 0) continue;
			if (obj == gold) {
				g = data.first;
				continue;
			}
			auto* e = data.second.get();
			if (!e || e->IsQuestObject() || e->IsWorn() || !obj->GetPlayable() || obj->Is(RE::FormType::KeyMaster)) continue;
			if (const auto v = obj->GetGoldValue(); v > bestV && obj->GetName() && *obj->GetName()) {
				bestV = v;
				best = obj;
			}
		}
		std::string what;
		if (gold && g > 0) {
			a_from->RemoveItem(gold, g, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, a_pc);
			what = std::format("{} gold", g);
		}
		if (best) {
			a_from->RemoveItem(best, 1, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, a_pc);
			what += (what.empty() ? "" : " and ") + std::string(best->GetName());
		}
		if (!what.empty()) PapyrusNotify(std::format("{} hands you {}.", NameOf(a_by), what).c_str());   // draft (register 104)
		SKSE::log::info("{} SPOILS loot: {} hands you {} from {} (27.6).", kTag, Name(a_by), what.empty() ? "nothing" : what, Name(a_from));
	}

	void SpoilsAnswer(std::uint32_t a_c, std::string a_target, std::string a_top, std::unordered_map<std::string, float> a_probs,
		std::vector<std::pair<std::string, std::uint32_t>> a_targets)   // S451: the targets of THIS companion's ask
	{
		g_sp.pending.erase(a_c);
		if (PublicClearActorBusy) PublicClearActorBusy(a_c);
		auto* c = RE::TESForm::LookupByID<RE::Actor>(a_c);
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!c || c->IsDead() || !pc) return;
		std::uint32_t tid = a_targets.empty() ? 0 : a_targets.front().second;
		for (const auto& [k, id] : a_targets)
			if (k == Lower(Trim(a_target))) tid = id;
		auto* e = tid ? RE::TESForm::LookupByID<RE::Actor>(tid) : nullptr;
		if (!e || e->IsDead() || g_api->GetPhase(tid) != DeDDowned::Phase::Downed) {
			SKSE::log::info("{} SPOILS {}: the beaten enemy is gone - nothing (27.6).", kTag, Name(c));
			return;
		}
		if (const auto it = g_sp.claimed.find(tid); (it != g_sp.claimed.end() && it->second != a_c) || BakaBusy(tid)) {   // S534
			SKSE::log::info("{} SPOILS {}: {} is taken ({}) - nothing (S534).", kTag, Name(c), Name(e),
				it != g_sp.claimed.end() ? "another companion has them" : "Baka has them");
			return;
		}
		// weighted like the victors: the model's numbers x the level, a floor for every allowed outcome
		const float floorP = std::clamp(Setting("outcome.floor") / 100.0f, 0.0f, 0.5f);
		std::vector<std::pair<std::string, float>> w;
		float sum = 0.0f;
		std::string list;
		for (const char* k : kSpoils) {
			const auto key = std::format("spoils.{}", k);
			if (!std::strcmp(k, "rob") && !g_testQuiet) continue;   // S383: never robbery on an NPC
			if (Level(key.c_str()) <= 0 && std::strcmp(k, "leave")) continue;
			if (!NeedMet(NeedOf(key.c_str()))) continue;
			if (!PairOk(k, a_c, tid)) {   // S451: who with whom (the backstop; the ask offered only what is allowed)
				list += std::format("{} not allowed ", k);
				continue;
			}
			const auto it = a_probs.find(k);
			const int lvl = Level(key.c_str());
			float pr = it != a_probs.end() ? it->second : 0.0f;
			if (Setting("encounter.weighted") >= 0.5f && !a_probs.empty()) {   // S381: the AI x the levels
				if (std::strcmp(k, "leave")) pr = std::max({ pr, floorP, kLevelFloor[lvl] });
				pr *= kLevelMult[lvl];
			} else {   // S381: the levels alone
				pr = kLevelShare[lvl];
			}
			if (pr <= 0.0f) continue;
			w.emplace_back(k, pr);
			sum += pr;
			list += std::format("{} {:.2f} ", k, pr);
		}
		std::string act = a_top.empty() || sum <= 0.0f ? "leave" : Lower(Trim(a_top));   // S451: nothing allowed -> leave
		if (sum > 0.0f) {
			float r = std::uniform_real_distribution<float>(0.0f, sum)(g_rng);
			for (const auto& [k, pr] : w) {
				act = k;
				if ((r -= pr) <= 0.0f) break;
			}
		}
		if (g_testQuiet && !g_testSpoils.empty()) act = g_testSpoils;   // S375: the test's forced outcome
		SKSE::log::info("{} SPOILS {} -> {} on {} [{}] (27.6).", kTag, Name(c), act, Name(e), list);
		if (act != "nothing" && act != "leave") {
			NotePartyAction(e->GetFormID(), "a companion's spoils");   // S388
			g_sp.claimed[tid] = a_c;   // S534
			g_sp.actedAt = Now();
			SKSE::log::info("{} SPOILS claim: {} has {} for the rest of this won fight (S534).", kTag, Name(c), Name(e));
		}
		const std::string cn = NameOf(c), en = NameOf(e);
		const std::string line =
			act == "sex"     ? std::format("{} takes their pleasure with the beaten {}.", cn, en) :
			act == "harass"  ? std::format("{} handles the beaten {} roughly and mocks them.", cn, en) :
			act == "tie"     ? std::format("{} binds the beaten {} and leaves them tied.", cn, en) :
			act == "strip"   ? std::format("{} strips the beaten {} of their gear.", cn, en) :
			act == "rob"     ? std::format("{} goes through the beaten {}'s pockets.", cn, en) :
			act == "execute" ? std::format("{} finishes the beaten {} where they lie.", cn, en) :
							   std::format("{} leaves the beaten {} where they lie.", cn, en);
		Beat("speak.spoils", "ded_downed_beat", line, c, e, "a companion and a beaten enemy");   // drafts (register 104)
		if (act == "rob") LootFor(e, pc, c);
		else if (act != "leave") {   // Baka runs it: the companion joins first (the list a victor's outcome uses), then the outcome
			SendModEvent("DeD_DownedVictorJoin", c, "");
			SendModEvent("DeD_CompanionSpoils", e, act);
		}
	}

	// S451: an enemy from the AI's shares (else its pick, else by lot)
	std::uint32_t PickFrom(const std::vector<std::pair<std::string, std::uint32_t>>& a_t, const std::string& a_choice,
		const std::unordered_map<std::string, float>& a_p)
	{
		if (a_t.empty()) return 0;
		float sum = 0.0f;
		for (const auto& [k, id] : a_t)
			if (const auto it = a_p.find(k); it != a_p.end()) sum += std::max(it->second, 0.0f);
		if (sum > 0.0f) {
			float r = std::uniform_real_distribution<float>(0.0f, sum)(g_rng);
			std::uint32_t last = 0;
			for (const auto& [k, id] : a_t) {
				const auto it = a_p.find(k);
				const float x = it != a_p.end() ? std::max(it->second, 0.0f) : 0.0f;
				if (x <= 0.0f) continue;
				last = id;
				if ((r -= x) <= 0.0f) return id;
			}
			if (last) return last;
		}
		for (const auto& [k, id] : a_t)
			if (k == a_choice) return id;
		return a_t[std::uniform_int_distribution<std::size_t>(0, a_t.size() - 1)(g_rng)].second;
	}

	// S451 (user: "unavailable options don't reach it at all"): one companion's spoils ask. Per enemy only the outcomes who
	// with whom allows; an enemy with nothing but leaving is not offered. When the outcomes differ between the enemies
	// left, the AI picks the enemy first (targetonly: the same decision without the outcome question), then is asked
	// about that enemy alone (a_forced).
	void AskSpoils(RE::Actor* a_c, const std::vector<RE::Actor*>& a_enemies, RE::PlayerCharacter* a_pc, std::uint32_t a_forced)
	{
		if (!a_c || !a_pc) return;
		const auto cid = a_c->GetFormID();
		std::vector<std::pair<std::string, std::uint32_t>> tlist;
		nlohmann::json targets = nlohmann::json::array();
		std::unordered_map<std::uint32_t, std::vector<std::string>> by;
		std::string refused;
		for (auto* e : a_enemies) {
			if (!e || e->IsDead() || (a_forced && e->GetFormID() != a_forced)) continue;
			std::vector<std::string> mine;
			bool any = false;
			for (const char* k : kSpoils) {
				const auto key = std::format("spoils.{}", k);
				const bool on = (Level(key.c_str()) > 0 || !std::strcmp(k, "leave")) && NeedMet(NeedOf(key.c_str())) &&
				                (std::strcmp(k, "rob") != 0 || g_testQuiet);   // S383: never robbery on an NPC
				if (!on) continue;
				if (!PairOk(k, cid, e->GetFormID())) {
					refused += std::format("{}:{} ", NameOf(e), k);
					continue;
				}
				mine.emplace_back(k);
				if (std::strcmp(k, "leave")) any = true;
			}
			if (!any) continue;
			const auto key = std::format("e{}", tlist.size());
			tlist.emplace_back(key, e->GetFormID());
			by[e->GetFormID()] = std::move(mine);
			const char* n = e->GetDisplayFullName();
			targets.push_back({ { "key", key }, { "id", e->GetFormID() }, { "name", (n && *n) ? n : "?" } });
		}
		if (!refused.empty())
			SKSE::log::info("{} PAIR spoils {}: not allowed [{}] -> {} enem{} left (S451).", kTag, Name(a_c), refused, tlist.size(), tlist.size() == 1 ? "y" : "ies");
		if (tlist.empty()) {
			SKSE::log::info("{} SPOILS {}: who with whom allows nothing on any beaten enemy here - nothing (S451).", kTag, Name(a_c));
			return;
		}
		bool mixed = false;
		for (const auto& [k, id] : tlist)
			if (by[id] != by[tlist.front().second]) mixed = true;
		nlohmann::json offer = nlohmann::json::object();
		for (const char* k : kSpoils) offer[k] = false;
		if (!mixed)
			for (const auto& k : by[tlist.front().second]) offer[k] = true;
		if (mixed) SKSE::log::info("{} PAIR spoils {}: the outcomes differ between the enemies - the enemy is asked first (S451).", kTag, Name(a_c));
		std::string loc;
		if (auto* l = a_pc->GetCurrentLocation(); l && l->GetName()) loc = l->GetName();
		const auto ctx = utf8safe::Dump(nlohmann::json{ { "companionId", cid }, { "targets", targets }, { "location", loc }, { "offer", offer },
			{ "targetonly", mixed } });
		if (g_testQuiet) {   // S375: the test answers
			SpoilsAnswer(cid, "e0", g_testSpoils.empty() ? "leave" : g_testSpoils, { { g_testSpoils.empty() ? "leave" : g_testSpoils, 1.0f } }, tlist);
			return;
		}
		if (!PublicSendCustomDecisionToLLM) return;
		if (PublicSetActorBusy) PublicSetActorBusy(cid, "DeD: deciding about a beaten enemy");
		g_sp.pending[cid] = Now();
		std::vector<std::uint32_t> eids;
		for (auto* e : a_enemies)
			if (e) eids.push_back(e->GetFormID());
		const bool queued = PublicSendCustomDecisionToLLM("ded_downed/companion_spoils", ctx.c_str(), 0,
			[cid, tlist, mixed, eids](const char*, const char* a_json, int a_success) {
				std::string target, top;
				std::unordered_map<std::string, float> probs, tprobs;
				if (a_success == 1 && a_json) {
					const auto j = nlohmann::json::parse(a_json, nullptr, false);
					if (j.is_object() && j.contains("answers")) {
						const auto& an = j["answers"];
						if (an.contains("target")) {
							target = an["target"].value("choice", std::string{});
							if (an["target"].contains("probabilities") && an["target"]["probabilities"].is_object())
								for (auto& [k, v] : an["target"]["probabilities"].items())
									if (v.is_number()) tprobs[Lower(Trim(k))] = v.get<float>();
						}
						if (an.contains("action")) {
							top = an["action"].value("choice", std::string{});
							if (an["action"].contains("probabilities") && an["action"]["probabilities"].is_object())
								for (auto& [k, v] : an["action"]["probabilities"].items())
									if (v.is_number()) probs[Lower(Trim(k))] = v.get<float>();
						}
					}
				}
				if (mixed) {   // S451: the enemy first, then its own outcomes
					SKSE::GetTaskInterface()->AddTask([cid, tlist, target, tprobs, eids]() {
						g_sp.pending.erase(cid);
						if (PublicClearActorBusy) PublicClearActorBusy(cid);
						const auto pick = PickFrom(tlist, Lower(Trim(target)), tprobs);
						auto* c = RE::TESForm::LookupByID<RE::Actor>(cid);
						auto* pc = RE::PlayerCharacter::GetSingleton();
						std::vector<RE::Actor*> es;
						for (const auto id : eids)
							if (auto* e = RE::TESForm::LookupByID<RE::Actor>(id)) es.push_back(e);
						SKSE::log::info("{} PAIR spoils {:08X}: enemy first -> {:08X}; now its own outcomes (S451).", kTag, cid, pick);
						if (c && pc && !c->IsDead() && pick) AskSpoils(c, es, pc, pick);
					});
					return;
				}
				SKSE::GetTaskInterface()->AddTask([cid, target, top, probs, tlist]() { SpoilsAnswer(cid, target, top, probs, tlist); });
			});
		if (!queued) {
			g_sp.pending.erase(cid);
			if (PublicClearActorBusy) PublicClearActorBusy(cid);
		}
	}

	void SpoilsTick()
	{
		for (auto it = g_sp.pending.begin(); it != g_sp.pending.end();) {   // a decision that never came back
			if (Now() - it->second > 25.0f) {
				if (PublicClearActorBusy) PublicClearActorBusy(it->first);
				SKSE::log::info("{} SPOILS {:08X}: no answer in 25 s - nothing (27.6).", kTag, it->first);
				it = g_sp.pending.erase(it);
			} else {
				++it;
			}
		}
		if (Level("spoils.chance") <= 0) return;
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!pc || pc->IsDead() || g_api->GetPhase(0x14) != DeDDowned::Phase::None || g_encounter.load() || AfterActive() || InScene(pc)) return;
		if (FightGoingOn(pc)) {   // a new fight: everyone may be asked again after it
			g_sp.wonSince = 0.0f;
			g_sp.asked.clear();
			g_sp.told.clear();
			g_sp.claimed.clear();   // S534
			return;
		}
		const float radius = Setting("encounter.radius");
		std::vector<RE::Actor*> enemies, comps;
		if (auto* pl = RE::ProcessLists::GetSingleton())
			pl->ForEachHighActor([&](RE::Actor* a) {
				if (!a || a->IsDead() || a->GetDistance(pc) > radius) return RE::BSContainer::ForEachResult::kContinue;
				if (IsCompanion(a)) {
					if (g_api->GetPhase(a->GetFormID()) == DeDDowned::Phase::None && !a->IsInCombat() && !InScene(a)) comps.push_back(a);
				} else if (g_api->GetPhase(a->GetFormID()) == DeDDowned::Phase::Downed && !InScene(a) && PartyEnemy(a->GetFormID()) &&
						   KindOf(a->GetFormID()) != "baka") {   // S384 / S386: only the party's enemies are "beaten enemies"
					enemies.push_back(a);
				}
				return RE::BSContainer::ForEachResult::kContinue;
			});
		if (enemies.empty()) {
			g_sp.wonSince = 0.0f;
			return;
		}
		std::vector<RE::Actor*> open;   // S534: those nobody has yet
		for (auto* e : enemies)
			if (!g_sp.claimed.contains(e->GetFormID()) && !BakaBusy(e->GetFormID())) open.push_back(e);
		if (g_sp.wonSince <= 0.0f) {
			g_sp.wonSince = Now();
			return;
		}
		if (Now() - g_sp.wonSince < 3.0f) return;
		for (auto* e : enemies)   // the context, no forced reply
			if (g_sp.told.insert(e->GetFormID()).second)
				Narrate("ded_downed_beaten", std::format("{} lies beaten on the ground, at the mercy of {} and their companions.", NameOf(e), NameOf(pc)), e, pc);   // draft
		if (!PublicSendCustomDecisionToLLM && !g_testQuiet) return;
		static const int kChance[] = { 0, 15, 35, 60, 85 };
		const int chance = !g_testSpoils.empty() ? 100 : kChance[Level("spoils.chance")];
		if (open.empty() || !g_sp.pending.empty() || Now() - g_sp.actedAt < 3.0f) return;   // S534: one companion at a time
		for (auto* c : comps) {
			if (BakaBusy(c->GetFormID())) continue;   // S534: with someone already - asked afterwards
			if (std::ranges::any_of(g_sp.claimed, [&](const auto& kv) { return kv.second == c->GetFormID(); })) continue;
			if (!g_sp.asked.insert(c->GetFormID()).second || g_sp.pending.contains(c->GetFormID())) continue;
			const int roll = std::uniform_int_distribution<int>(0, 99)(g_rng);
			SKSE::log::info("{} SPOILS roll {}: chance {} roll {} -> {} ({} beaten enem{} near) (27.6).", kTag, Name(c), chance, roll,
				roll < chance ? "decides" : "no", open.size(), open.size() == 1 ? "y" : "ies");
			if (roll >= chance) continue;
			AskSpoils(c, open, pc, 0);   // S451: per enemy, only what who with whom allows
			break;   // S534: the next one only after this answer
		}
	}

	// ---- S374 AA9 (test of [S369b]: a bandit would not commit to attacks for a minute): while a party member is
	// down, every 2 s, each non-party actor in combat within 4096 units - log only
	void CombatTrace()
	{
		static float at = 0.0f;
		if (Now() - at < 2.0f) return;
		at = Now();
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!pc) return;
		bool partyDown = g_api->GetPhase(0x14) == DeDDowned::Phase::Downed;
		auto* pl = RE::ProcessLists::GetSingleton();
		if (!pl) return;
		if (!partyDown)
			pl->ForEachHighActor([&](RE::Actor* a) {
				if (a && IsCompanion(a) && g_api->GetPhase(a->GetFormID()) == DeDDowned::Phase::Downed) partyDown = true;
				return RE::BSContainer::ForEachResult::kContinue;
			});
		if (!partyDown) return;
		pl->ForEachHighActor([&](RE::Actor* a) {
			if (!a || a->IsDead() || IsCompanion(a) || !a->IsInCombat() || a->GetDistance(pc) > 4096.0f) return RE::BSContainer::ForEachResult::kContinue;
			const auto t = a->GetActorRuntimeData().currentCombatTarget.get();
			auto* av = a->AsActorValueOwner();
			const float stam = av->GetPermanentActorValue(RE::ActorValue::kStamina);
			SKSE::log::info("{} COMBAT-TRACE {}: target {} {:.0f} u, detects {}, stamina {:.0f}%, {}, {} (AA9).", kTag, Name(a),
				t ? Name(t.get()) : std::string("none"), t ? a->GetDistance(t.get()) : 0.0f,
				t ? a->RequestDetectionLevel(t.get()) : -1, stam > 0.0f ? av->GetActorValue(RE::ActorValue::kStamina) / stam * 100.0f : 0.0f,
				a->AsActorState()->IsWeaponDrawn() ? "drawn" : "sheathed", a->IsAttacking() ? "attacking" : "not attacking");
			return RE::BSContainer::ForEachResult::kContinue;
		});
	}

	// S516 (the user: the release test kit replaces every earlier test run, buttons included): the S375 Downed test
	// harness (its steps, spawns, quiet mode and the DeD_DownedTest event) is gone; the kit is a separate test-only mod
	// that drives DeD Defeat through its public API and is never in a dist.

	// ---- H4: timers ----
	// ---- S436 A: "Enslave [DOM]". DeD lets go, then after a short wait makes the same calls as DOM's own capture perk
	// (DOMAbductionPerk.DOMCapture): DOMBeingCaptured rank 2 -> DOM_SlaveManager.Capture(actor, "BleedOutStart") ->
	// TrainResignation(20) on the slave it returns. None: the faction goes, DeD puts the person back down, one short message.
	struct DomPending { std::uint32_t id = 0; float at = 0.0f; };
	std::vector<DomPending> g_domPending;   // game thread

	std::string DomRefusal(RE::Actor* a)
	{
		if (!HasPlugin(kDOM)) return "Diary of Mine is not loaded";
		if (!a || a->IsDead()) return "dead or gone";
		if (a->IsPlayerRef() || IsCompanion(a) || a->IsPlayerTeammate()) return "a follower";
		if (a->IsChild()) return "a child";
		if (!IsHumanoid(a)) return "not a person";
		if (a->IsEssential() || a->IsProtected()) return "essential or protected";
		if (DomHandsOff(a)) return "already DOM's";
		if (auto* ex = DomFaction(kDomExcluded); ex && a->IsInFaction(ex)) return "excluded in DOM";
		if (InScene(a)) return "in a scene";
		return {};
	}

	void DomFailed(std::uint32_t a_id, const char* a_why)
	{
		auto* a = RE::TESForm::LookupByID<RE::Actor>(a_id);
		{
			std::lock_guard lk(g_domMx);
			g_domHandsOff.erase(a_id);
		}
		auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		auto* bc = DomFaction(kDomBeingCaptured);
		if (a && bc && vm && a->IsInFaction(bc)) {
			auto* policy = vm->GetObjectHandlePolicy();
			const auto h = policy ? policy->GetHandleForObject(static_cast<RE::VMTypeID>(RE::Actor::FORMTYPE), a) : 0;
			RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
			auto* args = RE::MakeFunctionArguments(static_cast<RE::TESFaction*>(bc));
			if (h) vm->DispatchMethodCall2(h, "Actor", "RemoveFromFaction", args, cb);
			delete args;
		}
		const bool down = a && !a->IsDead() && g_api->DownActor(a_id, 0x14, "lethal");
		SKSE::log::info("{} DOM RETURNED NOTHING for {}: {} - {} (A, S436).", kTag, Name(a), a_why, down ? "DeD puts them back down" : "not put back down");
		if (a && !a->IsDead()) PapyrusNotify(std::format("DOM could not take {}.", a->GetDisplayFullName()).c_str());   // draft (register 131)
	}

#pragma push_macro("GetObject")
#undef GetObject   // windows.h maps it to GetObjectA
	struct DomCaptureCb : RE::BSScript::IStackCallbackFunctor
	{
		explicit DomCaptureCb(std::uint32_t a_id) : id(a_id) {}
		void operator()(RE::BSScript::Variable a_result) override
		{
			const auto who = id;
			if (a_result.IsObject() && !a_result.IsNoneObject()) {
				if (auto obj = a_result.GetObject()) {
					auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
					RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
					auto* args = RE::MakeFunctionArguments(20.0f);
					const bool ok = vm && vm->DispatchMethodCall2(obj->GetHandle(), "DOM_Mind", "TrainResignation", args, cb);
					delete args;
					SKSE::log::info("{} DOM TOOK {:08X}: DOM returned its slave; resignation +20 {} - DeD is done with them (A, S436).", kTag, who,
						ok ? "asked" : "NOT sent");
					return;
				}
			}
			SKSE::GetTaskInterface()->AddTask([who]() { DomFailed(who, "Capture returned None"); });
		}
		void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&) override {}
		std::uint32_t id;
	};

#pragma pop_macro("GetObject")

	struct DomRankCb : RE::BSScript::IStackCallbackFunctor   // the rank first, then the capture (the order of DOM's perk)
	{
		DomRankCb(std::uint32_t a_id, RE::VMHandle a_quest) : id(a_id), quest(a_quest) {}
		void operator()(RE::BSScript::Variable) override
		{
			auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
			auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
			bool ok = false;
			if (vm && a) {
				RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb{ new DomCaptureCb(id) };
				auto* args = RE::MakeFunctionArguments(static_cast<RE::Actor*>(a), RE::BSFixedString("BleedOutStart"));
				ok = vm->DispatchMethodCall2(quest, "DOM_SlaveManager", "Capture", args, cb);
				delete args;
			}
			SKSE::log::info("{} DOM CAPTURE {:08X}: DOM_SlaveManager.Capture {} (A, S436).", kTag, id, ok ? "called" : "NOT called");
			if (!ok) {
				const auto who = id;
				SKSE::GetTaskInterface()->AddTask([who]() { DomFailed(who, "the call could not be made"); });
			}
		}
		void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&) override {}
		std::uint32_t id;
		RE::VMHandle  quest;
	};

	void DomCapture(std::uint32_t a_id)
	{
		auto* a = RE::TESForm::LookupByID<RE::Actor>(a_id);
		auto* dh = RE::TESDataHandler::GetSingleton();
		auto* q = dh ? dh->LookupForm<RE::TESQuest>(kDomManagerQuest, kDOM) : nullptr;
		auto* bc = DomFaction(kDomBeingCaptured);
		auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
		if (!a || a->IsDead()) {
			SKSE::log::info("{} DOM CAPTURE dropped for {:08X}: dead or gone before DOM's turn (A, S436).", kTag, a_id);
			return;
		}
		if (!q || !bc || !policy || !vm->TypeIsValid("DOM_SlaveManager")) {
			DomFailed(a_id, "DOM's manager quest, faction or script not found");
			return;
		}
		if (a->IsInFaction(bc)) {
			SKSE::log::info("{} DOM CAPTURE skipped for {}: DOM is already taking them (A, S436).", kTag, Name(a));
			return;
		}
		const auto qh = policy->GetHandleForObject(static_cast<RE::VMTypeID>(RE::TESQuest::FORMTYPE), q);
		const auto ah = policy->GetHandleForObject(static_cast<RE::VMTypeID>(RE::Actor::FORMTYPE), a);
		if (!qh || !ah) {
			DomFailed(a_id, "no script handle");
			return;
		}
		RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb{ new DomRankCb(a_id, qh) };
		auto* args = RE::MakeFunctionArguments(static_cast<RE::TESFaction*>(bc), std::int32_t{ 2 });
		const bool ok = vm->DispatchMethodCall2(ah, "Actor", "SetFactionRank", args, cb);
		delete args;
		SKSE::log::info("{} DOM CAPTURE asked for {}: DOMBeingCaptured 2, then Capture(BleedOutStart) {} (A, S436).", kTag, Name(a), ok ? "" : "- NOT sent");
		if (!ok) DomFailed(a_id, "SetFactionRank could not be called");
	}

	void DomEnslave(std::uint32_t a_id)
	{
		auto* a = RE::TESForm::LookupByID<RE::Actor>(a_id);
		if (const auto why = DomRefusal(a); !why.empty()) {
			SKSE::log::info("{} DOM ENSLAVE refused for {}: {} (A, S436).", kTag, Name(a), why);
			if (a) PapyrusNotify(std::format("{} can't be taken.", a->GetDisplayFullName()).c_str());   // draft (register 131)
			return;
		}
		{
			std::lock_guard lk(g_domMx);
			g_domHandsOff.insert(a_id);
		}
		const bool held = g_api->GetPhase(a_id) != DeDDowned::Phase::None;
		if (held) g_api->Release(a_id);
		g_domPending.push_back({ a_id, Now() + 1.5f });
		SKSE::log::info("{} DOM LET GO {}: {} - DOM's capture in 1.5 s (A, S436).", kTag, Name(a), held ? "DeD's down released" : "not held by DeD");
	}

	// every frame: the pending captures; once a second: B1, DOM's own capture of someone DeD holds
	void DomTick()
	{
		if (!g_domPending.empty()) {
			const float now = Now();
			std::vector<std::uint32_t> due;
			std::erase_if(g_domPending, [&](const DomPending& p) {
				if (p.at > now) return false;
				due.push_back(p.id);
				return true;
			});
			for (const auto id : due) DomCapture(id);
		}
		static float next = 0.0f;
		if (Now() < next) return;
		next = Now() + 1.0f;
		if (!HasPlugin(kDOM)) return;
		auto* bc = DomFaction(kDomBeingCaptured);
		auto* af = DomFaction(kDomActor);
		std::vector<std::uint32_t> held;
		{
			std::lock_guard lk(g_mx);
			for (const auto& [id, at] : g_downAt)
				if (id != 0x14) held.push_back(id);
		}
		for (const auto id : held) {
			auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
			if (!a || a->IsDead() || !((bc && a->IsInFaction(bc)) || (af && a->IsInFaction(af)))) continue;
			bool fresh = false;
			{
				std::lock_guard lk(g_domMx);
				fresh = g_domHandsOff.insert(id).second;
			}
			if (g_api->GetPhase(id) != DeDDowned::Phase::None) g_api->Release(id);
			if (fresh) SKSE::log::info("{} DOM HANDS-OFF {}: DOM is taking them - DeD lets go (B1, S436).", kTag, Name(a));
		}
	}

	void StuckHealTick();   // below (S500)

	// ---- S529 the second clock (a player's report; the log: 08:50:31 - 08:56:40 the player's
	// update was not called while the bandits fought on): every DeD Defeat clock ran on PlayerCharacter::Update alone. Now
	// FrameTick is called from there as before, and when that call stays away for half a second while the game runs, from the
	// game's main thread through SKSE's task queue, until it comes back. Never both, never while the game is paused.
	std::atomic<float> g_playerTickAt{ 0.0f };
	std::atomic<bool>  g_clockQueued{ false };
	constexpr float    kClockQuiet = 0.5f;
	float              g_downRun = 0.0f;   // S530: seconds the player has been down, pauses not counted

	void ClockReport(RE::PlayerCharacter* a_pc, float a_quiet)
	{
		std::string menus;
		if (auto* ui = RE::UI::GetSingleton())
			for (auto& [name, entry] : ui->menuMap)
				if (entry.menu && entry.menu->OnStack()) menus += (menus.empty() ? "" : ", ") + std::string(name.c_str());
		const auto vtbl = *reinterpret_cast<std::uintptr_t*>(a_pc);
		const auto slot = *reinterpret_cast<std::uintptr_t*>(vtbl + 8 * (REL::Module::IsVR() ? 0xAF : 0xAD));
		char path[MAX_PATH]{};
		HMODULE mod = nullptr;
		std::string who = "?";
		if (::GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCSTR>(slot), &mod) && mod &&
			::GetModuleFileNameA(mod, path, MAX_PATH)) {
			who = path;
			if (const auto s = who.find_last_of("\\/"); s != std::string::npos) who = who.substr(s + 1);
		}
		auto* st = a_pc->AsActorState();
		auto* cam = RE::PlayerCamera::GetSingleton();
		SKSE::log::info("{} CLOCK: the player's update has been quiet for {:.1f} s while the game runs - DeD's second clock ticks (S529). Called first by: {}; "
						"menus open [{}]; life {}, AI driven {}, camera {}, in a scene {}.", kTag, a_quiet, who, menus,
			st ? static_cast<int>(st->GetLifeState()) : -1, static_cast<bool>(a_pc->GetPlayerRuntimeData().playerFlags.aiControlledToPos),
			cam && cam->currentState ? static_cast<int>(cam->currentState->id) : -1, InScene(a_pc));
	}

	void FrameTick(float a_delta);   // below

	void ClockTask()   // the game's main thread
	{
		static float last = 0.0f, since = 0.0f, reportAt = 0.0f;
		g_clockQueued = false;
		const float now = Now();
		const float dt = std::clamp(now - last, 0.0f, 0.1f);
		last = now;
		const float quiet = now - g_playerTickAt.load();
		if (quiet < kClockQuiet) {
			if (since > 0.0f) SKSE::log::info("{} CLOCK: the player's update is back after {:.1f} s (S529).", kTag, now - since);
			since = 0.0f;
			return;
		}
		auto* ui = RE::UI::GetSingleton();
		auto* main = RE::Main::GetSingleton();
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!Active() || !ui || !main || !pc || !pc->GetParentCell() || !pc->Is3DLoaded()) return;
		if (ui->GameIsPaused() || main->GetRuntimeData().freezeTime || ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME) || ui->IsMenuOpen(RE::MainMenu::MENU_NAME)) return;
		// the pause may have ended this very moment: the player's own update gets half a second of running game first
		static float ran = 0.0f, ranAt = 0.0f;
		ran = now - ranAt < 0.3f ? ran + dt : 0.0f;
		ranAt = now;
		if (ran < kClockQuiet) return;
		if (since <= 0.0f || now - reportAt > 30.0f) {
			if (since <= 0.0f) since = now;
			reportAt = now;
			ClockReport(pc, quiet);
		}
		FrameTick(dt);
	}

	void ClockStart()   // once, at arming: a thread that only asks for the task while the player's update is quiet
	{
		static bool started = false;
		if (started) return;
		started = true;
		g_playerTickAt = Now();
		std::thread([]() {
			for (;;) {
				std::this_thread::sleep_for(std::chrono::milliseconds(33));
				if (!g_armed || Now() - g_playerTickAt.load() < kClockQuiet * 0.8f || g_clockQueued.exchange(true)) continue;
				SKSE::GetTaskInterface()->AddTask([]() { ClockTask(); });
			}
		}).detach();
		SKSE::log::info("{} CLOCK: the second clock is ready (S529).", kTag);
	}

	struct PlayerUpdate
	{
		static void thunk(RE::PlayerCharacter* a_this, float a_delta)
		{
			func(a_this, a_delta);
			g_playerTickAt = Now();   // S529
			FrameTick(a_delta);
		}
		static inline REL::Relocation<decltype(thunk)> func;
	};

	void FrameTick(float a_delta)
	{
		{
			if (!Active()) {
				if (g_armed && !g_moduleOn && g_api) g_api->Tick(a_delta);   // S384: switched off - ties and stand-downs still run out
				return;
			}
			PauseGapTick();   // S389: before anything reads a clock this frame
			g_api->Tick(a_delta);
			g_downRun = g_api->GetPhase(0x14) == DeDDowned::Phase::Downed ? g_downRun + a_delta : 0.0f;   // S530
			if (g_moduleOffPending && !AfterActive()) {   // S388 A1
				g_moduleOffPending = false;
				if (Setting("module.on") < 0.5f) {
					SKSE::log::info("{} MODULE off: the after-sequence is over - switching off now (S388 A1).", kTag);
					ModuleSwitch(false);
					return;
				}
			}
			DiagWatchTick();   // S363 (log only)
			HandbackFrame();     // S363 M3
			HoldDownedFrame();   // S363 M5
			PlayerPoseFrame();   // S363 P3
			CrawlFrame(a_delta); // S369 Y4
			LookFrame(a_delta);  // S374 AA5
			CameraYieldFrame();  // S381 AE8
			NpcCreatureTick();   // S385
			HygieneTick();       // S386
			EnemyHoldTick();     // S388
			BystanderHoldTick(); // S523
			StuckHealTick();     // S500
			VictorWatchTick();   // S389
			FellowHelpTick();    // S405
			WakeGraceTick();     // S392
			EscapeTick();        // S397
			TieTick();           // S432
			DomTick();           // S436
			if (g_api->GetSetting("state.panic", 0.0f) >= 0.5f) {   // S397: Panic Reset (DeDService.PanicRelease)
				g_api->SetSetting("state.panic", 0.0f);
				if (g_enc.stage != Encounter::Stage::Idle || g_encounter.load()) EncounterAbort("panic reset", 0.0f);
				else SKSE::log::info("{} PANIC: no encounter running (S397).", kTag);
			}
			{   // S393: Cinemacam's camera, borrowed while you are down or the "after" runs (not while a free camera is on)
				auto* pcam = RE::PlayerCamera::GetSingleton();
				const bool down = g_api->GetPhase(0x14) == DeDDowned::Phase::Downed || AfterActive();
				const bool freeCam = pcam && pcam->IsInFreeCameraMode();
				auto* pcs = RE::PlayerCharacter::GetSingleton();
				const bool scene = pcs && InScene(pcs);
				const bool look = Setting("camera.look") >= 0.5f;   // S397: only when DeD turns the camera itself
				CinemacamHold(down && !freeCam && !scene && look,
					!down ? "you are up" : freeCam ? "a free camera is on" : scene ? "a scene has you" : !look ? "DeD does not turn the camera" : "you are down");
			}
			ReposeFrame();       // S377 AC2
			PassOutFrame();      // S363 U4
			static float acc = 0.0f;
			acc += a_delta;
			if (acc >= 1.0f) {
				const float dt = acc;
				acc = 0.0f;
				HoldInjured();
				WatchDowned(dt);   // S345 (D-A60)
				UpdateEncounter();   // S347 (spec 19.2)
				UpdateAssaults();    // S349 (D-A53)
				UpdateParleys();     // S352 (spec 7.1)
				ReviveUpdate();      // S363 R2-R5
				RefreshUnseen();     // S363 L2
				PressEPerkTick();    // S363 L5
				CreatureTick();      // S363 O3 / E8
				if (g_api->GetPhase(0x14) == DeDDowned::Phase::None && !g_rawHold) ResetBleedoutCamera("watchdog");   // S363 T1
				PlayerHoldTick();    // S363 O1
				RestoreTick();       // S369 W1
				PostDefeatTick();    // S374 AA4
				CombatTrace();       // S374 AA9
				SpoilsTick();        // S374 27.6
				if (auto* pc = RE::PlayerCharacter::GetSingleton()) UpdateAfter(pc);   // S348 (spec 19.4)
			}
		}
	}

	// ---- H5: activation on a Downed actor opens the DeD panel on them ----
	// S363 L5: the player hands a downed companion the strongest health potion (DeDService GiveHealing) and kneels; the
	// heal plays out (H2). In combat from the activation, out of combat from the downed menu.
	bool LookAllowed()
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		return pc && !pc->IsDead() && g_api->GetPhase(0x14) == DeDDowned::Phase::Downed && !InScene(pc) && !PlayerTurnAnimated() &&
			   !AfterActive() && !InHandback(0x14);
	}

	bool HasHealthPotion(RE::Actor* a_actor)
	{
		for (auto& [obj, data] : a_actor->GetInventory()) {
			if (!obj || data.first <= 0 || !obj->Is(RE::FormType::AlchemyItem)) continue;
			auto* al = obj->As<RE::AlchemyItem>();
			if (!al || al->IsPoison() || al->IsFood()) continue;
			for (auto* e : al->effects)
				if (e && e->baseEffect && !e->baseEffect->IsDetrimental() && e->baseEffect->data.primaryAV == RE::ActorValue::kHealth) return true;
		}
		return false;
	}

	bool GivePotionByPlayer(RE::Actor* a_target, const char* a_why)
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!pc || !a_target || !g_api || !g_api->GiveHealing) return false;
		if (g_api->GiveHealing(pc->GetFormID(), a_target->GetFormID()) != 1) {
			SKSE::log::info("{} GIVE-POTION player -> {}: no health potion ({}) (L5).", kTag, Name(a_target), a_why);
			return false;
		}
		if (g_kneelIdle && pc->GetActorRuntimeData().currentProcess) pc->GetActorRuntimeData().currentProcess->PlayIdle(pc, g_kneelIdle, a_target);
		const auto pid = g_api->GivenPotion ? g_api->GivenPotion(a_target->GetFormID()) : 0;
		auto* potion = pid ? RE::TESForm::LookupByID<RE::AlchemyItem>(pid) : nullptr;
		const char* pn = potion ? potion->GetFullName() : nullptr;
		PapyrusNotify(std::format("You give {} to {}.", (pn && *pn) ? pn : "a health potion", NameOf(a_target)).c_str());
		SKSE::log::info("{} GIVE-POTION player -> {}: {}, kneeling ({}) ({}, L5).", kTag, Name(a_target), (pn && *pn) ? pn : "?",
			g_kneelIdle ? g_kneelIdle->formEditorID.c_str() : "no idle", a_why);
		return true;
	}

	struct ActivateNPC
	{
		static bool thunk(RE::TESNPC* a_this, RE::TESObjectREFR* a_target, RE::TESObjectREFR* a_activator,
			std::uint8_t a_arg3, RE::TESBoundObject* a_object, std::int32_t a_count)
		{
			auto* actor = a_target ? a_target->As<RE::Actor>() : nullptr;
			if (Active() && actor && a_activator && a_activator->IsPlayerRef() && !actor->IsDead() &&
				g_api->IsDowned(actor->GetFormID())) {
				if (g_api->ConsumeTalkPass(actor->GetFormID())) {   // S344 (D-A47): the downed menu's Talk
					SKSE::log::info("{} ACTIVATE downed {} -> Talk (dialogue).", kTag, Name(actor));
					return func(a_this, a_target, a_activator, a_arg3, a_object, a_count);
				}
				// S363 K2 / L5 (user: DeD supersedes Press E; in combat E gives a potion, out of combat the downed menu
				// offers it): a downed companion in a fight takes the player's strongest health potion, the player kneels
				if (IsCompanion(actor) && g_api->GetPhase(actor->GetFormID()) == DeDDowned::Phase::Downed) {
					auto* pa = a_activator->As<RE::Actor>();
					if (pa && pa->IsInCombat() && GivePotionByPlayer(actor, "in combat")) {
						SKSE::log::info("{} ACTIVATE downed {} -> give potion (in combat, L5).", kTag, Name(actor));
						return true;
					}
				}
				const bool opened = g_ui && g_ui->OpenPanelEx(0x14, actor->GetFormID(), DeDUI::kPanelTargetGiven);
				SKSE::log::info("{} ACTIVATE downed {} -> DeD panel {}.", kTag, Name(actor),
					opened ? "opened" : "not opened here (another module claimed it, e.g. Baka's downed menu, or the panel is unavailable)");
				SendModEvent("DeD_DownedActivate", actor, "player");
				return true;
			}
			return func(a_this, a_target, a_activator, a_arg3, a_object, a_count);
		}
		static inline REL::Relocation<decltype(thunk)> func;
	};

	// ---- poses and the player's controls (game thread, from DeDService's events) ----
	// S363 G6 (user request, Acheron's crawl): the vanilla bleedout behaviour has its own movement clips
	// (bleedout_forward / bleedout_turnleft), so with movement left on the downed player crawls. Acheron does the same
	// (BleedoutStart + SPEEDMULT, no animations of its own). The speed cut is a temporary SpeedMult modifier whose
	// amount is kept in the save's DeD settings, so a save made while down never leaves the player slow.
	void CrawlSpeed(bool a_on)
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!pc || !g_api) return;
		auto* av = pc->AsActorValueOwner();
		const float applied = g_api->GetSetting("crawl.applied", 0.0f);
		if (applied > 0.0f) {   // undo the last cut first (also after a load)
			av->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kSpeedMult, applied);
			g_api->SetSetting("crawl.applied", 0.0f);
		}
		float cut = 0.0f;
		if (a_on && Setting("crawl.on") >= 0.5f) {
			const float cur = av->GetActorValue(RE::ActorValue::kSpeedMult);
			cut = std::max(0.0f, cur - cur * Setting("crawl.speed") / 100.0f);
			if (cut > 0.0f) {
				av->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kSpeedMult, -cut);
				g_api->SetSetting("crawl.applied", cut);
			}
		}
		// the movement speed is recomputed when carry weight changes
		av->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kCarryWeight, 0.1f);
		av->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kCarryWeight, -0.1f);
		if (applied > 0.0f || cut > 0.0f)
			SKSE::log::info("{} CRAWL speed: {} (SpeedMult cut {:.0f}, undone {:.0f}) (G6).", kTag, cut > 0.0f ? "slowed" : "normal", cut, applied);
	}

	// S363 O1 (test 8: the player still left bleedout every 2 s; SexLab Defeat holds the player with SetPlayerAIDriven +
	// movement off, Acheron with every main control off - neither leaves movement on): while downed the player is
	// AI-driven, in third person, with movement, fighting, sneaking, jumping, activation and the camera switch off.
	// Crawling (G6) is off (D-O1).
	bool g_playerHold = false;

	void PlayerHold(bool a_on)
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!pc) return;
		if (a_on) {
			if (auto* cam = RE::PlayerCamera::GetSingleton()) cam->ForceThirdPerson();
			if (!g_playerHold) {
				pc->SetAIDriven(true);
				g_playerHold = true;
				SKSE::log::info("{} PLAYER-HOLD on (AI driven, controls off) (O1).", kTag);
			}
		} else if (g_playerHold) {
			pc->SetAIDriven(false);
			g_playerHold = false;
			SKSE::log::info("{} PLAYER-HOLD off (O1).", kTag);
		}
	}

	// a SexLab / OStim scene on the downed player sets and clears AI-driven itself: put the hold back when it ends
	bool PlayerHoldOn() { return g_playerHold; }   // S369 Y4

	void PlayerHoldTick()
	{
		static bool wasScene = false;
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!pc || !g_playerHold) {
			wasScene = false;
			return;
		}
		const bool scene = InScene(pc);
		if (wasScene && !scene && g_api->GetPhase(pc->GetFormID()) == DeDDowned::Phase::Downed) {
			pc->SetAIDriven(true);
			PlayBleedout(pc, true);
			SKSE::log::info("{} PLAYER-HOLD re-applied after the scene (O1).", kTag);
		}
		wasScene = scene;
	}

	void PlayerControls(bool a_downed, bool a_fighting)
	{
		auto* map = RE::ControlMap::GetSingleton();
		if (!map) return;
		using F = RE::UserEvents::USER_EVENT_FLAG;
		// S363 Q1: with the engine's own bleedout state held (P2 / P3), movement drives the bleedout crawl clips
		// (BleedOut_Moving_State) without leaving bleedout. The AI-driven hold (O1) only when crawling is off.
		const bool crawl = a_downed && Setting("crawl.on") >= 0.5f;
		map->ToggleControls(F::kMovement, !a_downed, false);   // S374 AA5: DeD's crawl moves the player, the engine never
		for (const auto f : { F::kActivate, F::kJumping, F::kSneaking, F::kPOVSwitch })
			map->ToggleControls(f, !a_downed, false);
		map->ToggleControls(F::kFighting, a_fighting, false);
		CrawlSpeed(crawl);                    // G6's SpeedMult cut, kept in the save's settings
		PlayerHold(a_downed && !crawl);       // S363 O1
		if (a_downed) SKSE::log::info("{} CRAWL {} (Q1).", kTag, crawl ? "on: movement in the engine's bleedout state" : "off: held still (AI driven)");
	}

	// ---- S369 W1 (user, after 0.6.1: players still report a camera they cannot control after coming to in a safe place
	// after a defeat): one full restore of the camera and the controls after every DeD wake-up, run three times (0.5,
	// 4 and 10 s after vision returns: the safe-place MoveTo is a cell load, and the robbery report opens at 3.5 s),
	// and on Panic Reset. It audits first (the log line names what was wrong), then fixes, in this order:
	//  1. the life state: bleedout written by P2 and never put back -> alive (the engine then drops the bleedout graph);
	//  2. the holds: P2 / P3 raw hold, O1's AI-driven hold, the crawl speed cut;
	//  3. the camera: free camera (tfc) off; any state but first / third person (bleedout, auto vanity, tween, animated,
	//     transition, iron sights, a furniture or mount camera with no furniture or mount) -> third person; a camera
	//     target that is not the player -> the player;
	//  4. ControlMap: every control flag on (DeD's own toggles write the combined field directly);
	//  5. Papyrus: Game.EnablePlayerControls() with every argument true - a DisablePlayerControls left by a scene or a
	//     struggle cut short by the move is saved with the game and survives a reload.
	// Never while the player is downed, in a scene or sitting / sleeping.
	struct RestoreAt
	{
		float       at;
		std::string why;
		bool        full = true;
	};
	std::vector<RestoreAt> g_restoreAt;

	// a_full = false (a game load, W1b): only DeD's own leftovers (a bleedout camera or life state while not down, the
	// raw / AI hold) - controls a quest or another mod disabled on purpose in that save are left alone.
	void ScheduleRestore(const char* a_why, bool a_full)
	{
		const float n = Now();
		if (a_full) g_restoreAt = { { n + 0.5f, a_why, true }, { n + 4.0f, a_why, true }, { n + 10.0f, a_why, true } };
		else g_restoreAt = { { n + 2.0f, a_why, false } };
		SKSE::log::info("{} RESTORE scheduled ({}): {} (W1).", kTag, a_why, a_full ? "0.5, 4 and 10 s" : "light, at 2 s");
	}

	const char* CamName(int a_id);

	// ---- S381 AE8 (a tester: "the TFC and photo mode is still disabled when player is downed"; neither mod checks for a
	// downed player - both call the engine's free-camera toggle; DeD turns the movement controls off while you are down,
	// and the free camera flies on that input): while a free camera is on (the console's tfc, TFCam, Photo Mode, any
	// mod's), DeD stands aside - the movement controls come back for it, the crawl waits - and every camera state
	// change while you are down is logged.
	void CameraYieldFrame()
	{
		static int  lastCam = -1;
		static bool yielded = false;
		auto* cam = RE::PlayerCamera::GetSingleton();
		auto* map = RE::ControlMap::GetSingleton();
		if (!cam || !map || !g_api) return;
		const bool down = g_api->GetPhase(0x14) == DeDDowned::Phase::Downed;
		const int camId = cam->currentState ? static_cast<int>(cam->currentState->id) : -1;
		if (down && camId != lastCam && lastCam != -1)
			SKSE::log::info("{} CAMERA while down: {} ({}) -> {} ({}) (AE8).", kTag, CamName(lastCam), lastCam, CamName(camId), camId);
		lastCam = camId;
		const bool free = cam->IsInFreeCameraMode();
		using F = RE::UserEvents::USER_EVENT_FLAG;
		if (down && free && !yielded) {
			yielded = true;
			map->ToggleControls(F::kMovement, true, false);
			SKSE::log::info("{} CAMERA: a free camera is on while you are down - DeD stands aside (movement input back for the camera, the crawl waits) (AE8).", kTag);
		} else if (yielded && (!free || !down)) {
			yielded = false;
			if (down) map->ToggleControls(F::kMovement, false, false);
			SKSE::log::info("{} CAMERA: the free camera is off{} (AE8).", kTag, down ? " - DeD's crawl has the movement keys again" : "");
		}
	}

	const char* CamName(int a_id)
	{
		static const char* k[] = { "first person", "auto vanity", "VATS", "free", "iron sights", "furniture", "transition", "tween",
								   "animated", "third person", "mount", "bleedout", "dragon" };
		return (a_id >= 0 && a_id < 13) ? k[a_id] : "none";
	}

	void RestoreAfterWake(const char* a_why, bool a_full = true)
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		auto* cam = RE::PlayerCamera::GetSingleton();
		auto* map = RE::ControlMap::GetSingleton();
		if (!pc || !cam || !map || pc->IsDead()) return;
		auto* st = pc->AsActorState();
		const auto sit = st->GetSitSleepState();
		if (g_api->GetPhase(pc->GetFormID()) != DeDDowned::Phase::None || InScene(pc) || sit != RE::SIT_SLEEP_STATE::kNormal) {
			SKSE::log::info("{} RESTORE skipped ({}): {} (W1).", kTag, a_why,
				g_api->GetPhase(pc->GetFormID()) != DeDDowned::Phase::None ? "the player is down again" : InScene(pc) ? "a scene has the player" : "sitting or sleeping");
			return;
		}
		// the audit
		const int camId = cam->currentState ? static_cast<int>(cam->currentState->id) : -1;
		std::uint32_t enabled = 0, stored = 0;
		map->GetControlsState(enabled, stored);
		std::int32_t iState = -1;
		pc->GetGraphVariableInt("iState", iState);
		const bool bleed = st->IsBleedingOut();
		const bool free = cam->IsInFreeCameraMode();
		const bool targetOk = cam->cameraTarget.get().get() == pc;
		using F = RE::UserEvents::USER_EVENT_FLAG;
		constexpr std::uint32_t kAllControls = 0xFFF;   // movement .. VATS (bits 0-11)
		SKSE::log::info("{} CONTROL-AUDIT ({}): camera {} ({}){}{}, controls 0x{:03X} of 0x{:03X} (stored 0x{:X}), life {}{}, graph iState {}, "
						"graphs [{}], AI hold {}, raw hold {} (W1 / Y3).",
			kTag, a_why, CamName(camId), camId, free ? ", FREE CAMERA" : "", targetOk ? "" : ", camera target NOT the player",
			enabled & kAllControls, kAllControls, stored, static_cast<int>(st->GetLifeState()), bleed ? " (BLEEDOUT)" : "", iState,
			GraphStates(pc), g_playerHold, g_rawHold);
		std::string fixed;
		const auto note = [&fixed](const char* a) { fixed += (fixed.empty() ? "" : ", ") + std::string(a); };
		// 1-2. the state and the holds
		if (g_rawHold) {
			PlayerPose(false);
			note("raw hold off");
		} else if (bleed) {
			st->actorState1.lifeState = RE::ACTOR_LIFE_STATE::kAlive;
			note("life state alive");
		}
		if (g_playerHold) {
			PlayerHold(false);
			note("AI hold off");
		}
		if (a_full) pc->SetAIDriven(false);
		CrawlSpeed(false);
		// 3. the camera
		// S381 AE8 (user: "more mod agnostic approach to camera resetting"): DeD puts right only what it left behind -
		// the bleedout camera state. A free camera (the console's, TFCam, Photo Mode) and every other state another
		// mod or the engine owns is left alone; the watchdog takes the bleedout state once a free camera hands back.
		if (free) note("a free camera is on - the camera is left alone");
		else if (camId != RE::CameraStates::kBleedout && camId != RE::CameraStates::kFirstPerson && camId != RE::CameraStates::kThirdPerson)
			SKSE::log::info("{} RESTORE: the camera is in the {} state ({}) - not DeD's, left alone (AE8).", kTag, CamName(camId), camId);
		const bool keep = free || camId != RE::CameraStates::kBleedout;
		if (!keep && !REL::Module::IsVR()) {
			if (auto& tp = cam->GetRuntimeData().cameraStates[RE::CameraStates::kThirdPerson]; tp) {
				cam->SetState(tp.get());
				note("camera -> third person");
			}
		}
		if (!targetOk && a_full) {
			cam->cameraTarget = RE::ActorHandle(pc);
			note("camera target -> the player");
		}
		// S369 Y3 suspenders: every graph out of the bleedout behaviour, then the player's own view back (first
		// person when they had it at the down), and the graphs checked once more with that view active
		if (const int n = CleanPlayerGraphs(a_why); n > 0) note(n == 1 ? "1 graph out of bleedout" : "graphs out of bleedout");
		if (g_wasFirstPerson && a_full && !free && !REL::Module::IsVR()) {   // S381 AE8: not under a free camera
			g_wasFirstPerson = false;
			cam->ForceFirstPerson();
			CleanPlayerGraphs("first person given back");
			note("first person given back");
		}
		if (!a_full) {
			SKSE::log::info("{} RESTORE done ({}, light): {} (W1b).", kTag, a_why, fixed.empty() ? "nothing was wrong" : fixed);
			return;
		}
		// 4. ControlMap
		if ((enabled & kAllControls) != kAllControls) {
			map->ToggleControls(static_cast<F>(kAllControls), true, false);
			note("controls on");
		}
		// 5. Papyrus's saved lock
		if (auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton()) {
			RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
			auto* args = RE::MakeFunctionArguments(true, true, true, true, true, true, true, true, static_cast<std::int32_t>(0));
			vm->DispatchStaticCall("Game", "EnablePlayerControls", args, cb);
			delete args;
		}
		SKSE::log::info("{} RESTORE done ({}): {}; Game.EnablePlayerControls sent (W1).", kTag, a_why, fixed.empty() ? "nothing was wrong" : fixed);
	}

	// S369 Y5 (users: after Panic Reset "perpetually pacified" - sneak attacks, no aggro): Panic Reset clears DeD
	// Downed's own holds too. Everyone not Downed any more leaves the unseen set, the hold package and the stay; the
	// player's raw / AI holds end; the counts before and after are logged.
	void PanicSweep();
	void PoseUp(RE::Actor* a_actor, bool a_pacified);   // below

	// S384: the master switch. Off: a running encounter ends, everyone DeD holds is released and stood up, the player's
	// camera and controls are restored, and the module reports itself inactive. On: armed again.
	void ModuleSwitch(bool a_on)
	{
		if (!g_api) return;
		if (a_on) {
			g_moduleOn = true;
			g_api->SetModuleArmed(true);
			SKSE::log::info("{} MODULE on: DeD Downed is armed again (module.on, S384).", kTag);
			return;
		}
		// S388 B3: the camera / controls restore only when DeD held something (a save with the switch off ran it at the
		// first load of every session)
		const bool held = g_enc.stage != Encounter::Stage::Idle || g_api->GetPhase(0x14) != DeDDowned::Phase::None || PlayerRawHeld();
		if (g_enc.stage != Encounter::Stage::Idle) EndEncounter("the module was switched off");
		FightHold(false, "the module was switched off");
		std::vector<std::uint32_t> ids;
		{
			std::lock_guard lk(g_mx);
			ids.insert(ids.end(), g_posed.begin(), g_posed.end());
			for (const auto& [id, at] : g_downAt) ids.push_back(id);
			ids.insert(ids.end(), g_recovering.begin(), g_recovering.end());
		}
		std::sort(ids.begin(), ids.end());
		ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
		int n = 0;
		for (const auto id : ids) {
			if (g_api->GetPhase(id) == DeDDowned::Phase::None) continue;
			g_api->Release(id);
			if (auto* a = RE::TESForm::LookupByID<RE::Actor>(id); a && !a->IsDead()) PoseUp(a, false);
			++n;
		}
		PanicSweep();
		g_partyDownAt = 0.0f;
		ClearFoes();
		g_partyActAt = 0.0f;   // S388
		EnemyHoldClear("the module was switched off");
		BystanderHoldClear("the module was switched off");   // S523
		VictorWatchClear("the module was switched off");   // S389
		CinemacamHold(false, "the module was switched off");   // S393
		g_wakeGraceUntil = 0.0f;                           // S392
		g_moduleOn = false;
		g_api->SetModuleArmed(false);
		if (held || n > 0) RestoreAfterWake("the module was switched off", true);
		SKSE::log::info("{} MODULE off: {} down(s) released{}; killing blows kill as in the plain game until it is switched on again "
						"(module.on, S384).", kTag, n, held || n > 0 ? "" : ", nothing was held - no camera / controls restore (S388 B3)");
	}

	void PanicSweep()
	{
		ClearRoster();   // S374: Panic Reset ends any lock
		TieOff("panic reset");   // S432
		ClearInterrupt("panic reset");
		VictorWatchClear("panic reset");   // S389
		g_wakeGraceUntil = 0.0f;           // S392
		std::vector<std::uint32_t> ids;
		{
			std::shared_lock lk(g_unseenMx);
			ids.assign(g_unseen.begin(), g_unseen.end());
		}
		{
			std::lock_guard lk(g_mx);
			ids.insert(ids.end(), g_posed.begin(), g_posed.end());
			for (const auto& [id, at] : g_downAt) ids.push_back(id);
			ids.insert(ids.end(), g_recovering.begin(), g_recovering.end());
		}
		std::sort(ids.begin(), ids.end());
		ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
		std::string before;
		int freed = 0;
		for (const auto id : ids) {
			auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
			before += (before.empty() ? "" : ", ") + Name(a) + (Unseen(id) ? " (unseen)" : "");
			if (g_api->GetPhase(id) == DeDDowned::Phase::Downed) continue;   // still down in DeDService: the sweep keeps them
			MarkUnseen(id, false);
			if (a && !a->IsPlayerRef()) Stay(a, false);
			{
				std::lock_guard lk(g_mx);
				g_posed.erase(id);
				g_downAt.erase(id);
				g_recovering.erase(id);
			}
			++freed;
		}
		if (g_rawHold) PlayerPose(false);
		if (g_playerHold) PlayerHold(false);
		CrawlSpeed(false);
		SKSE::log::info("{} PANIC SWEEP: {} held / unseen actor(s) [{}]; {} freed (not Downed any more); player unseen {} (Y5).", kTag, ids.size(),
			before.empty() ? "none" : before, freed, Unseen(0x14));
	}

	void RestoreTick()
	{
		if (g_restoreAt.empty() || Now() < g_restoreAt.front().at) return;
		if (auto* ui = RE::UI::GetSingleton(); ui && ui->GameIsPaused()) {   // a menu is open: after it closes
			g_restoreAt.front().at = Now() + 1.0f;
			return;
		}
		const auto r = g_restoreAt.front();
		g_restoreAt.erase(g_restoreAt.begin());
		RestoreAfterWake(r.why.c_str(), r.full);
	}

	// S363 F4: a downed person stops taking damage that was already rolling (poison, fire, frost, shock over time): the
	// active detrimental effects on Health are dispelled (Acheron's RemoveDamagingSpells pattern). Returns the count.
	// S463: the same harm as everywhere else (IsHarm: magic, enchantments and foods too, not only plain detrimental effects).
	int DispelHealthDamage(RE::Actor* a_actor)
	{
		return DispelHarm(a_actor);
	}

	// S363 F8: a heal is under way on the actor (potion, spell, any restore-health effect still running)
	bool HealingActive(RE::Actor* a_actor, std::uint32_t a_givenPotion)
	{
		auto* mt = a_actor->AsMagicTarget();
		if (!mt) return false;
		bool on = false;
		mt->VisitActiveEffects([&](RE::ActiveEffect* a_e) {
			const auto* b = a_e ? a_e->GetBaseObject() : nullptr;
			auto caster = a_e ? a_e->caster.get() : RE::NiPointer<RE::Actor>();
			const bool given = a_givenPotion && a_e && a_e->spell && a_e->spell->GetFormID() == a_givenPotion;   // S363 H2
			if (caster && caster.get() == a_actor && !given) return RE::BSContainer::ForEachResult::kContinue;   // S363 G2: not self-heals
			if (b && !b->IsDetrimental() && b->data.primaryAV == RE::ActorValue::kHealth && a_e->magnitude > 0.0f &&
				(b->GetArchetype() == RE::EffectSetting::Archetype::kValueModifier ||
					b->GetArchetype() == RE::EffectSetting::Archetype::kPeakValueModifier)) {
				on = true;
				return RE::BSContainer::ForEachResult::kStop;
			}
			return RE::BSContainer::ForEachResult::kContinue;
		});
		return on;
	}

	// S374 AA8 H1: the actor's health regeneration (HealRate; the combat regeneration multiplies it) is cut by a
	// DeD-owned temporary modifier at the down and given back exactly at the stand-up; the amount is kept in the save's
	// settings (regen.<FormID>) so a save in between gives it back too.
	void CutRegen(RE::Actor* a_actor, bool a_on)
	{
		if (!a_actor || !g_api) return;
		auto* av = a_actor->AsActorValueOwner();
		const auto key = std::format("regen.{:08X}", a_actor->GetFormID());
		const float applied = g_api->GetSetting(key.c_str(), 0.0f);
		if (applied > 0.0f) {
			av->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kHealRate, applied);
			g_api->SetSetting(key.c_str(), 0.0f);
			if (!a_on) SKSE::log::info("{} REGEN back: {} HealRate +{:.2f} (AA8).", kTag, Name(a_actor), applied);
		}
		if (!a_on) return;
		const float hr = av->GetActorValue(RE::ActorValue::kHealRate);
		if (hr > 0.0f) {
			av->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kHealRate, -hr);
			g_api->SetSetting(key.c_str(), hr);
			SKSE::log::info("{} REGEN off: {} HealRate {:.2f} -> 0 while downed (AA8).", kTag, Name(a_actor), hr);
		}
	}

	void PoseDown(RE::Actor* a_actor)
	{
		{
			std::lock_guard lk(g_mx);
			g_downHp[a_actor->GetFormID()] = 1.0f;   // S345: heal watch starts at the floor
		}
		// S363 P1 (test 9: stopping the player's combat ended a combat-only Fortify Health, -25 -> below 0 -> the engine's
		// essential bleedout -> the hand-back stand-up): a health buffer before combat stops; M5 brings it back to the floor
		if (KindOf(a_actor->GetFormID()) == "baka") {   // S398: the health this Baka down keeps
			g_bakaHp[a_actor->GetFormID()] = a_actor->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth);
		}
		if (a_actor->IsPlayerRef()) {
			auto* av = a_actor->AsActorValueOwner();
			const float max = av->GetPermanentActorValue(RE::ActorValue::kHealth);
			const float cur = av->GetActorValue(RE::ActorValue::kHealth);
			if (max > 0.0f && cur < max * 0.5f) av->RestoreActorValue(RE::ActorValue::kHealth, max * 0.5f - cur);
		}
		SetNoRecovery(a_actor, true);   // S363 H1
		SKSE::log::info("{} HOLD {}: the engine's bleedout recovery is off while downed (H1).", kTag, Name(a_actor));
		a_actor->StopCombat();
		LeaveCombat(a_actor);                       // S363 L2
		MarkUnseen(a_actor->GetFormID(), true);     // S363 L2
		SKSE::log::info("{} UNSEEN {}: out of every combat group, undetected while down (L2).", kTag, Name(a_actor));
		Stay(a_actor, true);                        // S363 L3 / M7 (companions only)
		StandCheck(a_actor);                        // S582: already tied - they never lie down
		{   // S377 AC2 (c): a down inside the get-up of the last stand-up waits with the bleedout start
			float upAt = -1.0f;
			{
				std::lock_guard lk(g_reposeMx);
				if (const auto it = g_upAt.find(a_actor->GetFormID()); it != g_upAt.end()) upAt = it->second;
				g_reposeLoop.erase(a_actor->GetFormID());
				g_poseSettle.erase(a_actor->GetFormID());   // S534
			}
			if (upAt >= 0.0f && Now() - upAt < 2.5f) {
				g_posePending.emplace_back(a_actor->GetFormID(), upAt + 2.5f);
				SKSE::log::info("{} REPOSE-WAIT {}: down {:.1f} s after the stand-up - the bleedout start waits for the get-up (AC2).", kTag,
					Name(a_actor), Now() - upAt);
			} else {
				HoldBleedoutVars(a_actor);
				PlayBleedout(a_actor, true);        // S363 M4
			}
		}
		// S363 O2: N1 (SetLifeState) removed - it sends the bleedout event; P2 writes the state instead
		if (a_actor->IsPlayerRef()) PlayerPose(true);   // S363 P2
		a_actor->AddAnimationGraphEventSink(&g_graphSink);   // S363 M6
		g_healBank.erase(a_actor->GetFormID());     // S363 M5: a fresh bank per down
		g_downPos.try_emplace(a_actor->GetFormID(), a_actor->GetPosition(), Now());
		if (a_actor->IsPlayerRef()) PlayerControls(true, false);
		std::lock_guard lk(g_mx);
		g_posed.insert(a_actor->GetFormID());
	}

	void PoseUp(RE::Actor* a_actor, bool a_pacified)
	{
		bool posed = false;
		{
			std::lock_guard lk(g_mx);
			posed = g_posed.erase(a_actor->GetFormID()) > 0;
			g_downHp.erase(a_actor->GetFormID());
			if (!a_pacified) g_downAt.erase(a_actor->GetFormID());
		}
		SetNoRecovery(a_actor, false);   // S363 H1: DeD lets them up
		Stay(a_actor, false);            // S363 L3
		const bool stood = Standing(a_actor->GetFormID());   // S582
		StandEnd(a_actor, a_pacified ? "their time is up" : "back to normal");
		if (!a_pacified) MarkUnseen(a_actor->GetFormID(), false);   // S363 L2 (Recovering stays unseen until its refresh)
		a_actor->RemoveAnimationGraphEventSink(&g_graphSink);   // S363 M6
		CutRegen(a_actor, false);   // S374 AA8
		g_healBase.erase(a_actor->GetFormID());
		g_bakaHp.erase(a_actor->GetFormID());     // S398
		g_bakaHeld.erase(a_actor->GetFormID());
		g_healBanked.erase(a_actor->GetFormID());
		g_leakLogged.erase(a_actor->GetFormID());
		g_healLanded.erase(a_actor->GetFormID());
		g_healBank.erase(a_actor->GetFormID());
		g_downPos.erase(a_actor->GetFormID());
		g_anchor.erase(a_actor->GetFormID());   // S377 AC2
		std::erase_if(g_posePending, [&](const auto& p) { return p.first == a_actor->GetFormID(); });
		{
			std::lock_guard lk(g_reposeMx);
			g_reposeLoop.erase(a_actor->GetFormID());
			g_poseSettle.erase(a_actor->GetFormID());   // S534
			if (posed) g_upAt[a_actor->GetFormID()] = Now();
		}
		if (a_actor->IsPlayerRef()) {
			PlayerPose(false);                 // S363 P2
			ResetBleedoutCamera("stand-up");   // S363 T1
			CleanPlayerGraphs("stand-up");     // S369 Y3
		}
		if (posed && !stood && !DomMarked(a_actor)) PlayBleedout(a_actor, false);   // S363 M4; S436: not for someone handed to DOM
		if (a_actor->IsPlayerRef()) PlayerControls(false, !a_pacified);
		if (!a_actor->IsPlayerRef()) a_actor->EvaluatePackage();
	}

	// ---- S500 (audit docs/audits/S500-npc-downed-stuck-audit.md; two users: NPCs stuck downed indefinitely). A down puts
	// three engine locks on an NPC (no bleedout recovery, HealRate 0, the bleedout life state); only PoseUp lifts them, and
	// PoseUp runs from DeDService's stand-up event - dropped when the NPC was not a live actor at the expiry (its cell had
	// unloaded), or run while its 3D was away (the life state stayed bleedout). Self-heal: an NPC DeD downed (in DeD's
	// runtime sets, or carrying the saved regen.<id> mark) that DeDService no longer holds is stood up once it has been
	// seen loaded and free for 5 s. A normal stand-up clears every mark within a frame, so it never reaches this.
	std::unordered_map<std::uint32_t, float> g_stuckSeen;   // game thread: actor -> first seen loaded, free and still marked

	bool DeDMarked(RE::Actor* a_actor)
	{
		const auto id = a_actor->GetFormID();
		{
			std::lock_guard lk(g_mx);
			if (g_posed.contains(id) || g_downAt.contains(id) || g_recovering.contains(id)) return true;
		}
		return g_api->GetSetting(std::format("regen.{:08X}", id).c_str(), 0.0f) > 0.0f;
	}

	void StuckHealCheck(std::uint32_t a_id)
	{
		auto* a = RE::TESForm::LookupByID<RE::Actor>(a_id);
		if (!a || a->IsPlayerRef() || a->IsDead() || !a->Is3DLoaded()) {
			g_stuckSeen.erase(a_id);
			return;
		}
		const bool free = g_api->GetPhase(a_id) == DeDDowned::Phase::None && !g_api->IsRestrained(a_id) && !InScene(a) &&
		                  !TurnAnimates(a_id) && !DomMarked(a) && !DomHandsOff(a);
		if (!free || !DeDMarked(a)) {
			g_stuckSeen.erase(a_id);
			return;
		}
		const auto [it, fresh] = g_stuckSeen.try_emplace(a_id, Now());
		if (fresh || Now() - it->second < 5.0f) return;
		g_stuckSeen.erase(it);
		auto* st = a->AsActorState();
		const bool bleed = st && st->IsBleedingOut();
		const bool noRec = a->GetActorRuntimeData().boolFlags.all(RE::Actor::BOOL_FLAGS::kNoBleedoutRecovery);
		PoseUp(a, false);   // the recovery flag, HealRate, the holds, the runtime sets
		if (st && st->IsBleedingOut()) st->actorState1.lifeState = RE::ACTOR_LIFE_STATE::kAlive;
		if (bleed) a->NotifyAnimationGraph("BleedOutStop");
		a->EvaluatePackage();
		SKSE::log::warn("{} STUCK-HEAL {}: no longer down in DeDService but still held by DeD (bleedout {}, no-recovery flag {}) - stood up (S500).",
			kTag, Name(a), bleed, noRec);
	}

	void StuckHealTick()   // every 2 s while the module is active
	{
		static float next = 0.0f;
		if (!g_api || Now() < next) return;
		next = Now() + 2.0f;
		std::vector<std::uint32_t> ids;
		{
			std::lock_guard lk(g_mx);
			ids.assign(g_posed.begin(), g_posed.end());
			for (const auto& [id, at] : g_downAt) ids.push_back(id);
			ids.insert(ids.end(), g_recovering.begin(), g_recovering.end());
		}
		if (auto* pl = RE::ProcessLists::GetSingleton()) {   // after a load the runtime sets are empty: the saved mark tells
			pl->ForEachHighActor([&](RE::Actor* x) {
				if (x && !x->IsPlayerRef()) ids.push_back(x->GetFormID());
				return RE::BSContainer::ForEachResult::kContinue;
			});
		}
		for (const auto& [id, at] : g_stuckSeen) ids.push_back(id);
		std::sort(ids.begin(), ids.end());
		ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
		for (const auto id : ids) StuckHealCheck(id);
	}

	struct ModEventSink : RE::BSTEventSink<SKSE::ModCallbackEvent>
	{
		RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent* a_ev, RE::BSTEventSource<SKSE::ModCallbackEvent>*) override
		{
			if (!a_ev) return RE::BSEventNotifyControl::kContinue;
			// S363 F7: the engine's string pool is case-insensitive - DeD_Downed's "lethal" arrived as "Lethal" in the
			// smoke test (lesson 56) and no down was ever posed. Every comparison below runs on lower-case copies.
			const std::string name = Lower(a_ev->eventName.c_str() ? a_ev->eventName.c_str() : "");
			// S363: every event this sink handles is DeD_*; other mods' events are never read past the name, so their
			// sender pointer (stale in the 1.5.97 report, crash at DeDDowned.dll+0x1479) is never touched.
			if (name == "dhlp-suspend" || name == "dhlp-resume") {   // S371: SS++ and other captivity mods' stand-down
				const bool on = name == "dhlp-suspend";
				g_dhlpSince = on ? Now() : 0.0f;   // S386
				if (g_api) g_api->SetSetting("state.dhlp", on ? 1.0f : 0.0f);   // kept in the save (DWND settings store)
				SKSE::log::info("{} STAND-DOWN {}: the player's killing blows are {} (dhlp, S371).", kTag, on ? "ON" : "OFF",
					on ? "no longer caught" : "caught again");
				return RE::BSEventNotifyControl::kContinue;
			}
			if (name.rfind("ded_", 0) != 0) return RE::BSEventNotifyControl::kContinue;
			const std::string str = Lower(a_ev->strArg.c_str() ? a_ev->strArg.c_str() : "");
			const bool active = Active();
			if (name == "ded_execgatemirror") {   // S519g: Baka's Execution Action Use changed (or Baka's copy at a load)
				if (str == "baka" && g_api) {
					const float v = std::clamp(std::round(a_ev->numArg), 0.0f, 2.0f);
					if (Setting("execute.gate") != v) {
						g_api->SetSetting("execute.gate", v);
						LoadSettings("baka mirror");
						SKSE::log::info("{} EXEC-GATE mirrored from Baka: {:.0f} -- S519g", kTag, v);
					}
				}
				return RE::BSEventNotifyControl::kContinue;
			}
			if (name == "ded_strugglegame") {   // S529: Baka's Struggle Game set to Off - the bound bar goes off with it
				if ((str == "off" || str == "lazy") && g_api) {   // S530: Lazy Escape too
					g_api->SetSetting("tie.bar", str == "off" ? 0.0f : 2.0f);
					SKSE::log::info("{} TIE: the bound bar follows Baka's struggle game: {} (S529 / S530).", kTag, str);
				}
				return RE::BSEventNotifyControl::kContinue;
			}
			auto* actor = active && a_ev->sender ? a_ev->sender->As<RE::Actor>() : nullptr;
			if (name == "ded_bakapairbusy" && actor) {   // S519g (a)
				const bool on = a_ev->numArg > 0.5f;
				{
					std::lock_guard lk(g_bakaBusyMx);
					if (on) g_bakaBusy[actor->GetFormID()] = Now();
					else g_bakaBusy.erase(actor->GetFormID());
				}
				if (g_api->GetPhase(actor->GetFormID()) != DeDDowned::Phase::None)
					SKSE::log::info("{} BAKA-PAIR {} {}: {} -- S519g", kTag, Name(actor), on ? "starts" : "ends",
						on ? "DeD does not re-pose them while it plays" : "DeD holds the pose again");
				return RE::BSEventNotifyControl::kContinue;
			}
			SKSE::log::info("{} DIAG EVT {} str='{}' active={} actor={}{}", kTag, name, str, active, Name(actor),
				actor ? " | " + DiagState(actor) : std::string());
			if (!active || !actor) return RE::BSEventNotifyControl::kContinue;
			if (name == "ded_downedassault") {   // S349 (D-A53): from Baka's aggressive scene start
				if (g_api->GetPhase(actor->GetFormID()) != DeDDowned::Phase::None && !actor->IsPlayerRef() && !IsCompanion(actor)) {
					g_assault[actor->GetFormID()] = { Now(), false };
					SKSE::log::info("{} ASSAULT marked on {} ({}): watching the scene (D-A53).", kTag, Name(actor), str);
				}
				return RE::BSEventNotifyControl::kContinue;
			}
			if (name == "ded_domenslave") {   // S436 A: Baka's "Enslave [DOM]", the player's pick on a downed person
				const auto id = actor->GetFormID();
				SKSE::GetTaskInterface()->AddTask([id]() { DomEnslave(id); });
				return RE::BSEventNotifyControl::kContinue;
			}
			if (name == "ded_downedhelped") {   // S384: Baka's Help Up by the player, sent before the lift
				NotePartyAction(actor->GetFormID(), "help up");   // S388
				if (!actor->IsPlayerRef() && !IsCompanion(actor)) {
					g_helped[actor->GetFormID()] = Now();
					SKSE::log::info("{} HELPED {}: the player helps them up ({}) (S384).", kTag, Name(actor),
						g_hostileAtDown.contains(actor->GetFormID()) ? "an enemy - stays unable to fight, the help counts toward their stand-down" : "not an enemy - simply up");
				}
				return RE::BSEventNotifyControl::kContinue;
			}
			if (name == "ded_downedplayerassault") {   // S384 (user ruling 6): the player forces a struggle or a scene on a downed person
				NotePartyAction(actor->GetFormID(), "a struggle or a scene forced by the player");   // S388
				const auto vid = actor->GetFormID();
				const bool bystander = !actor->IsPlayerRef() && !IsCompanion(actor) && !PartyEnemy(vid);
				if (Setting("crime.assault") >= 0.5f && bystander && g_api->GetPhase(vid) != DeDDowned::Phase::None && g_bountied.insert(vid).second) {
					SendModEvent("DeD_DownedBounty", actor, "40");
					SKSE::log::info("{} BOUNTY asked: 40 gold for assaulting {} ({}), a bystander (crime.assault on, S384).", kTag, Name(actor), str);
				} else {
					SKSE::log::info("{} BOUNTY none for {} ({}): {} (S384).", kTag, Name(actor), str,
						Setting("crime.assault") < 0.5f ? "the setting is off" : !bystander ? "your enemy or your own" : "given already or not down");
				}
				return RE::BSEventNotifyControl::kContinue;
			}
			if (name == "ded_downedtest") {   // S516: the old Downed test is gone; an old caller gets a log line, nothing runs
				SKSE::log::info("{} TEST refused: the Downed test is no longer in DeD Defeat (S516; the release test kit replaces it).", kTag);
				return RE::BSEventNotifyControl::kContinue;
			}
			if (name == "ded_restorecontrols") {   // S369 W1: Panic Reset (and any module that wants it)
				if (str.empty() || str == "panic reset") PanicSweep();   // S369 Y5
				ScheduleRestore(str.empty() ? "panic reset" : str.c_str());
				return RE::BSEventNotifyControl::kContinue;
			}
			if (name == "ded_downedstruggle") {   // S363 flow: Baka's struggle result (won / escaped / direct)
				SKSE::log::info("{} STRUGGLE {}: {} (Baka, flow).", kTag, Name(actor), str);
				const bool beastTurn = g_enc.running && g_enc.turn < g_enc.turns.size() && g_enc.turns[g_enc.turn].beast;   // S515: a creature says nothing
				if (auto* v = g_enc.curVictor ? RE::TESForm::LookupByID<RE::Actor>(g_enc.curVictor) : nullptr; v && !v->IsDead() && !beastTurn) {   // S363 V2; drafts (register 99)
					if (str == "won") HistAct(std::format("{} choked {} into submission", NameOf(v), HistWho(actor)));   // S377 (drafts, register 106)
					else if (str == "escaped") HistAct(std::format("{} broke free of {}", HistWho(actor), NameOf(v)));
					if (str == "won")
						Beat("speak.struggleend", "ded_downed_struggle", std::format("{} overpowers {} and chokes the last fight out of them.", NameOf(v), NameOf(actor)), v, actor, "the struggle is won, V2");
					else if (str == "escaped")
						Beat("speak.struggleend", "ded_downed_struggle", std::format("{} breaks free of {}'s grip.", NameOf(actor), NameOf(v)), v, actor, "the victim broke free, V2");
				}
				if (str == "won" || str == "direct") {   // subdued: their later scenes this encounter go straight in
					g_enc.struggled.insert(actor->GetFormID());
				} else if (str == "escaped") {   // S363 S1: the victim won - they stay down; THAT victor gets no escalation on them
					if (g_enc.curVictor) g_enc.blocked.insert(PairKey(g_enc.curVictor, actor->GetFormID()));
					SKSE::log::info("{} STRUGGLE won by {}: {:08X} loses the scene, strip, tattoo, makeup and execute on them; robbery and threats stay (S1).",
						kTag, Name(actor), g_enc.curVictor);
					if (g_enc.running && g_enc.turn < g_enc.turns.size() && g_enc.turns[g_enc.turn].target == actor->GetFormID())
						g_enc.endNow = "the victim won the struggle";
				}
				return RE::BSEventNotifyControl::kContinue;
			}
			if (name == "ded_downedcreatureturn") {   // S515: Baka could not play a creature's turn ("failed|reason") - it ends now
				SKSE::log::info("{} CREATURE-TURN {}: {} (Baka, S515).", kTag, Name(actor), str);
				if (str.rfind("failed", 0) == 0 && g_enc.running && g_enc.turn < g_enc.turns.size() && g_enc.turns[g_enc.turn].beast &&
					g_enc.turns[g_enc.turn].target == actor->GetFormID() && !g_enc.turns[g_enc.turn].victors.empty()) {
					const auto b = g_enc.turns[g_enc.turn].victors.front();
					g_enc.endNow = "Baka could not play it (" + str + ")";
					if (g_turnsStarted > 0) --g_turnsStarted;   // a refused turn does not count toward the encounter's turns
					std::unordered_map<std::uint32_t, int> none;
					if (const auto tg = BeastTarget(b, none)) {   // the same creature, someone else
						EncTurn bt{ { b }, tg, "sex" };
						bt.beast = true;
						g_enc.turns.insert(g_enc.turns.begin() + static_cast<std::ptrdiff_t>(g_enc.turn) + 1, bt);
						SKSE::log::info("{} CREATURE-TURN {:08X}: tries {} next (S515).", kTag, b, Name(RE::TESForm::LookupByID<RE::Actor>(tg)));
					} else {
						SKSE::log::info("{} CREATURE-TURN {:08X}: nobody else it could take - it is done (S515).", kTag, b);
					}
				}
				return RE::BSEventNotifyControl::kContinue;
			}
			if (name == "ded_downedvictoractdone") {   // S377 AC4 (b) + the defeat history: Baka's outcome is done ("action|ok|detail")
				const std::string raw = a_ev->strArg.c_str() ? a_ev->strArg.c_str() : "";
				const auto p1 = raw.find('|');
				const auto p2 = p1 == std::string::npos ? std::string::npos : raw.find('|', p1 + 1);
				const std::string act = Lower(raw.substr(0, p1));
				const bool ok = p1 != std::string::npos && raw.substr(p1 + 1, p2 == std::string::npos ? std::string::npos : p2 - p1 - 1) == "1";
				const std::string detail = p2 == std::string::npos ? std::string() : raw.substr(p2 + 1);
				if ((act == "sell" || act == "enslave") && !ok) {   // S456 R-SA3: no buyer - the sale is off, the encounter goes on
					SKSE::log::info("{} SALE off: {} of {} - no buyer ({}) (S456).", kTag, act, Name(actor), detail.empty() ? std::string("refused") : detail);
					if (const auto it = g_saleOut.find(actor->GetFormID()); it != g_saleOut.end()) {
						if (g_enc.stage != Encounter::Stage::Idle && !actor->IsDead() &&
							std::none_of(g_enc.targets.begin(), g_enc.targets.end(), [&](const auto& kv) { return kv.second == it->first; })) {
							g_enc.targets.emplace_back(it->second, it->first);
							SKSE::log::info("{} ENCOUNTER: {} stays in the encounter (the sale was refused) (S456).", kTag, Name(actor));
						}
						g_saleOut.erase(it);
					}
					HistAct(std::format("{} found no buyer for {}", g_enc.running && g_enc.turn < g_enc.turns.size() && !g_enc.turns[g_enc.turn].victors.empty() ?
						NameOf(RE::TESForm::LookupByID<RE::Actor>(g_enc.turns[g_enc.turn].victors.front())) : std::string("The victor"), HistWho(actor)));   // draft (register 142)
				} else if (act == "sell" || act == "enslave") {
					g_saleOut.erase(actor->GetFormID());
				}
				const bool tieTurn = g_enc.running && g_enc.turn < g_enc.turns.size() && g_enc.turns[g_enc.turn].action == "tie" && g_enc.turns[g_enc.turn].target == actor->GetFormID();
				if (act == "tie" && ok && actor->IsPlayerRef() && !tieTurn) {   // S432: the report came after the turn's time was up
					SKSE::log::info("{} TIE: the report came late (the turn is over) (S432).", kTag);
					if (g_enc.stage != Encounter::Stage::Idle && !AfterActive() && g_api->GetPhase(0x14) == DeDDowned::Phase::Downed) TieStart(nullptr);
					else {   // too late: sets and drops the restraint, so Baka's own mark goes with it
						g_api->SetRestrained(0x14, true, "baka_tie", 1.0f);
						g_api->SetRestrained(0x14, false, "baka_tie", 0.0f);
					}
					g_tie.regrabBy = 0;
				}
				if (g_enc.running && g_enc.turn < g_enc.turns.size() && g_enc.turns[g_enc.turn].target == actor->GetFormID() &&
					g_enc.turns[g_enc.turn].action == act) {
					g_enc.outcomeDoneAt = Now();
					SKSE::log::info("{} ENCOUNTER turn {}: Baka reports {} done ({}{}) - the turn ends in 6 s (AC4).", kTag, g_enc.turn + 1, act,
						ok ? "applied" : "not applied", detail.empty() ? std::string() : ": " + detail);
					auto* v = g_enc.turns[g_enc.turn].victors.empty() ? nullptr : RE::TESForm::LookupByID<RE::Actor>(g_enc.turns[g_enc.turn].victors.front());
					if (act == "tie") {   // S432
						if (ok) HistAct(std::format("{} tied {} up", v ? NameOf(v) : std::string("someone"), HistWho(actor)));   // draft (register 128)
						if (ok && actor->IsPlayerRef()) TieStart(v);
						g_tie.regrabBy = 0;
					}
					if (v && ok && (act == "tattoo" || act == "makeup")) {   // drafts (register 106)
						const std::string what = detail.empty() ? (act == "tattoo" ? std::string("a tattoo") : std::string("makeup")) : detail;
						HistAct(act == "tattoo" ? std::format("{} tattooed {} on {}", NameOf(v), what, HistWho(actor)) :
						                          std::format("{} painted {} on {}", NameOf(v), what, HistWho(actor)));
					}
					if (g_enc.beatWaits && v) {
						g_enc.beatWaits = false;
						std::string line;
						if (!ok) line = std::format("{} tries to {} the beaten {}, and fails.", NameOf(v), act == "tattoo" ? "tattoo" : "paint", NameOf(actor));
						else if (act == "tattoo") line = std::format("{} marks the beaten {} with ink ({}) and mocks them.", NameOf(v), NameOf(actor), detail.empty() ? std::string("a tattoo") : detail);
						else line = std::format("{} paints the beaten {} ({}) and mocks them.", NameOf(v), NameOf(actor), detail.empty() ? std::string("makeup") : detail);
						Beat(("speak." + act).c_str(), "ded_downed_beat", g_enc.beatPrefix.empty() ? line : g_enc.beatPrefix + " " + line, v, actor, "a victor's turn");
					}
				}
				return RE::BSEventNotifyControl::kContinue;
			}
			if (name == "ded_restraintchanged") {   // S349: log only (Baka handles its own ties)
				SKSE::log::info("{} RESTRAINT {} {}.", kTag, Name(actor), str);
				if (_stricmp(str.c_str(), "on:baka_tie") == 0 && !actor->IsPlayerRef())   // S582: at once, before the next look at the downed
					SKSE::GetTaskInterface()->AddTask([id = actor->GetFormID()]() {
						auto* t = RE::TESForm::LookupByID<RE::Actor>(id);
						if (!t) return;
						g_ropeAt[id] = Now();
						StandCheck(t);
					});
				return RE::BSEventNotifyControl::kContinue;
			}
			if (name == "ded_downed" && str.rfind("reset:", 0) == 0) {   // S349 (D-A53): back on the ground
				{
					std::lock_guard lk(g_mx);
					g_recovering.erase(actor->GetFormID());
				}
				PoseDown(actor);
				SKSE::log::info("{} DOWN again {} ({}): pose on.", kTag, Name(actor), str);
				NotePartyAction(actor->GetFormID(), str.c_str());   // S388: Baka's re-down / a scene's end on a beaten enemy
				return RE::BSEventNotifyControl::kContinue;
			}
			if (name == "ded_pacifyended") {   // S352 (spec 7.1): Recovering -> None by its timer
				DownEnded(actor, "pacify ended");   // S463
				const auto id = actor->GetFormID();
				const bool wasEnemy = PartyEnemy(id);   // S386: before the set forgets them
				g_hostileAtDown.erase(id);
				if (wasEnemy && Setting("parley.on") >= 0.5f && !actor->IsDead()) {
					// S383 (user: "We don't want to break quests by befriending actors like Mercer Frey or Ancano"): a
					// quest-held, essential or unique enemy is never asked - it stays hostile, whatever was said
					const auto q = QuestHeldBy(actor);
					const bool unique = actor->GetActorBase() && actor->GetActorBase()->IsUnique();
					if (!q.empty() || actor->IsEssential() || unique)
						SKSE::log::info("{} PARLEY not asked for {}: {} - stays hostile (quest safety, S383).", kTag, Name(actor),
							!q.empty() ? std::format("held by the quest {}", q) : actor->IsEssential() ? std::string("essential") : std::string("a unique character"));
					else
						AskParley(actor);
				}
				return RE::BSEventNotifyControl::kContinue;
			}
			if (name == "ded_downed") {
				if (auto* pc = RE::PlayerCharacter::GetSingleton(); pc && !actor->IsPlayerRef() && !IsCompanion(actor) && str.rfind("reset:", 0) != 0) {
					// S352: only enemies of the player get the parley. S384: an enemy is who is hostile to the player, who
					// fought the party (the fight roster), or whom the party itself brought down - not every beaten stranger
					const auto agg = g_api->GetAggressor(actor->GetFormID());
					auto* ag = agg ? RE::TESForm::LookupByID<RE::Actor>(agg) : nullptr;
					const bool byParty = ag && (ag->IsPlayerRef() || IsCompanion(ag));
					if (actor->IsHostileToActor(pc) || IsFoe(actor->GetFormID()) || byParty) g_hostileAtDown.insert(actor->GetFormID());
					else g_hostileAtDown.erase(actor->GetFormID());
					g_helpedEver.erase(actor->GetFormID());
					g_bountied.erase(actor->GetFormID());
					SKSE::log::info("{} SIDE {}: {} (S384).", kTag, Name(actor),
						g_hostileAtDown.contains(actor->GetFormID()) ? "your enemy" : "a bystander to you - no stand-down ask, no companion spoils");
					// S385: a creature brought them down. S386 (user ruling): one of the party's own creatures only when the
					// victim is the party's enemy and "Your creatures act on beaten enemies" is on
					if (ag && IsHumanoid(actor) && !IsHumanoid(ag) && !ag->IsDead() && !ag->IsCommandedActor() && !ag->IsPlayerRef()) {
						const bool pet = IsCompanion(ag);
						const bool enemy = g_hostileAtDown.contains(actor->GetFormID());
						if (!pet || (enemy && Setting("creature.pets") >= 0.5f)) NpcCreatureEnlist(actor, ag);
						else SKSE::log::info("{} CREATURE-NPC {}: not offered - {} is your own creature and {} (S386).", kTag, Name(actor), Name(ag),
							enemy ? "\"Your creatures act on beaten enemies\" is off" : "they are no enemy of yours");
					}
				}
				if (actor->IsPlayerRef() && (str == "lethal" || str == "stamina") && Setting("companions.resist") < 0.5f)
					PartySurrender(actor->As<RE::PlayerCharacter>(), g_api->GetAggressor(actor->GetFormID()));   // S352 (spec 15 Off)
			}
			if (name == "ded_downed") {
				// the module's own downs get its pose; Baka's API downs keep Baka's own poses until A4
				// S343: Baka's hand-offs ("api:baka") too: Baka clears its own ground hold when it hands a down over
				{   // S374 27.2: the down's kind, once
					const bool party = actor->IsPlayerRef() || IsCompanion(actor);
					std::string kind;
					// S386: the kind of a down outside the party says whose side it is on - "enemy" (the party's) or "bystander"
					const char* outside = g_hostileAtDown.contains(actor->GetFormID()) ? "enemy" : "bystander";
					if (str == "lethal" || str == "surrender" || str == "stamina") kind = party ? "party" : outside;
					// S401: with another defeat mod installed a Baka down stays a Baka down - DeD Defeat starts no encounter
					else if (str == "api:baka") kind = FightGoingOn(actor) && OtherDefeatMods().empty() ? (party ? "party" : outside) : "baka";
					else if (str.rfind("api:", 0) == 0) kind = "other";
					{   // S381 AE2 (a tester's log: a lost Baka struggle re-downed the player inside a party defeat and
						// the kind fell to "baka" - no encounter; a companion grappled while the player lay beaten went
						// down as a Baka down - "nobody near"): a party defeat stays one
						const auto agg = g_api->GetAggressor(actor->GetFormID());
						const std::string was = KindOf(actor->GetFormID());
						const bool playerParty = g_api->GetPhase(0x14) == DeDDowned::Phase::Downed && KindOf(0x14) == "party";
						if (kind == "baka" && party && OtherDefeatMods().empty() && (was == "party" || IsFoe(agg) || (!actor->IsPlayerRef() && playerParty))) {   // S401
							SKSE::log::info("{} KIND {}: a Baka down inside a party defeat stays a party defeat ({}) (AE2).", kTag, Name(actor),
								was == "party" ? "it was one already" : IsFoe(agg) ? "its aggressor is on the fight roster" : "the player lies in one");
							kind = "party";
						}
						if (kind == "baka" && !party && (was == "enemy" || was == "bystander")) {   // S383: a beaten enemy stays DeD's too
							SKSE::log::info("{} KIND {}: a Baka down on someone DeD holds stays DeD's ({}) (S383).", kTag, Name(actor), was);
							kind = was;
						}
						if (party && agg && agg != 0x14 && kind == "party")
							if (auto* ag = RE::TESForm::LookupByID<RE::Actor>(agg); ag && !IsCompanion(ag) && NoteFoe(agg))
								SKSE::log::info("{} ROSTER {}: on the fight roster (it downed {}) (AE1).", kTag, Name(ag), Name(actor));
						if (actor->IsPlayerRef() && g_partyDownAt.load() <= 0.0f) g_partyDownAt = Now();
					}
					if (!kind.empty() && g_api->SetDownKind) {
						g_api->SetDownKind(actor->GetFormID(), kind.c_str());
						SKSE::log::info("{} KIND {}: {} ({}) (27).", kTag, Name(actor), kind, str);
					}
					if (party && kind == "party") Handover(actor);   // S376 AB3
					if (actor->IsPlayerRef() && kind == "party")   // S377 the defeat history
						HistOpen(RE::TESForm::LookupByID<RE::Actor>(g_api->GetAggressor(actor->GetFormID())));
					else if (IsCompanion(actor) && kind == "party")
						HistAddUnique("beaten", NameOf(actor));
					// AA1 v2: a companion that goes down anywhere while a party defeat runs is held by it too
					if (g_encounter.load() && IsCompanion(actor) && RoleOf(actor->GetFormID()).empty()) {
						SetRole(actor->GetFormID(), "party");
						SKSE::log::info("{} HOLD-LOCK on: {} (downed during the encounter) (AA1).", kTag, Name(actor));
					}
					// S405 (the [REV-215] test: Ronja went down 16 s after the encounter began and was left where she fell): the
					// roster lock alone kept her down, but she was never one of the encounter's targets, so she was not kept for
					// the fade and not carried to where you come to. A companion who goes down while the encounter runs joins it:
					// a target for the victors' later turns, held (scene hold) like the companions at the start, kept down for
					// the fade and stood up beside you at the end.
					if (g_encounter.load() && g_enc.stage != Encounter::Stage::Idle && IsCompanion(actor) && kind == "party" &&
						std::find(g_enc.held.begin(), g_enc.held.end(), actor->GetFormID()) == g_enc.held.end() &&
						std::none_of(g_enc.targets.begin(), g_enc.targets.end(), [&](const auto& kv) { return kv.second == actor->GetFormID(); })) {
						const std::string key = std::format("t{}", g_enc.targets.size());
						g_enc.targets.emplace_back(key, actor->GetFormID());
						g_enc.held.push_back(actor->GetFormID());
						g_api->ScenePacifyBegin(actor->GetFormID());
						const char* n = actor->GetDisplayFullName();
						g_enc.targetsJson.push_back({ { "key", key }, { "id", actor->GetFormID() }, { "name", (n && *n) ? n : "?" }, { "player", false } });
						SKSE::log::info("{} ENCOUNTER-JOIN {}: downed while the encounter runs - a target ({}), held, kept for the fade (S405).",
							kTag, Name(actor), key);
						// S511: laid down near the player as well, once the down pose is on (the next frame)
						const auto jid = actor->GetFormID();
						const int jslot = static_cast<int>(g_enc.targets.size()) - 2;
						SKSE::GetTaskInterface()->AddTask([jid, jslot]() {
							auto* j = RE::TESForm::LookupByID<RE::Actor>(jid);
							auto* pc = RE::PlayerCharacter::GetSingleton();
							if (j && pc && !j->IsDead() && j->Is3DLoaded() && g_encounter.load()) GatherOne(j, pc, jslot, "joined");
						});
					}
				}
				if (str == "lethal" || str == "surrender" || str == "stamina" || str == "api:baka") {
					if (actor->IsPlayerRef()) PrepPlayerDown(actor);   // S363 E9 / E10
					PoseDown(actor);
					if (const int n = DispelHealthDamage(actor); n > 0)
						SKSE::log::info("{} DISPEL {}: {} damaging effect(s) on health ended at the down (F4).", kTag, Name(actor), n);
					CutRegen(actor, true);   // S374 AA8 H1
					if (const int n = DispelHealthRestore(actor); n > 0)   // S363 L4
						SKSE::log::info("{} DISPEL {}: {} healing effect(s) from before this down ended (L4).", kTag, Name(actor), n);
					{
						std::lock_guard lk(g_drinkMx);
						g_localGiven.erase(actor->GetFormID());   // S363 L4: an earlier Press E potion is not this down's heal
					}
					PressEPerkTick();   // S363 L5
					SKSE::log::info("{} DOWN {} ({}): pose on, combat stopped{}.", kTag, Name(actor), str,
						actor->IsPlayerRef() ? ", controls off" : "");
				}
			} else if (name == "ded_recovering") {
				DownEnded(actor, "recovering");   // S463: the harm that landed during the down ends with it
				if (actor->IsDead()) {   // S519g (d) (the kit run: an executed bandit was stood up "recovering" as she died)
					SKSE::log::info("{} RECOVERING refused for {} ({}): dead or dying - not stood up -- S519g", kTag, Name(actor), str);
					return RE::BSEventNotifyControl::kContinue;
				}
				// S346 (D-A62 / D-A63, spec 19.1): no Recovering for the player or companions (companions stay pacified
				// only inside an encounter window). Until the "after" transition exists (4c) the player simply stands.
				const bool player = actor->IsPlayerRef();
				if (player && AfterActive()) return RE::BSEventNotifyControl::kContinue;   // S348: the "after" stands them up
				if (player && !g_encounter.load()) {   // S348 (spec 19.4): the timer ran out with nobody staying -> the "after"
					if (const auto kind = KindOf(actor->GetFormID()); kind == "baka" || kind == "other") {   // S374 AA10
						SKSE::log::info("{} RECOVER {} (a {} down, timer) - up, no fade (AA10).", kTag, Name(actor), kind);
						g_api->Recover(actor->GetFormID(), true);
						return RE::BSEventNotifyControl::kContinue;
					}
					StartAfter(false, {});
					return RE::BSEventNotifyControl::kContinue;
				}
				if (player || (IsCompanion(actor) && !g_encounter.load())) {
					SKSE::log::info("{} RECOVERING skipped for {} ({}): {} -> back to normal (spec 19.1).", kTag, Name(actor), str,
						player ? "the player" : "a companion");
					g_api->Recover(actor->GetFormID(), true);
					return RE::BSEventNotifyControl::kContinue;
				}
				const bool enemySide = PartyEnemy(actor->GetFormID());
				if (enemySide && g_hostileAtDown.insert(actor->GetFormID()).second)   // S388 A6
					SKSE::log::info("{} SIDE {}: your enemy by the saved kind - noted again for the stand-down ask (S388 A6).", kTag, Name(actor));
				if (!enemySide && Setting("pacify.neutral") < 0.5f) {   // S384 (user ruling 5): dropped by default, a setting keeps it
					SKSE::log::info("{} RECOVERING skipped for {} ({}): not your enemy -> back to normal (pacify.neutral off, S384).", kTag, Name(actor), str);
					g_api->Recover(actor->GetFormID(), true);
					return RE::BSEventNotifyControl::kContinue;
				}
				PoseUp(actor, true);
				if (!actor->IsPlayerRef()) {
					std::lock_guard lk(g_mx);
					g_recovering.insert(actor->GetFormID());
				}
				SKSE::log::info("{} RECOVERING {} ({}): standing, pacified.", kTag, Name(actor), str);
				// S384 (user: "a trigger when they get up that helps explain that they're injured and can't fight you again
				// yet, but that you're not pals"; and the moment of the player helping their foe to their feet). Drafts.
				if (enemySide && IsHumanoid(actor) && !g_encounter.load()) {
					auto* pc = RE::PlayerCharacter::GetSingleton();
					const auto hIt = g_helped.find(actor->GetFormID());
					const bool helped = hIt != g_helped.end() && Now() - hIt->second < 90.0f;
					if (hIt != g_helped.end()) g_helped.erase(hIt);
					if (pc && helped) {
						g_helpedEver.insert(actor->GetFormID());
						Beat("speak.recover", "ded_downed_helped", std::format("{} helps the enemy they beat, {}, back to their feet. {} is too hurt to fight for now. "
							"They are still enemies; nothing between them is settled.", NameOf(pc), NameOf(actor), NameOf(actor)), actor, pc, "an enemy helped up by the player");
					} else if (pc) {
						Beat("speak.recover", "ded_downed_recovering", std::format("{} gets back to their feet, too hurt to fight. For now they cannot attack {} "
							"or anyone with them, and will not be attacked. They are still enemies; nothing between them is settled.", NameOf(actor), NameOf(pc)),
							actor, pc, "a beaten enemy gets up");
					}
				}
			} else if (name == "ded_recovered" || name == "ded_timeskipcleared") {
				DownEnded(actor, name == "ded_recovered" ? "recovered" : "time skip");   // S463
				if (name == "ded_recovered" && g_encounter.load() && IsCompanion(actor) && !actor->IsDead() &&
					RoleOf(actor->GetFormID()) == "party" && !g_ownRecover && g_redowns < 6) {   // S374 AA1
					++g_redowns;
					SKSE::log::info("{} ENCOUNTER-HOLD re-down {}: up mid-encounter without DeD ({}) (AA1).", kTag, Name(actor), str);
					g_api->DownActor(actor->GetFormID(), g_api->GetAggressor(actor->GetFormID()), "lethal");
					return RE::BSEventNotifyControl::kContinue;
				}
				// S432: up is untied - the player and companions never walk around marked as bound
				if (actor->IsPlayerRef()) TieOff("you are back up");
				else if (IsCompanion(actor) && TiedByDeD(actor->GetFormID())) {
					g_api->SetRestrained(actor->GetFormID(), false, "baka_tie", 0.0f);
					SKSE::log::info("{} TIE off for {}: back up (S432).", kTag, Name(actor));
				}
				PoseUp(actor, false);
				{
					std::lock_guard lk(g_mx);
					g_recovering.erase(actor->GetFormID());
				}
				if (actor->IsPlayerRef()) g_partyDownAt = 0.0f;   // S381 AE1: the roster ages again
				if (actor->IsPlayerRef() && !g_encounter.load() && !AfterActive()) {   // S377 the defeat history (drafts, register 106)
					HistEnd(str == "rescue" ? "Someone helped you back up." : "You came round and got back up.");
					HistClose("you are up");
				}
				SKSE::log::info("{} RECOVERED {} ({} {}): back to normal.", kTag, Name(actor), name, str);
			}
			return RE::BSEventNotifyControl::kContinue;
		}
	};

	// ---- H6 + death + wait / sleep ----
	struct LoadedSink : RE::BSTEventSink<RE::TESObjectLoadedEvent>
	{
		RE::BSEventNotifyControl ProcessEvent(const RE::TESObjectLoadedEvent* a_ev, RE::BSTEventSource<RE::TESObjectLoadedEvent>*) override
		{
			if (!a_ev || !a_ev->loaded || !Active() || !g_api->IsDowned(a_ev->formID)) return RE::BSEventNotifyControl::kContinue;
			const auto id = a_ev->formID;
			SKSE::GetTaskInterface()->AddTask([id]() {
				if (auto* a = RE::TESForm::LookupByID<RE::Actor>(id); a && !a->IsDead()) {
					PoseDown(a);
					SKSE::log::info("{} 3D loaded: downed pose re-applied on {}.", kTag, Name(a));
				}
			});
			return RE::BSEventNotifyControl::kContinue;
		}
	};

	struct DeathSink : RE::BSTEventSink<RE::TESDeathEvent>
	{
		RE::BSEventNotifyControl ProcessEvent(const RE::TESDeathEvent* a_ev, RE::BSTEventSource<RE::TESDeathEvent>*) override
		{
			if (a_ev && a_ev->actorDying && Active()) {   // S363 (log only): the dying stage too, killer and kill move
				auto* a = a_ev->actorDying->As<RE::Actor>();
				const auto did = a_ev->actorDying->GetFormID();
				if (a && (a->IsPlayerRef() || DiagWatched(did) || g_api->GetPhase(did) != DeDDowned::Phase::None)) {
					auto* killer = a_ev->actorKiller ? a_ev->actorKiller->As<RE::Actor>() : nullptr;
					SKSE::log::info("{} DIAG DEATH-EVT {} dead={} killer={} killer km={} phase={} | {}", kTag, Name(a), a_ev->dead,
						Name(a_ev->actorKiller.get()), killer ? killer->IsInKillMove() : false,
						static_cast<int>(g_api->GetPhase(did)), DiagState(a));
				}
			}
			if (!a_ev || !a_ev->dead || !a_ev->actorDying || !Active()) return RE::BSEventNotifyControl::kContinue;
			const auto id = a_ev->actorDying->GetFormID();
			if (g_api->GetPhase(id) != DeDDowned::Phase::None) {
				g_api->Release(id);
				SKSE::log::info("{} DEATH {}: downed state released.", kTag, Name(a_ev->actorDying.get()));
			}
			if (auto* da = a_ev->actorDying->As<RE::Actor>()) {
				CutRegen(da, false);   // S374 AA8
				if (g_int.on && IsVictor(da->GetFormID())) ReturnGoods(da);   // S374 AA6 / D-AA2
			}
			std::lock_guard lk(g_mx);
			g_downAt.erase(id);
			g_posed.erase(id);
			g_recovering.erase(id);
			g_downHp.erase(id);
			g_hostileAtDown.erase(id);
			g_healNext.erase(id);
			return RE::BSEventNotifyControl::kContinue;
		}
	};

	// S363 (log only): the engine's own bleedout (an essential actor at 0 health, e.g. the player under LoreRim Respawn)
	struct BleedoutSink : RE::BSTEventSink<RE::TESEnterBleedoutEvent>
	{
		RE::BSEventNotifyControl ProcessEvent(const RE::TESEnterBleedoutEvent* a_ev, RE::BSTEventSource<RE::TESEnterBleedoutEvent>*) override
		{
			if (!a_ev || !a_ev->actor || !Active()) return RE::BSEventNotifyControl::kContinue;
			auto* a = a_ev->actor->As<RE::Actor>();
			if (!a) return RE::BSEventNotifyControl::kContinue;
			const auto id = a->GetFormID();
			if (a->IsPlayerRef() || IsCompanion(a) || DiagWatched(id) || g_api->GetPhase(id) != DeDDowned::Phase::None) {
				SKSE::log::info("{} DIAG BLEEDOUT-ENTER {} phase={} | {}", kTag, Name(a), static_cast<int>(g_api->GetPhase(id)), DiagState(a));
				DiagStartWatch(id);
			}
			if (a->IsPlayerRef() && g_rawHold) {   // S363 P2 safety: a bleedout event while DeD holds the state
				if (Now() - g_rawAt < 0.5f) {   // fired by DeD's own write: P2 cannot be used here
					g_rawUnsafe = true;
					SKSE::log::warn("{} P2 unsafe here: the bleedout event fired {:.2f} s after DeD wrote the state - graph pose from now on.", kTag,
						Now() - g_rawAt);
				} else {
					SKSE::log::info("{} P2: a bleedout event {:.1f} s into the hold (not DeD's write) - hand-back, then the hold again.", kTag, Now() - g_rawAt);
				}
				PlayerPose(false);
			}
			if (a->IsPlayerRef()) StartHandback(a);   // S363 M3
			return RE::BSEventNotifyControl::kContinue;
		}
	};

	struct EquipSink : RE::BSTEventSink<RE::TESEquipEvent>
	{
		RE::BSEventNotifyControl ProcessEvent(const RE::TESEquipEvent* a_ev, RE::BSTEventSource<RE::TESEquipEvent>*) override
		{
			if (!a_ev || !a_ev->actor || !Active()) return RE::BSEventNotifyControl::kContinue;
			auto* a = a_ev->actor->As<RE::Actor>();
			if (!a || a->IsPlayerRef()) return RE::BSEventNotifyControl::kContinue;
			const auto id = a->GetFormID();
			if (g_api->GetPhase(id) == DeDDowned::Phase::None && !g_api->IsRestrained(id)) return RE::BSEventNotifyControl::kContinue;
			SKSE::GetTaskInterface()->AddTask([id]() {
				if (auto* t = RE::TESForm::LookupByID<RE::Actor>(id)) CheckRestraints(t);   // S349 (spec 8)
			});
			return RE::BSEventNotifyControl::kContinue;
		}
	};
	EquipSink g_equipSink;

	struct MenuSink : RE::BSTEventSink<RE::MenuOpenCloseEvent>
	{
		float hoursAtOpen = -1.0f;
		RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_ev, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
		{
			if (a_ev && !a_ev->opening && g_giveTarget && a_ev->menuName == RE::ContainerMenu::MENU_NAME) {   // S349: Give restraints
				SKSE::GetTaskInterface()->AddTask([]() { AfterGive(); });
				return RE::BSEventNotifyControl::kContinue;
			}
			if (!a_ev || !Active() || a_ev->menuName != RE::SleepWaitMenu::MENU_NAME) return RE::BSEventNotifyControl::kContinue;
			auto* cal = RE::Calendar::GetSingleton();
			if (!cal) return RE::BSEventNotifyControl::kContinue;
			if (a_ev->opening) {
				hoursAtOpen = cal->GetHoursPassed();
			} else if (hoursAtOpen >= 0.0f) {
				const float passed = cal->GetHoursPassed() - hoursAtOpen;
				hoursAtOpen = -1.0f;
				if (passed > 0.01f) g_api->TimeSkipClear(std::format("wait/sleep {:.1f} h", passed).c_str());
			}
			return RE::BSEventNotifyControl::kContinue;
		}
	};

	// ---- leg 3: the module's DeD panel section ("downed": a status page and its settings) ----
	std::string SettingsJson()
	{
		using nlohmann::json;
		json groups = json::array();
		for (const auto& d : kSettings) {
			if (d.need >= 4 && !NeedMet(d.need)) continue;   // S448: that defeat mod is not installed; S456: nor a sale's destination
			if (groups.empty() || groups.back()["group"] != d.group) {
				groups.push_back({ { "group", d.group }, { "settings", json::array() } });
				if (!std::strcmp(d.group, kSpokenGroup)) {   // S363 V3: folded by default
					groups.back()["collapsible"] = true;
					groups.back()["collapsed"] = true;
				}
			}
			const float v = Setting(d.key);
			json row{ { "key", d.key }, { "label", d.label }, { "desc", d.desc } };
			if (!std::strcmp(d.key, "pair.all")) {   // S544: the page's three linked lines over the same number
				row["type"] = "pair";
				row["value"] = std::to_string(static_cast<int>(v + 0.5f));
			} else if (d.choices) {   // S451
				row["type"] = "choice";
				row["value"] = std::to_string(static_cast<int>(v + 0.5f));
				json opts = json::array();
				for (int i = 0; d.choices[i]; ++i) opts.push_back({ { "value", std::to_string(i) }, { "label", d.choices[i] } });
				row["options"] = opts;
			} else if (d.toggle) {
				row["type"] = "toggle";
				row["value"] = v >= 0.5f;
			} else {
				row["type"] = "slider";
				row["value"] = v;
				row["min"] = d.min;
				row["max"] = d.max;
				row["step"] = d.step;
				row["unit"] = d.unit;
			}
			groups.back()["settings"].push_back(row);
		}
		return utf8safe::Dump(json{ { "module", "downed" }, { "section", "settings" }, { "settings", groups } });
	}

	// S377: the Downed section's tabs (the "Defeats" history always; "Robbed" while there is a report)
	nlohmann::json DownedTabs()
	{
		auto tabs = nlohmann::json::array({ { { "id", "status" }, { "label", "Downed now" } } });
		if (!g_robReport.empty()) tabs.push_back({ { "id", "robbed" }, { "label", "Robbed" } });
		std::size_t n = 0;
		{
			std::lock_guard lk(g_histMx);
			n = g_history.size();
		}
		tabs.push_back({ { "id", "history" }, { "label", "Defeats" }, { "count", n } });   // draft (register 106)
		return tabs;
	}

	// S377 the defeat history: the list (newest first), or one defeat line by line. Drafts (register 106).
	std::string HistoryJson(int a_index)
	{
		using nlohmann::json;
		std::lock_guard lk(g_histMx);
		json items = json::array();
		json out{ { "module", "downed" }, { "section", "main" }, { "tab", "history" }, { "layout", "list" },
			{ "header", { { "eyebrow", "DeD Defeat" }, { "name", "Defeats" } } } };
		if (a_index < 0 || a_index >= static_cast<int>(g_history.size())) {
			g_histView = -1;
			for (int i = static_cast<int>(g_history.size()) - 1; i >= 0; --i) {
				const auto& r = g_history[static_cast<std::size_t>(i)];
				const std::string by = HistJoin(r.value("by", json::array()));
				const auto acts = r.value("acts", json::array()).size();
				items.push_back({ { "id", std::format("hist:{}", i) }, { "stay", true },
					{ "label", std::format("{} - {}{}{}", r.value("when", std::string{}), r.value("where", std::string{}),
								   by.empty() ? std::string() : " - beaten by " + by,
								   acts ? std::format(" ({} thing{} done)", acts, acts == 1 ? "" : "s") : std::string()) } });
			}
			if (items.empty())
				out["notice"] = { { "title", "No defeats yet" },
					{ "text", "When you are beaten, who beat you and what they did to you and your companions is kept here." } };
		} else {
			g_histView = a_index;
			const auto& r = g_history[static_cast<std::size_t>(a_index)];
			out["header"] = { { "eyebrow", "Defeat" }, { "name", r.value("when", std::string{}) } };
			items.push_back({ { "id", "hist:list" }, { "label", "Back to all defeats" }, { "stay", true } });
			items.push_back({ { "id", "histrow:where" }, { "label", "Where: " + r.value("where", std::string{}) }, { "stay", true } });
			if (const auto by = HistJoin(r.value("by", json::array())); !by.empty())
				items.push_back({ { "id", "histrow:by" }, { "label", "Beaten by: " + by }, { "stay", true } });
			if (const auto also = HistJoin(r.value("beaten", json::array())); !also.empty())
				items.push_back({ { "id", "histrow:beaten" }, { "label", "Beaten with you: " + also }, { "stay", true } });
			const auto acts = r.value("acts", json::array());
			int i = 0;
			for (const auto& a : acts)
				if (a.is_string()) items.push_back({ { "id", std::format("histrow:{}", i++) }, { "label", a.get<std::string>() }, { "stay", true } });
			if (acts.empty()) items.push_back({ { "id", "histrow:none" }, { "label", "Nothing was done to you." }, { "stay", true } });
			if (const auto end = r.value("end", std::string{}); !end.empty())
				items.push_back({ { "id", "histrow:end" }, { "label", "How it ended: " + end }, { "stay", true } });
		}
		out["items"] = items;
		return utf8safe::Dump(out);
	}

	// S530 (the user: "I also want the DeD Defeat menu to update the downed timer based on the secondary timer when the first one
	// freezes. That way the user doesn't perceive it as stuck"): how long the player has been down, counted by FrameTick, so by
	// the player's update or by the second clock, whichever runs. The seconds left wait while bound (S349): the rows say so.
	void PlayerDownRows(nlohmann::json& a_items, int a_left)
	{
		const auto row = [&](const char* a_id, const std::string& a_label) {
			a_items.push_back({ { "id", a_id }, { "label", a_label }, { "stay", true } });
		};
		// drafts (register 192)
		const int run = static_cast<int>(g_downRun);
		row("who:00000014", std::format("You - down for {}:{:02d}", run / 60, run % 60));
		const bool enc = g_enc.stage == Encounter::Stage::Running && !g_enc.turns.empty();
		if (g_tie.on) {
			row("down:knots", std::format("Bound: the knots are {:.0f}% loose", g_tie.loose * 100.0f));
			if (a_left > 0) row("down:left", std::format("{} s left once your hands are free", a_left));
		} else if (a_left > 0) {
			row("down:left", std::format("{} s left", a_left));
		} else if (enc) {
			row("down:left", "They are not done with you yet");
		}
		if (enc) row("down:turns", std::format("Their turns: {} of {}", std::min(g_enc.turn + 1, g_enc.turns.size()), g_enc.turns.size()));
		SKSE::log::info("{} PANEL status: you down {} s, {} s left, bound {}, knots {:.0f}%, turn {} of {}, second clock {} (S530).", kTag, run, a_left,
			g_tie.on, g_tie.loose * 100.0f, enc ? g_enc.turn + 1 : 0, g_enc.turns.size(), Now() - g_playerTickAt.load() > kClockQuiet);
	}

	std::string MainJson(std::uint32_t a_target = 0)
	{
		using nlohmann::json;
		json items = json::array();
		// S349 (spec 8): the panel opened on a downed / too-hurt / restrained person
		if (auto* t = (g_api && Active() && a_target) ? RE::TESForm::LookupByID<RE::Actor>(a_target) : nullptr;
			t && !t->IsPlayerRef() && !t->IsDead() && (g_api->GetPhase(a_target) != DeDDowned::Phase::None || g_api->IsRestrained(a_target))) {
			if (IsCompanion(t) && g_api->GetPhase(a_target) == DeDDowned::Phase::Downed) {   // S363 L5 (register 90)
				json potion{ { "id", "act:potion" }, { "label", "Give a health potion" } };
				if (auto* pc = RE::PlayerCharacter::GetSingleton(); pc && !HasHealthPotion(pc)) {
					potion["state"] = "dim";
					potion["reason"] = "You have no health potion.";
				}
				items.push_back(potion);
			}
			items.push_back({ { "id", "act:give" }, { "label", std::format("Give restraints to {}", NameOf(t)) } });
			if (g_api->IsRestrained(a_target)) items.push_back({ { "id", "act:free" }, { "label", std::format("Free {} from restraints", NameOf(t)) } });
		}
		if (g_api) {
			auto* player = RE::PlayerCharacter::GetSingleton();
			const auto& [map, lock] = RE::TESForm::GetAllForms();
			std::vector<RE::Actor*> rows;
			{
				[[maybe_unused]] const RE::BSReadLockGuard guard{ lock };
				if (map) {
					for (auto& [id, form] : *map) {
						if (!form || form->GetFormType() != RE::FormType::ActorCharacter) continue;
						if (g_api->GetPhase(id) != DeDDowned::Phase::None) rows.push_back(static_cast<RE::Actor*>(form));
					}
				}
			}
			for (auto* a : rows) {
				const bool down = g_api->GetPhase(a->GetFormID()) == DeDDowned::Phase::Downed;
				const int left = static_cast<int>(g_api->GetTimeLeft(a->GetFormID()));
				if (a == player && down) {   // S530
					PlayerDownRows(items, left);
					continue;
				}
				const char* n = a->GetDisplayFullName();
				std::string label = std::format("{} - {}, {} s left{}", (a == player) ? "You" : (n && *n ? n : "?"),
					down ? "down" : "too hurt to fight", left, g_api->IsRestrained(a->GetFormID()) ? ", restrained" : "");
				if (down && TiedByDeD(a->GetFormID())) label = std::format("{} - down and bound, {} s left once freed", n && *n ? n : "?", left);   // S530
				items.push_back({ { "id", std::format("who:{:08X}", a->GetFormID()) }, { "label", label }, { "stay", true } });
			}
		}
		json out{ { "module", "downed" }, { "section", "main" }, { "tab", "status" }, { "layout", "list" },
			{ "tabs", DownedTabs() },   // S363 N3 / S377
			{ "header", { { "eyebrow", "DeD Defeat" }, { "name", Active() ? "Active" : "Off" } } }, { "items", items } };
		if (!Active() && g_acheron)
			out["notice"] = { { "title", "DeD Defeat is off" }, { "text", "Acheron is switched on. Turn off Acheron's Enabled option in its MCM, then save and reload; or remove Acheron after the Prepare to Remove Acheron button in the DeD MCM." } };
		else if (!Active())
			out["notice"] = { { "title", "DeD Defeat is off" }, { "text", "DeD Defeat could not start (see DeDDowned.log)." } };
		else if (!OtherDefeatMods().empty())   // S456 A3.3 (drafts, register 142)
			out["notice"] = { { "title", "DeD Defeat is standing aside" }, { "text", StandAsideHow() } };
		else if (items.empty())
			out["notice"] = { { "title", "Nobody is down" }, { "text", "People you or others beat are listed here while they are down or too hurt to fight." } };
		return utf8safe::Dump(out);
	}

	void OnPanel(const char* a_module, const char* a_kind, const char* a_json, std::uint32_t a_target, void*)
	{
		if (!g_ui) return;
		const std::string kind = a_kind ? a_kind : "";
		const auto j = nlohmann::json::parse(a_json ? a_json : "{}", nullptr, false);
		const auto data = (!j.is_discarded() && j.contains("data") && j["data"].is_object()) ? j["data"] : nlohmann::json::object();
		const std::string section = data.value("section", std::string{ "main" });
		if (kind == "set") {
			const std::string key = data.value("key", std::string{});
			float v = 0.0f;
			bool ok = false;
			if (data.contains("value")) {
				const auto& val = data["value"];
				if (val.is_boolean()) { v = val.get<bool>() ? 1.0f : 0.0f; ok = true; }
				else if (val.is_number()) { v = val.get<float>(); ok = true; }
				else if (val.is_string()) { try { v = std::stof(val.get<std::string>()); ok = true; } catch (...) {} }
			}
			const SettingDef* def = nullptr;
			for (const auto& d : kSettings) if (key == d.key) def = &d;
			if (def && ok && g_api) {
				v = std::clamp(v, def->min, def->max);
				g_api->SetSetting(def->key, v);
				LoadSettings("panel");
				if (key == "execute.gate") {   // S519g: mirrored to Baka's copy
					if (auto* src = SKSE::GetModCallbackEventSource()) {
						SKSE::ModCallbackEvent ev{ RE::BSFixedString("DeD_ExecGateMirror"), RE::BSFixedString("downed"), v, nullptr };
						src->SendEvent(&ev);
					}
					SKSE::log::info("{} EXEC-GATE set to {:.0f} on the Defeat page -> sent to Baka's copy -- S519g", kTag, v);
				}
			}
			nlohmann::json res{ { "key", key }, { "value", data.contains("value") ? data["value"] : nlohmann::json() }, { "ok", def && ok && g_api } };
			if (!(def && ok && g_api)) res["reason"] = "unknown setting";
			g_ui->PanelSettingResult(a_module ? a_module : "downed", utf8safe::Dump(res).c_str());
			return;
		}
		if (kind == "act") {   // S349: restraint actions (the panel closes on a pick without "stay")
			const std::string pick = (!j.is_discarded() && j.contains("pick") && j["pick"].is_string()) ? j["pick"].get<std::string>() :
			                         data.value("pick", std::string{});
			auto* t = a_target ? RE::TESForm::LookupByID<RE::Actor>(a_target) : nullptr;
			SKSE::log::info("{} PANEL act '{}' on {}.", kTag, pick, t ? Name(t) : std::string("nobody"));
			if (t) {   // S388: an act from DeD's own menu on a beaten enemy
				const auto nid = a_target;
				SKSE::GetTaskInterface()->AddTask([nid]() { NotePartyAction(nid, "an act from the DeD menu"); });
			}
			if (t && pick == "act:give") {
				const auto id = a_target;
				SKSE::GetTaskInterface()->AddTask([id]() {
					if (auto* a = RE::TESForm::LookupByID<RE::Actor>(id)) OpenGive(a);
				});
				return;
			}
			if (t && pick == "act:potion") {   // S363 L5
				const auto id = a_target;
				SKSE::GetTaskInterface()->AddTask([id]() {
					if (auto* a = RE::TESForm::LookupByID<RE::Actor>(id); a && !a->IsDead()) GivePotionByPlayer(a, "downed menu");
				});
				return;
			}
			if (t && pick == "act:free") {
				FreeRestraints(t);
				return;
			}
		}
		if (kind == "act") {   // S377 the defeat history: a defeat picked, back to the list, or a row of the open one
			const std::string pick = (!j.is_discarded() && j.contains("pick") && j["pick"].is_string()) ? j["pick"].get<std::string>() :
			                         data.value("pick", std::string{});
			if (pick.rfind("hist", 0) == 0) {
				int idx = -1;
				if (pick.rfind("hist:", 0) == 0 && pick != "hist:list") {
					try { idx = std::stoi(pick.substr(5)); } catch (...) { idx = -1; }
				} else if (pick.rfind("histrow:", 0) == 0) {
					std::lock_guard lk(g_histMx);
					idx = g_histView;
				}
				auto pj = nlohmann::json::parse(HistoryJson(idx), nullptr, false);
				if (!pj.is_discarded()) pj["tabs"] = DownedTabs();
				g_ui->PanelPush("downed", utf8safe::Dump(pj).c_str());
				return;
			}
		}
		if (kind == "req" && data.value("tab", std::string{}) == "history") {   // S377
			auto pj = nlohmann::json::parse(HistoryJson(-1), nullptr, false);
			if (!pj.is_discarded()) pj["tabs"] = DownedTabs();
			g_ui->PanelPush("downed", utf8safe::Dump(pj).c_str());
			return;
		}
		if (kind == "req" && data.value("tab", std::string{}) == "robbed" && !g_robReport.empty()) {   // S363 N3 (register 91)
			// S394 (user: "hard to read and cramped when the list is large. Could they be listed in bullet point, in clearer
			// font, and scrollable?"): one bullet per robbery, the place lines under it; the panel scrolls the list
			nlohmann::json lines = nlohmann::json::array();
			for (std::size_t i = 0; i < g_robReport.size(); ++i)
				lines.push_back({ { "t", g_robReport[i] }, { "sub", i < g_robSub.size() && g_robSub[i] } });
			nlohmann::json out{ { "module", "downed" }, { "section", "main" }, { "tab", "robbed" }, { "layout", "list" },
				{ "tabs", DownedTabs() },   // S377
				{ "header", { { "eyebrow", "DeD Defeat" }, { "name", "Robbed" } } }, { "items", nlohmann::json::array() },
				{ "notice", { { "title", "Robbed" }, { "text", "What was taken while you were down, and by whom." }, { "lines", lines } } } };   // draft (register 121)
			g_ui->PanelPush("downed", utf8safe::Dump(out).c_str());
			return;
		}
		if (kind == "req" || kind == "act") {
			g_ui->PanelPush("downed", section == "settings" ? SettingsJson().c_str() : MainJson(a_target).c_str());
		}
	}

	ModEventSink g_modSink;
	LoadedSink   g_loadedSink;
	DeathSink    g_deathSink;
	BleedoutSink g_bleedSink;   // S363
	MenuSink     g_menuSink;

	template <class T>
	void Hook(const char* a_name, REL::VariantID a_vtbl, std::size_t a_index)
	{
		REL::Relocation<std::uintptr_t> vtbl{ a_vtbl };
		T::func = vtbl.write_vfunc(a_index, T::thunk);
		SKSE::log::info("{} HOOK {} installed (vtable index 0x{:X}).", kTag, a_name, a_index);
	}

	// vanilla wounded idles for the injured look (D-A51): listed once so the pick can be made from real names
	void ListWoundedIdles()
	{
		std::uint32_t n = 0;
		const auto& [map, lock] = RE::TESForm::GetAllForms();
		[[maybe_unused]] const RE::BSReadLockGuard guard{ lock };
		if (!map) return;
		for (auto& [id, form] : *map) {
			if (!form || form->GetFormType() != RE::FormType::Idle) continue;
			auto* idle = static_cast<RE::TESIdleForm*>(form);
			std::string low = idle->formEditorID.c_str() ? idle->formEditorID.c_str() : "";
			for (auto& c : low) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			if (low.find("wound") == std::string::npos && low.find("injur") == std::string::npos && low.find("hurt") == std::string::npos) continue;
			const auto* file = idle->GetFile(0);
			SKSE::log::info("{} WOUNDED-IDLE {} event='{}' plugin={}", kTag, idle->formEditorID.c_str(),
				idle->animEventName.c_str(), file ? file->fileName : "?");
			++n;
		}
		SKSE::log::info("{} WOUNDED-IDLE list: {} idle(s).", kTag, n);
	}

	// S453 (PR #4, unitek1): a VR vtable slot must hold committed, executable code before it is hooked
	bool ValidVRHookTarget(REL::VariantID a_vtable, std::size_t a_slot)
	{
		REL::Relocation<std::uintptr_t> table{ a_vtable };
		const auto slot = table.address() + sizeof(std::uintptr_t) * a_slot;
		MEMORY_BASIC_INFORMATION info{};
		if (!::VirtualQuery(reinterpret_cast<const void*>(slot), &info, sizeof(info)) ||
			info.State != MEM_COMMIT || (info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) ||
			slot + sizeof(std::uintptr_t) > reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize) return false;
		const auto target = *reinterpret_cast<const std::uintptr_t*>(slot);
		if (!::VirtualQuery(reinterpret_cast<const void*>(target), &info, sizeof(info)) ||
			info.State != MEM_COMMIT || (info.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
		const auto protection = info.Protect & 0xFF;
		return protection == PAGE_EXECUTE || protection == PAGE_EXECUTE_READ ||
		       protection == PAGE_EXECUTE_READWRITE || protection == PAGE_EXECUTE_WRITECOPY;
	}

	void Arm()
	{
		auto* data = RE::TESDataHandler::GetSingleton();
		g_api = DeDDowned::RequestApi1();
		g_ui = DeDUI::RequestApi2();
		if (!g_api) {
			SKSE::log::warn("{} DISARMED: DeDService is missing or too old (no DeDDowned_RequestApi).", kTag);
			return;
		}
		const bool acheron = (data && (data->LookupModByName("Acheron.esm") || data->LookupModByName("Acheron.esp"))) ||
		                     ::GetModuleHandleW(L"Acheron.dll") != nullptr;
		if (g_ui) g_ui->SetPanelHandler("downed", &OnPanel, nullptr);   // also when disarmed: the section says why
		g_acheron = acheron;
		g_api->SetAcheronPresent(acheron);
		if (acheron)
			SKSE::log::warn("{} Acheron is installed: DeD Downed stays off while Acheron's own Enabled toggle is on (D-A58; "
			                "DeD_MCM reports the toggle each reload).", kTag);
		// S453 (PR #4, unitek1, tested on VR 1.4.15): VR's Actor virtuals sit 2 slots later (CommonLibSSE-NG's
		// RelocateVirtual pairs agree); TESNPC::Activate is the same slot. Any other VR runtime, or a slot that is not
		// executable code, leaves the module disarmed as before.
		const bool vr = REL::Module::IsVR();
		const std::size_t healthDamageSlot = vr ? 0x106 : 0x104;
		const std::size_t combatUpdateSlot = vr ? 0xE6 : 0xE4;
		const std::size_t playerUpdateSlot = vr ? 0xAF : 0xAD;
		const std::size_t clampDamageSlot = vr ? 0x129 : 0x127;
		const std::size_t drinkPotionSlot = vr ? 0x111 : 0x10F;
		if (vr) {
			const auto version = REL::Module::get().version();
			if (version != REL::Version{ 1, 4, 15, 0 }) {
				g_api->SetModuleArmed(false);
				SKSE::log::warn("{} VR hooks disabled: unsupported runtime {} (S453).", kTag, version.string());
				return;
			}
			if (!ValidVRHookTarget(RE::VTABLE_Character[0], healthDamageSlot) ||
				!ValidVRHookTarget(RE::VTABLE_PlayerCharacter[0], healthDamageSlot) ||
				!ValidVRHookTarget(RE::VTABLE_Character[0], combatUpdateSlot) ||
				!ValidVRHookTarget(RE::VTABLE_Character[0], clampDamageSlot) ||
				!ValidVRHookTarget(RE::VTABLE_PlayerCharacter[0], clampDamageSlot) ||
				!ValidVRHookTarget(RE::VTABLE_Character[0], drinkPotionSlot) ||
				!ValidVRHookTarget(RE::VTABLE_PlayerCharacter[0], drinkPotionSlot) ||
				!ValidVRHookTarget(RE::VTABLE_PlayerCharacter[0], playerUpdateSlot) ||
				!ValidVRHookTarget(RE::VTABLE_TESNPC[0], 0x37)) {
				g_api->SetModuleArmed(false);
				SKSE::log::warn("{} VR hooks disabled: target validation failed; no vtable hooks installed (S453).", kTag);
				return;
			}
			SKSE::log::info("{} VR 1.4.15: VR vtable slots checked, arming (S453; detection / spell-hit call sites stay off).", kTag);
		}
		g_slFaction = RE::TESForm::LookupByEditorID<RE::TESFaction>("SexLabAnimatingFaction");
		g_brawlQuest = RE::TESForm::LookupByEditorID<RE::TESQuest>("DGIntimidateQuest");   // S374 27.5
		SKSE::log::info("{} BRAWL quest (DGIntimidateQuest): {} - unarmed fights between non-hostile actors are left alone too (27).",
			kTag, g_brawlQuest ? "found" : "not found");
		g_osFaction = data ? data->LookupForm<RE::TESFaction>(0xECA, "OStim.esp") : nullptr;
		g_followerFaction = RE::TESForm::LookupByID<RE::TESFaction>(0x0005C84E);   // CurrentFollowerFaction
		SKSE::log::info("{} scene factions: SexLab={} OStim={}; follower faction={}.", kTag, g_slFaction != nullptr,
			g_osFaction != nullptr, g_followerFaction != nullptr);

		Hook<HealthDamageNPC>("H1/H2 Character::HandleHealthDamage", RE::VTABLE_Character[0], healthDamageSlot);
		Hook<HealthDamagePlayer>("H1/H2 PlayerCharacter::HandleHealthDamage", RE::VTABLE_PlayerCharacter[0], healthDamageSlot);
		Hook<UpdateCombatNPC>("H3 Character::UpdateCombat", RE::VTABLE_Character[0], combatUpdateSlot);
		if (!vr) {   // S374 AA5
			REL::Relocation<std::uintptr_t> tpsVtbl{ RE::VTABLE_ThirdPersonState[0] };
			g_tpsUpdate = reinterpret_cast<CamUpdateFn>(*reinterpret_cast<std::uintptr_t*>(tpsVtbl.address() + 8 * 0x3));
			Hook<BleedoutCamUpdate>("AA5 BleedoutCameraState::Update", RE::VTABLE_BleedoutCameraState[0], 0x3);
		}
		if (auto* idm = RE::BSInputDeviceManager::GetSingleton()) {
			idm->AddEventSink<RE::InputEvent*>(&g_inputSink);
			SKSE::log::info("{} INPUT sink registered: the crawl and the camera read the keys, sticks and mouse while you are down (AA5).", kTag);
		}
		Hook<ClampNPC>("S363 DIAG Character::CheckClampDamageModifier", RE::VTABLE_Character[0], clampDamageSlot);
		Hook<ClampPlayer>("S363 DIAG PlayerCharacter::CheckClampDamageModifier", RE::VTABLE_PlayerCharacter[0], clampDamageSlot);
		Hook<DrinkNPC>("S363 G2 Character::DrinkPotion", RE::VTABLE_Character[0], drinkPotionSlot);
		Hook<DrinkPlayer>("S363 G2 PlayerCharacter::DrinkPotion", RE::VTABLE_PlayerCharacter[0], drinkPotionSlot);
		Hook<PlayerUpdate>("H4 PlayerCharacter::Update", RE::VTABLE_PlayerCharacter[0], playerUpdateSlot);
		Hook<ActivateNPC>("H5 TESNPC::Activate", RE::VTABLE_TESNPC[0], 0x37);
		SKSE::AllocTrampoline(64);   // S363 L2: Acheron's call sites (DoDetect, DoesMagicHitApply)
		CallHook<DetectHook>("L2 DoDetect", REL::RelocationID(41659, 42742), 0x526, 0x67B);
		CallHook<MagicHitHook>("L2b DoesMagicHitApply", REL::RelocationID(33742, 34526), 0x1E8, 0x20B);

		auto* events = RE::ScriptEventSourceHolder::GetSingleton();
		events->AddEventSink<RE::TESObjectLoadedEvent>(&g_loadedSink);
		events->AddEventSink<RE::TESDeathEvent>(&g_deathSink);
		events->AddEventSink<RE::TESEnterBleedoutEvent>(&g_bleedSink);   // S363 (log only)
		events->AddEventSink<RE::TESSleepStopEvent>(&g_sleepSink);
		events->AddEventSink<RE::TESEquipEvent>(&g_equipSink);   // S349: restraints (spec 8)
		events->AddEventSink<RE::TESHitEvent>(&g_hitSink);       // S352: D-A32   // S348: sleep clears "Wounded"
		if (auto* ui = RE::UI::GetSingleton()) ui->AddEventSink<RE::MenuOpenCloseEvent>(&g_menuSink);
		if (auto* mods = SKSE::GetModCallbackEventSource()) mods->AddEventSink(&g_modSink);

		LoadSettings("data loaded");
		g_skyrimNet = FindFunctions();   // S347: SkyrimNet public API (decisions need v12)
		SKSE::log::info("{} SkyrimNet API: {} (v{}), decisions {}.", kTag, g_skyrimNet ? "found" : "MISSING",
			g_skyrimNet && PublicGetVersion ? PublicGetVersion() : 0, PublicSendCustomDecisionToLLM ? "available" : "not available (chat fallback)");
		g_api->SetModuleArmed(true);
		g_armed = true;
		ClockStart();   // S529
		SKSE::log::info("{} ARMED: chances player {} / companions {} / NPCs {}, grace {:.1f} s, protected={}, companions may "
		                "finish={}, panel={}.", kTag, g_set.chancePlayer, g_set.chanceCompanion, g_set.chanceNPC,
			g_set.graceSeconds, g_set.downedProtected, g_set.companionsMayFinish, g_ui != nullptr);
		ListWoundedIdles();
		for (const char* e : { "CheckCorpse", "IdleSearchBody", "IdleTake" }) {   // S363 R3: kneel beside the downed player
			if ((g_kneelIdle = RE::TESForm::LookupByEditorID<RE::TESIdleForm>(e))) break;
		}
		SKSE::log::info("{} REVIVE kneel idle: {}.", kTag, g_kneelIdle ? g_kneelIdle->formEditorID.c_str() : "none found");
		g_pressEPotion = data ? data->LookupForm<RE::AlchemyItem>(0x84B, "Press E To Heal Followers.esp") : nullptr;   // S363 J1
		SKSE::log::info("{} Press E to Heal Followers: {}.", kTag, g_pressEPotion ?
			"found - its potion counts as a helper's heal (J1); DeD takes over its activation while a companion is down (L5)" :
			"not installed - DeD's own give-potion (K2 / L5)");
		g_pressEPerk = data ? data->LookupForm<RE::BGSPerk>(0x802, "Press E To Heal Followers.esp") : nullptr;   // S363 L5
		SKSE::log::info("{} Press E perk HealFollowers_Perk: {}.", kTag, g_pressEPerk ? "found (L5)" : "not found");
		g_bleedStart = RE::TESForm::LookupByID<RE::TESIdleForm>(0x00013ECC);   // S363 M4
		g_bleedStop = RE::TESForm::LookupByID<RE::TESIdleForm>(0x00013ECE);
		g_holdPackage = data ? data->LookupForm<RE::TESPackage>(0x807, "DeD_Framework.esp") : nullptr;   // S363 M7
		g_papyrusUtil = ::GetModuleHandleW(L"PapyrusUtil.dll") != nullptr;
		SKSE::log::info("{} Bleedout idles: start {} stop {} (M4); hold package {} PapyrusUtil {} (M7).", kTag,
			g_bleedStart ? "found" : "MISSING", g_bleedStop ? "found" : "MISSING", g_holdPackage ? "found" : "MISSING (older esp)",
			g_papyrusUtil ? "found" : "MISSING");
		g_sandboxPackage = RE::TESForm::LookupByID<RE::TESPackage>(0x000BFB6B);   // S363 N4b
		SKSE::log::info("{} Sandbox package DefaultSandboxCurrentLocation1024: {} (N4b).", kTag, g_sandboxPackage ? "found" : "MISSING");
		if (!CinemacamFound()) SKSE::log::info("{} CINEMACAM not loaded - no camera hand-off needed (S393).", kTag);
		g_thiefQuest = data ? data->LookupForm<RE::TESQuest>(0x806, "DeD_Framework.esp") : nullptr;   // S363 K4
		g_imBlackout = RE::TESForm::LookupByID<RE::TESImageSpaceModifier>(0x000B6301);   // S363 U4
		g_imFade = RE::TESForm::LookupByID<RE::TESImageSpaceModifier>(0x000F756D);
		g_imHold = RE::TESForm::LookupByID<RE::TESImageSpaceModifier>(0x000F756E);
		g_imBack = RE::TESForm::LookupByID<RE::TESImageSpaceModifier>(0x000F756F);
		g_imWake = RE::TESForm::LookupByID<RE::TESImageSpaceModifier>(0x000591A3);
		SKSE::log::info("{} Pass-out imods: blackout {} fade {} hold {} back {} wake {} (U4).", kTag, g_imBlackout ? "found" : "MISSING",
			g_imFade ? "found" : "MISSING", g_imHold ? "found" : "MISSING", g_imBack ? "found" : "MISSING", g_imWake ? "found" : "MISSING");
		SKSE::log::info("{} Thief quest DeD_DownedThieves: {}.", kTag, g_thiefQuest ? "found (K4 / D-K6)" : "NOT found - an older DeD_Framework.esp");
	}

	void SetupLog()
	{
		auto dir = SKSE::log::log_directory();
		if (!dir) return;
		auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>((*dir / "DeDDowned.log").string(), true);
		auto logger = std::make_shared<spdlog::logger>("DeDDowned", std::move(sink));
		logger->set_level(spdlog::level::trace);
		logger->flush_on(spdlog::level::trace);
		spdlog::set_default_logger(std::move(logger));
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse);
	SetupLog();
	if (auto* ser = SKSE::GetSerializationInterface()) {   // S377 the defeat history in the save
		ser->SetUniqueID(0x44444849);   // DDHI
		ser->SetSaveCallback(HistSave);
		ser->SetLoadCallback(HistLoad);
		ser->SetRevertCallback(HistRevert);
	}
	const auto ver = REL::Module::get().version();
	SKSE::log::info("{} loaded on runtime {}.{}.{}{} (S517: the gathered party spaced apart; S516: the old Downed test harness removed; S511: a wider party gather and the joiners gathered, the nudge off downed targets sooner, the safe place skips separate maps and logs its candidates; S506: the party gathered at the encounter start, the 5% scene floor for NPCs; S504: the victors' watch walks, then settles; A3b leg 2 build, S448b: the other-defeat-mod safety lock can be overridden; S444b: a sale ties first, says so and waits (Time before a sale); S444: being bound has consequences - extra turns, the fade; S443: Tie up test fixes - bound is held, loose means a fight, the bound prompt; S432: Tie up with a way out, no child in an encounter; S405: companions downed mid-encounter join it, the watchers' ring, fellows help their own up; S401 0.6.3).", kTag, ver.major(), ver.minor(), ver.patch(),
		REL::Module::IsVR() ? " VR" : "");
	SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* a_msg) {
		if (a_msg->type == SKSE::MessagingInterface::kDataLoaded) Arm();
		if ((a_msg->type == SKSE::MessagingInterface::kPostLoadGame || a_msg->type == SKSE::MessagingInterface::kNewGame) && g_api) {
			if (g_ui) g_ui->SetPanelHandler("downed", &OnPanel, nullptr);   // lesson 50: before the first press
			if (!g_armed) return;
			LoadSettings(a_msg->type == SKSE::MessagingInterface::kNewGame ? "new game" : "save loaded");
			if (g_api->GetSetting("state.dhlp", 0.0f) >= 0.5f) {   // S386: a stand-down never outlives a load
				g_api->SetSetting("state.dhlp", 0.0f);
				SKSE::log::info("{} STAND-DOWN cleared at the load: a captivity mod's dhlp-Suspend was still on in this save (S386).", kTag);
			}
			g_dhlpSince = 0.0f;
			g_noticeAt = Now() + 15.0f;   // S386: the other-defeat-mods notice, once the game runs
			g_watch.clear();              // S389: DeD_MCM releases the saved watchers at the load
			g_tie = TieState{};           // S432: TieTick picks a saved bond up again
			g_tieGiven.clear();
			g_esc = EscapeWait{};         // S583
			g_wakeGraceUntil = 0.0f;      // S392 (DeD_MCM still puts back any S391 calm a [REV-209] save holds)
			if (CinemacamFound()) {       // S393: a borrow outlasts a load - give it back; the frame tick borrows again if down
				g_cinema.release(kCinemaName);
				g_cinema.held = false;
			}
			{   // S381 AE1: the fight roster is runtime only
				const auto n = ClearFoes();
				g_partyDownAt = g_api->GetPhase(0x14) == DeDDowned::Phase::Downed ? Now() : 0.0f;
				if (n) SKSE::log::info("{} ROSTER cleared at the load ({} entries) (AE1).", kTag, n);
			}
			if (auto* pc = RE::PlayerCharacter::GetSingleton()) {   // S363 (log only): LoreRim Respawn makes the player essential
				auto* base = pc->GetActorBase();
				SKSE::log::info("{} DIAG player at load: essential={} (base {}) protected={} | {}", kTag, pc->IsEssential(),
					base && base->IsEssential(), pc->IsProtected(), DiagState(pc));
			}
			SyncWound("load");   // S351 (D-A69)
			if (Active() && g_api->GetPhase(0x14) == DeDDowned::Phase::None) ScheduleRestore("game load", false);   // S369 W1b: a save stuck before the fix
			g_n1On = false;      // S363 N1: per session
			if (auto* p = RE::PlayerCharacter::GetSingleton(); p && Active() && p->AsActorState()->IsBleedingOut() &&
				g_api->GetPhase(0x14) != DeDDowned::Phase::Downed) {
				p->SetLifeState(RE::ACTOR_LIFE_STATE::kAlive);
				SKSE::log::info("{} N1 load: the player's bleedout state cleared (DeD does not hold them down).", kTag);
			}
			if (Active() && g_api->GetPhase(0x14) != DeDDowned::Phase::Downed) CrawlSpeed(false);   // S363 G6: a save made while crawling
			if (a_msg->type == SKSE::MessagingInterface::kNewGame) {
				g_api->SetMigrated();
			} else if (Active() && !g_api->IsMigrated()) {
				// spec 14: the first armed load of a save that ran Acheron. Controls back here; DeD_MCM clears the
				// bridge's SNAcheron.* keys on its reload and marks the save migrated.
				PlayerControls(false, true);
				SKSE::log::info("{} MIGRATE: first load with DeD Downed armed - player controls restored; DeD_MCM clears the "
				                "old bridge state.", kTag);
			}
		}
	});
	return true;
}
