// S538 (the user: "new companions [are] released once upon recruit, and then the plugin would keep them from being
// pulled back into small talk"). The game's NPC small talk (Story Manager event ADIA / AHEL) has no exit: a phase waits
// on the partner's line, so a follower who walks away stays "in a scene" for good, and it is saved. FHU then refuses
// its animations and DeD's own approaches wait. DeD_CompanionSmallTalk.esl keeps companions out of new small talk;
// this frees each one ONCE: when they become a companion, and for every companion after a load (scenes stuck in a save).
// Only ambient small talk is stopped (the same rule as AmbientSceneVerdict); story, guild, DLC and main quest scenes,
// and any scene the player is in, are never touched.
// S547 (the user: "I want smalltalk kicked out completely as something that can interrupt DeD"): Sigrid's approach ended
// because Follower Interact With Gestures (a script event, not ADIA) took her for a "talk" scene. InUse() is the wider rule
// for people DeD is using right now, and the guard stops such a scene within half a second. Banter run from a follower
// mod's own long-running quest loses its scene only: the quest is never stopped.
#include "PCH.h"
#include "SmallTalk.h"
#include "Downed.h"

#include <atomic>
#include <cctype>
#include <chrono>
#include <map>
#include <mutex>
#include <set>
#include <thread>

namespace DeD::SmallTalk
{
	namespace
	{
		std::atomic<int>        g_gen{ 0 };
		std::mutex              g_mx;
		std::set<std::uint32_t> g_seen;   // companions already looked at since the load (under g_mx)

		std::map<std::uint32_t, std::set<std::string>> g_holds;   // S547: who DeD holds, and what for (under g_mx)
		std::map<std::pair<std::uint32_t, std::uint32_t>, std::chrono::steady_clock::time_point> g_kept;   // S547: KEPT lines, once a minute (game thread)

		const char* QuestId(RE::TESQuest* q) { return q && q->GetFormEditorID() ? q->GetFormEditorID() : ""; }

		std::string FileOf(const RE::TESForm* f)
		{
			const auto* x = f ? f->GetFile(0) : nullptr;
			return x ? std::string(x->GetFilename()) : std::string("?");
		}
		std::string Low(std::string s)
		{
			for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			return s;
		}
		bool HasWord(const std::string& a_low, std::initializer_list<const char*> a_words)
		{
			for (const char* w : a_words)
				if (a_low.find(w) != std::string::npos) return true;
			return false;
		}
		void StopSceneOnly(RE::BGSScene* a_scene)   // Papyrus Scene.Stop (no C++ call in CommonLib)
		{
			auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
			auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
			const auto handle = policy ? policy->GetHandleForObject(static_cast<RE::VMTypeID>(RE::BGSScene::FORMTYPE), a_scene) : 0;
			if (!handle) return;
			RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
			auto* args = RE::MakeFunctionArguments();
			vm->DispatchMethodCall2(handle, "Scene", "Stop", args, cb);
			delete args;
		}
	}

	std::string Verdict(RE::Actor* a, RE::BGSScene** a_out)
	{
		if (a_out) *a_out = nullptr;
		auto* sc = a ? a->GetCurrentScene() : nullptr;
		if (!sc || !sc->isPlaying || sc->isShuttingDown) return "none";
		if (a_out) *a_out = sc;
		auto* q = sc->parentQuest;
		if (!q) return "no quest";
		if (q->eventID != RE::QuestEvent::kActorDialogue && q->eventID != RE::QuestEvent::kActorHello) return "not started as NPC small talk";
		if (q->GetType() != RE::QUEST_DATA::Type::kNone) return "a story quest type";
		if (q->data.priority > 40) return std::format("priority {}", static_cast<int>(q->data.priority));
		if (auto* pc = RE::PlayerCharacter::GetSingleton(); pc && pc->GetCurrentScene() == sc) return "the player is in it";
		const std::string_view id(QuestId(q));
		for (const char* pre : { "MQ", "DLC1MQ", "DLC1VQ", "DLC2MQ", "TG", "DB", "MG", "C0", "CW", "DA", "Favor", "BQ" })
			if (id.starts_with(pre)) return std::string("blocked quest family ") + pre;
		return "";   // ambient small talk: may stop
	}

