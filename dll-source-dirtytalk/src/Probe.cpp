// DeD Dirty Talk - the DT-0 scene / speech log, kept (log only) for the OStim test still owed (spec 2.5, F6).
// P1 scene actors (SexLab / OStim factions, 1 s poll), P2 SkyrimNet speech events with gaps, plus arousal (SLA faction
// rank, the source DT-0 chose, R4) and Fertility Mode's rank at scene start. The probe decorators and prompt of DT-0
// are gone (R3 answered). Lines start with [DT0]. ASCII only.
#include "PCH.h"
#include "Checks.h"
#include "Kinks.h"
#include "Module.h"
#include "Scene.h"
#include "Approach.h"

#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <unordered_set>

#include <nlohmann/json.hpp>

#include "PublicAPI.h"   // SkyrimNet public API (MIT, external/skyrimnet)

namespace DT
{
	namespace
	{
		constexpr auto kProbe = "[DT0]";
		constexpr float kOnlookerRange = 1050.0f;   // about 15 m (spec 7.3)

		using Clock = std::chrono::steady_clock;
		const auto g_t0 = Clock::now();
		double Now() { return std::chrono::duration<double>(Clock::now() - g_t0).count(); }

		RE::TESFaction* g_slFaction = nullptr;
		RE::TESFaction* g_osFaction = nullptr;
		RE::TESFaction* g_slaFaction = nullptr;
		RE::TESFaction* g_fmrFaction = nullptr;
		std::atomic<bool> g_inGame{ false };
		std::atomic<bool> g_pollStarted{ false };

		std::mutex g_mx;
		std::unordered_set<RE::FormID> g_inScene;
		std::unordered_map<RE::FormID, std::string> g_names;
		double g_lastSpeech = -1.0;
		std::unordered_map<std::string, int> g_speechCount;

		std::string Hex(RE::FormID a_id) { return std::format("{:08X}", a_id); }
		std::string Who(RE::Actor* a) { return a ? std::format("{} ({})", NameOf(a), Hex(a->GetFormID())) : "none"; }

		std::string CachedName(RE::FormID a_id)
		{
			std::lock_guard lk(g_mx);
			auto it = g_names.find(a_id);
			return it != g_names.end() ? it->second : Hex(a_id);
		}

		int Rank(RE::Actor* a, RE::TESFaction* f)
		{
			if (!a || !f) return -99;
			if (!a->IsInFaction(f)) return -1;
			return a->GetFactionRank(f, a->IsPlayerRef());
		}

		bool InScene(RE::Actor* a)
		{
			return a && ((g_slFaction && a->IsInFaction(g_slFaction)) || (g_osFaction && a->IsInFaction(g_osFaction)));
		}

		void LogBody(RE::Actor* a, const char* a_why)
		{
			SKSE::log::info("{} body ({}) {}: female={} child={} arousal(sla rank)={} fmr_rank={}{}", kProbe, a_why, Who(a), IsFemale(a),
				a->IsChild(), Rank(a, g_slaFaction), Rank(a, g_fmrFaction), Rank(a, g_fmrFaction) == 118 ? " OVULATING" : "");
		}

		std::unordered_set<RE::FormID> g_prevScene;
		double g_lastBodyLog = 0.0;
		double g_lastSummary = 0.0;

		void Poll()
		{
			if (!g_inGame) return;
			auto* pc = RE::PlayerCharacter::GetSingleton();
			auto* pl = RE::ProcessLists::GetSingleton();
			if (!pc || !pl || !pc->Is3DLoaded()) return;

			std::vector<RE::Actor*> loaded{ pc };
			for (auto& h : pl->highActorHandles) {
				auto ap = h.get();
				if (ap && ap.get() != pc && ap->Is3DLoaded() && !ap->IsDead()) loaded.push_back(ap.get());
			}
			std::unordered_set<RE::FormID> now;
			std::unordered_map<RE::FormID, std::string> names;
			std::vector<RE::Actor*> sceneActors;
			for (auto* a : loaded) {
				names[a->GetFormID()] = NameOf(a);
				if (InScene(a)) {
					now.insert(a->GetFormID());
					sceneActors.push_back(a);
				}
			}
			bool changed = false;
			for (auto* a : sceneActors) {
				if (!g_prevScene.contains(a->GetFormID())) {
					changed = true;
					SKSE::log::info("{} scene ON {} sexlab={} ostim={}", kProbe, Who(a), g_slFaction && a->IsInFaction(g_slFaction),
						g_osFaction && a->IsInFaction(g_osFaction));
					LogBody(a, "scene start");
					KinksReadOnce(a->GetFormID(), "scene start");   // 5.3: lazy, once per load
				}
			}
			for (auto id : g_prevScene) {
				if (!now.contains(id)) {
					changed = true;
					SKSE::log::info("{} scene OFF {} ({})", kProbe, names.contains(id) ? names[id] : "unloaded", Hex(id));
				}
			}
			if (changed && !sceneActors.empty()) {
				int onlookers = 0;
				for (auto* o : loaded) {
					if (now.contains(o->GetFormID())) continue;
					for (auto* s : sceneActors) {
						if (o->GetPosition().GetDistance(s->GetPosition()) <= kOnlookerRange) {
							++onlookers;
							break;
						}
					}
				}
				SKSE::log::info("{} scene set now {} actor(s), {} onlooker(s) within 15 m", kProbe, sceneActors.size(), onlookers);
			}
			{
				std::lock_guard lk(g_mx);
				g_inScene = now;
				g_names = std::move(names);
			}
			g_prevScene = std::move(now);

			const double t = Now();
			SceneTick(sceneActors, loaded, t);   // DT-3: the cue cards
			TurnsTick(t);                        // DT-5: the turns
			ApproachTick(t);                     // S484 (DT-6a): approaches
			ChecksTick(t);                       // S540: the bio questions
			MarasTick(t);                        // S494m (DT-M0): the MARAS probe (log only)
			if (!sceneActors.empty() && t - g_lastBodyLog >= 10.0) {
				g_lastBodyLog = t;
				for (auto* a : sceneActors) LogBody(a, "in scene");
			}
			if (t - g_lastSummary >= 60.0) {
				g_lastSummary = t;
				std::string speech;
				{
					std::lock_guard lk(g_mx);
					for (auto& [k, v] : g_speechCount) speech += std::format(" {}={}", k, v);
					g_speechCount.clear();
				}
				if (!speech.empty()) SKSE::log::info("{} minute: speech events{}", kProbe, speech);
			}
		}