	// S547: for people DeD is using now. "" = small talk; a_quest = its quest is a one-off and stops with it.
	std::string InUse(RE::Actor* a, RE::BGSScene** a_out, bool& a_quest)
	{
		a_quest = false;
		if (a_out) *a_out = nullptr;
		auto* sc = a ? a->GetCurrentScene() : nullptr;
		if (!sc || !sc->isPlaying || sc->isShuttingDown) return "none";
		if (a_out) *a_out = sc;
		auto* q = sc->parentQuest;
		if (!q) return "no quest";
		if (auto* pc = RE::PlayerCharacter::GetSingleton(); pc && (a == pc || pc->GetCurrentScene() == sc)) return "the player is in it";
		if (q->GetType() != RE::QUEST_DATA::Type::kNone) return "a story quest type";
		if (!q->objectives.empty()) return "a quest with journal objectives";
		const std::string id(QuestId(q));
		for (const char* pre : { "MQ", "DLC1MQ", "DLC1VQ", "DLC2MQ", "TG", "DB", "MG", "C0", "CW", "DA", "Favor", "BQ" })
			if (id.starts_with(pre)) return std::string("blocked quest family ") + pre;
		const auto file = Low(FileOf(q));
		const bool vanilla = file == "skyrim.esm" || file == "update.esm" || file == "dawnguard.esm" || file == "hearthfires.esm" || file == "dragonborn.esm";
		const int  prio = static_cast<int>(q->data.priority);
		if (q->eventID == RE::QuestEvent::kActorDialogue || q->eventID == RE::QuestEvent::kActorHello) {
			if (vanilla && prio > 40) return std::format("priority {}", prio);
			a_quest = true;   // two people talking, started by the Story Manager
			return "";
		}
		if (q->eventID == RE::QuestEvent::kScript && prio <= 40 && !id.starts_with("WI") && !id.starts_with("WE") && !id.starts_with("dun")) {
			a_quest = true;   // chatter a mod starts by a script event (Follower Interact With Gestures, follower commentary)
			return "";
		}
		if (!vanilla && (HasWord(Low(id), { "banter", "chat", "smalltalk", "gossip", "idle" }) || HasWord(file, { "banter", "chatty", "smalltalk" })))
			return "";    // banter by name: the scene only
		return "not known as small talk";
	}

	int Free(RE::Actor* a, const char* a_why, bool a_act)
	{
		RE::BGSScene* sc = nullptr;
		bool quest = false;
		const auto why = InUse(a, &sc, quest);
		if (why == "none" || !sc) return 0;
		auto* q = sc->parentQuest;
		if (!why.empty()) {
			auto& last = g_kept[{ a->GetFormID(), sc->GetFormID() }];
			if (const auto now = std::chrono::steady_clock::now(); last.time_since_epoch().count() == 0 || now - last > std::chrono::seconds(60)) {
				last = now;
				SKSE::log::info("[DeDService] SMALLTALK-KEPT {} ({:08X}) for {}: scene {:08X} of quest '{}' ({}) - left alone: {} -- S547", a->GetDisplayFullName(), a->GetFormID(),
					a_why, sc->GetFormID(), QuestId(q), FileOf(q), why);
			}
			return 2;
		}
		if (a_act) {
			SKSE::log::info("[DeDService] SMALLTALK-STOPPED {} ({:08X}) for {}: scene {:08X} of quest '{}' ({}), phase {}, {} -- S547", a->GetDisplayFullName(), a->GetFormID(),
				a_why, sc->GetFormID(), QuestId(q), FileOf(q), static_cast<std::int32_t>(sc->currentPhaseIndex), quest ? "with its quest" : "the scene only");
			if (quest) q->Stop();
			else StopSceneOnly(sc);
			a->EvaluatePackage(false, true);
		}
		return 1;
	}

	void Hold(std::uint32_t a_actor, bool a_on, const std::string& a_who)
	{
		std::lock_guard lk(g_mx);
		if (a_on) {
			g_holds[a_actor].insert(Low(a_who));
			return;
		}
		if (const auto it = g_holds.find(a_actor); it != g_holds.end()) {
			it->second.erase(Low(a_who));
			if (it->second.empty()) g_holds.erase(it);
		}
	}

	// game thread, twice a second: anyone in a playing scene whom DeD is using is taken out of small talk
	static void Guard(int a_gen)
	{
		if (a_gen != g_gen.load()) return;
		static auto* sl = RE::TESForm::LookupByEditorID<RE::TESFaction>("SexLabAnimatingFaction");
		static auto* os = [] {
			auto* d = RE::TESDataHandler::GetSingleton();
			return d ? d->LookupForm<RE::TESFaction>(0xECA, "OStim.esp") : nullptr;
		}();
		auto* pl = RE::ProcessLists::GetSingleton();
		if (!pl) return;
		std::vector<std::pair<RE::NiPointer<RE::Actor>, std::string>> hit;
		for (auto& h : pl->highActorHandles) {
			auto a = h.get();
			if (!a || a->IsPlayerRef() || a->IsDead()) continue;
			auto* sc = a->GetCurrentScene();
			if (!sc || !sc->isPlaying || sc->isShuttingDown) continue;
			std::string use;
			{
				std::lock_guard lk(g_mx);
				if (const auto it = g_holds.find(a->GetFormID()); it != g_holds.end()) use = *it->second.begin();
			}
			if (use.empty() && Downed::GetSingleton().InUse(a->GetFormID())) use = "a defeat or a down";
			if (use.empty() && ((sl && a->IsInFaction(sl)) || (os && a->IsInFaction(os)))) use = "a sex scene";
			if (!use.empty()) hit.emplace_back(a, use);
		}
		for (auto& [a, use] : hit) Free(a.get(), use.c_str(), true);
	}

	// game thread only
	static void ReleaseOnce(RE::Actor* a, const char* a_why)
	{
		RE::BGSScene* sc = nullptr;
		const auto why = Verdict(a, &sc);
		if (why == "none") return;
		auto* q = sc ? sc->parentQuest : nullptr;
		if (!why.empty()) {
			SKSE::log::info("[DeDService] SMALLTALK-KEEP {} ({:08X}) {}: scene {:08X} of quest '{}' - kept: {} -- S538", a->GetDisplayFullName(), a->GetFormID(), a_why,
				sc ? sc->GetFormID() : 0, QuestId(q), why);
			return;
		}
		SKSE::log::info("[DeDService] SMALLTALK-RELEASE {} ({:08X}) {}: scene {:08X} of quest '{}' {:08X}, phase {} - the quest is stopped -- S538", a->GetDisplayFullName(),
			a->GetFormID(), a_why, sc->GetFormID(), QuestId(q), q ? q->GetFormID() : 0, static_cast<std::int32_t>(sc->currentPhaseIndex));
		if (q) q->Stop();   // the small-talk quest ends with its scene; the Story Manager may start it again later, without companions
	}

	// game thread: every loaded companion not looked at since the load is released once
	static void Sweep(int a_gen)
	{
		if (a_gen != g_gen.load()) return;
		auto* pl = RE::ProcessLists::GetSingleton();
		if (!pl) return;
		std::vector<RE::Actor*> fresh;
		std::set<std::uint32_t> now;
		for (auto& h : pl->highActorHandles) {
			auto ptr = h.get();
			auto* a = ptr.get();
			if (!a || a->IsPlayerRef() || a->IsDead() || !a->IsPlayerTeammate()) continue;
			now.insert(a->GetFormID());
			std::lock_guard lk(g_mx);
			if (g_seen.insert(a->GetFormID()).second) fresh.push_back(a);
		}
		{
			std::lock_guard lk(g_mx);   // one who left the party is looked at again if they rejoin
			for (auto it = g_seen.begin(); it != g_seen.end();) it = now.contains(*it) ? std::next(it) : g_seen.erase(it);
		}
		for (auto* a : fresh) ReleaseOnce(a, "on joining the party (or at load)");
	}

	void OnGameLoaded()
	{
		const int gen = ++g_gen;
		{
			std::lock_guard lk(g_mx);
			g_seen.clear();
			g_holds.clear();   // S547: nobody is held across a load (Baka and GS Poses take their holds again)
		}
		SKSE::log::info("[DeDService] SMALLTALK guard on: small talk never keeps anyone DeD is using -- S547");
		SKSE::log::info("[DeDService] SMALLTALK watch on: companions are freed once from NPC small talk when they join the party and after this load -- S538");
		std::thread([gen]() {
			std::this_thread::sleep_for(std::chrono::seconds(5));   // the load settles
			for (int n = 0; gen == g_gen.load(); ++n) {
				if (auto* t = SKSE::GetTaskInterface()) t->AddTask([gen, n]() {
					if (n % 6 == 0) Sweep(gen);
					Guard(gen);   // S547
				});
				std::this_thread::sleep_for(std::chrono::milliseconds(500));
			}
		}).detach();
	}

	void OnPreLoad() { ++g_gen; }
}