		void OnSpeech(const std::string& a_type, const char* a_json)
		{
			RE::FormID from = 0, to = 0;
			size_t textLen = 0;
			std::string dataText;
			try {
				auto j = nlohmann::json::parse(a_json);
				from = j.value("originatingActorFormId", 0u);
				to = j.value("targetActorFormId", 0u);
				if (j.contains("data") && j["data"].is_string()) {
					dataText = j["data"].get<std::string>();
					textLen = dataText.size();
				}
			} catch (...) {
			}
			TurnsOnSpeech(a_type, from, to, dataText);   // DT-5
			ApproachOnSpeech(a_type, from, to, dataText);    // S484 (DT-6a)
			if (a_type != "direct_narration") KinksOnTalk(from, to);   // 5.6: the first talk with the player rolls kinks
			double gap = -1.0;
			bool fromScene = false, toScene = false, anyScene = false;
			const double t = Now();
			{
				std::lock_guard lk(g_mx);
				if (g_lastSpeech >= 0.0) gap = t - g_lastSpeech;
				g_lastSpeech = t;
				++g_speechCount[a_type];
				fromScene = g_inScene.contains(from);
				toScene = g_inScene.contains(to);
				anyScene = !g_inScene.empty();
			}
			if (!anyScene) return;   // the rhythm matters during scenes only
			SKSE::log::info("{} speech t={:.1f} {} from {}{} to {}{} gap={} len={}", kProbe, t, a_type, CachedName(from),
				fromScene ? " [in scene]" : "", CachedName(to), toScene ? " [in scene]" : "", gap < 0 ? "first" : std::format("{:.1f}s", gap), textLen);
		}
	}

	void ProbeInit()
	{
		auto* data = RE::TESDataHandler::GetSingleton();
		g_slFaction = RE::TESForm::LookupByEditorID<RE::TESFaction>("SexLabAnimatingFaction");
		g_osFaction = data ? data->LookupForm<RE::TESFaction>(0xECA, "OStim.esp") : nullptr;
		g_slaFaction = data ? data->LookupForm<RE::TESFaction>(0x3FC36, "SexLabAroused.esm") : nullptr;
		g_fmrFaction = data ? data->LookupForm<RE::TESFaction>(0x02666B, "Fertility Mode.esm") : nullptr;
		if (!g_fmrFaction) g_fmrFaction = RE::TESForm::LookupByEditorID<RE::TESFaction>("ImmersiveEffectsFaction");
		SKSE::log::info("{} factions: SexLab={} OStim={} SLA arousal={} FMR={}", kProbe, g_slFaction != nullptr, g_osFaction != nullptr,
			g_slaFaction != nullptr, g_fmrFaction != nullptr);

		if (FindFunctions() && PublicRegisterEventCallback) {
			for (const char* type : { "dialogue", "dialogue_player_text", "dialogue_player_stt", "direct_narration" }) {
				const std::string t = type;
				const auto id = PublicRegisterEventCallback(type, [t](const char* j) { OnSpeech(t, j ? j : "{}"); });
				SKSE::log::info("{} event callback '{}': {}", kProbe, type, id ? "registered" : "FAILED");
			}
		} else {
			SKSE::log::warn("{} SkyrimNet event callbacks unavailable: speech log off.", kProbe);
		}
		if (!g_pollStarted.exchange(true)) {
			std::thread([] {
				for (;;) {
					std::this_thread::sleep_for(std::chrono::seconds(1));
					if (auto* tasks = SKSE::GetTaskInterface()) tasks->AddTask([] { Poll(); });
				}
			}).detach();
		}
	}

	double ProbeNow() { return Now(); }

	bool InSceneFaction(std::uint32_t a_actor, bool& a_sexlab)   // S534
	{
		auto* a = RE::TESForm::LookupByID<RE::Actor>(a_actor);
		a_sexlab = a && g_slFaction && a->IsInFaction(g_slFaction);
		return InScene(a);
	}

	void ProbeOnLoad(const char* a_why)
	{
		g_inGame = true;
		SKSE::log::info("{} {}: scene / speech log on.", kProbe, a_why);
	}
}
