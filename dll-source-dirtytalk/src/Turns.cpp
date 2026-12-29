// DeD Dirty Talk - the turn manager (leg DT-5; spec 7.2-7.8; D-DT24, D-DT52..D-DT58; who speaks: S443). It fills silence in
// scenes only: after the silence threshold with nothing voiced or being written, it asks one person to speak with a
// DirectNarration, so SkyrimNet renders that person's prompt with the cue card. It never purges and never talks over a line.
// Silence is read from SkyrimNet's own mod events (SkyrimNet_SpeechStarted / AudioStarted / AudioEnded, sender = the
// speaker) and its event callbacks (dialogue, narration, player lines). Every turn is logged with its outcome (7.7).
// Cue texts here are draft text (register Entry 92). ASCII only.
#include "PCH.h"
#include "Cues.h"
#include "Module.h"
#include "Scene.h"
#include "Vm.h"

#include <cstdio>
#include <deque>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <regex>
#include <unordered_map>

#include <nlohmann/json.hpp>

#include "PublicAPI.h"

namespace DT
{
	namespace
	{
		constexpr std::uint32_t kPlayer = 0x14;

		// ---- what SkyrimNet writes and plays; filled on SkyrimNet's threads, read on the game thread ----
		struct Heard
		{
			double        t = 0;
			std::string   kind;     // dialogue, direct_narration, dialogue_player_text, dialogue_player_stt
			std::uint32_t from = 0, to = 0;
			std::string   source;   // narrations: the trigger's name when the data names one
			bool          empty = false;
		};
		struct Sound { double t = 0; int what = 0; std::uint32_t who = 0; };   // 0 speech started, 1 audio started, 2 audio ended
		// S494j: the same, by speaker (sender 0 = no actor, e.g. the narrator), for the approach's walk-over lines
		struct BySpeaker { int open = 0; double last = 0.0; double pendUntil = 0.0; int starts = 0; };
		std::unordered_map<std::uint32_t, BySpeaker> g_bySpeaker;

		std::mutex          g_sx;
		std::deque<Heard>   g_heard;
		std::deque<Sound>   g_sounds;

		// ---- the game thread's picture ----
		int    g_audioOpen = 0;
		double g_lastAudio = -1.0;
		double g_lastQuiet = 0.0;       // the last moment a line was heard or a sound ended
		double g_pendingUntil = 0.0;    // a line is being written or waits for its audio
		bool   g_snsl = false, g_ostimNet = false;

		struct Turn
		{
			int           no = 0;
			std::uint32_t holder = 0, target = 0;
			std::string   cls, scene;
			double        sent = 0;
			bool          player = false, retry = false, closing = false, ours = false, foreign = false;
			std::string   foreignSource;
			int           phase = 0;   // 0 waiting for the line, 1 the holder spoke: watching its audio
			double        spokeAt = 0, audioStart = -1.0;
		};
		std::optional<Turn> g_turn;
		int                 g_turnNo = 0, g_sent = 0;
		std::uint32_t       g_lastHolder = 0, g_retryHolder = 0;
		std::unordered_map<std::uint32_t, double> g_picked;
		// S443: who spoke last, by any source; the onlooker cadence
		std::unordered_map<std::uint32_t, double> g_spokeAt;
		std::uint32_t       g_lastSpeaker = 0, g_lastOnlooker = 0;
		int                 g_sinceOnlooker = 0, g_onlookerTurns = 0, g_partTurns = 0;
		double              g_snslSilence = 0;
		std::uint32_t       g_markLast = 0;   // S452: the last "speaks next" mark, for its log line   // SNSL's nudge threshold when its nudge runs, else 0
		std::string         g_lastNarrSource;
		double              g_lastNarrAt = -100.0;
		double              g_leadPurgeAt = -100.0;   // S482: the last lead-mode purge (rate limit)
		int                 g_leadPurges = 0;         // S482: per scene, for the summary

		struct Track
		{
			double start = 0;
			std::vector<std::uint32_t> actors;
			std::map<std::uint32_t, double> orgasms;
			std::map<std::string, int> outcomes, sources;
			int sent = 0;
			bool sexlab = false;
			// S478 (DT-5b): the phase, the position seen, the orgasms already reacted to
			int phase = 0;
			std::string pos, posPending;
			double posAt = 0, posEvAt = -100.0;
			std::map<std::uint32_t, double> orgSeen;
			bool peakNarrated = false;
			// S494k: the phase from the scene itself, steady 8 s before it changes (auto-run or the player stepping back and forth)
			std::string firstPos;
			bool leftOpening = false;
			int phPending = -1;
			double phAt = 0;
		};
		std::map<std::string, Track> g_tracks;

		// ---- S478 (spec 7.11, leg DT-5b): event turns, phases, the passive mini-game, narration, conductor ----
		constexpr const char* kPhase[4] = { "Opening", "Building", "Peak", "Afterglow" };
		constexpr const char* kPhaseLine[4] = {   // draft text (register entry 155)
			"The scene has just begun: anticipation, first touches.",
			"Things are heating up.",
			"It is near its peak: short, breathless words.",
			"It has peaked; they are coming down.",
		};
		constexpr const char* kPhaseFact[4] = {   // S543: the same for the narrator's event, facts only (register entry 208)
			"It has just begun: anticipation, first touches.",
			"Things are heating up.",
			"It is near its peak.",
			"It has peaked; they are coming down.",
		};
		constexpr double kPhaseMult[4] = { 1.5, 1.0, 0.6, 1.5 };
		struct Ev { std::string kind, scene, detail; std::uint32_t who = 0; double at = 0; };
		std::deque<Ev> g_events;
		bool        g_ostimPlayerMuted = false;   // OStimNet muted by the player (read at an OStim scene's start)
		bool        g_peak = false;
		int         g_sinceNarr = 0;
		double      g_miniAt = 0;
		std::string g_narrUuid;
		bool        g_narrAsked = false;
		std::map<std::string, int>   g_sessionOutcomes;

		struct Closing { std::uint32_t holder = 0, target = 0; double ended = 0, waited = 0, tick = 0; std::string scene; bool quietSeen = false; };   // S475: waited = game-running time
		std::optional<Closing> g_closing;

		// S477 (the user: "Take over makes sense"): Dirty Talk takes over the scene's talk, both off by default. While it runs
		// an OStim scene OStimNet's NPC comments are muted (OStimNet.SetMuted, a session state); while it runs a SexLab scene
		// SNSL's silence nudge is set to 0 (SkyrimNetApi.PatchConfig, which SNSL's own menu uses; SNSL reads it live). Both
		// are put back when the last such scene ends. PatchConfig is saved, so the value to put back is also kept in a file
		// until then: a game that closes mid-scene gets it back at the next load.
		bool        g_ostimByUs = false, g_ostimWasMuted = false;
		bool        g_snslByUs = false;
		std::string g_snslWas;
		constexpr const char* kSnslGuard = "Data/SKSE/Plugins/DeDDirtyTalk_SNSL_restore.txt";

		void OStimMute(bool a_on)
		{
			if (!g_ostimNet || DeDVm::StaticMissing("OStimNet", "IsMuted")) return;   // S574: before 2.7 it cannot be muted: its own comments stand, no doubled ones
			if (a_on && !g_ostimByUs) {
				g_ostimByUs = true;
				g_ostimWasMuted = false;
				VmCall("OStimNet", "IsMuted", [](const Answer& a) {
					if (!g_ostimByUs) return;
					g_ostimWasMuted = a.truthy;
					if (!a.truthy) VmCall("OStimNet", "SetMuted", [](const Answer&) {}, true);
					SKSE::log::info("{} take-over: OStimNet comments {} -- S477", kTag, a.truthy ? "were already muted (left as they are)" : "muted for the scene");
				});
			} else if (!a_on && g_ostimByUs) {
				g_ostimByUs = false;
				if (!g_ostimWasMuted) VmCall("OStimNet", "SetMuted", [](const Answer&) {}, false);
				SKSE::log::info("{} take-over: OStimNet comments {} -- S477", kTag, g_ostimWasMuted ? "left muted (they were before)" : "back on");
			}
		}

		bool SnslNumber(const std::string& a_text, double& a_out)
		{
			try {
				std::size_t n = 0;
				a_out = std::stod(a_text, &n);
				return n > 0 && a_out >= 0.0 && a_out <= 600.0;
			} catch (...) {
				return false;
			}
		}

		void SnslWrite(double a_value, const char* a_why)
		{
			const std::string patch = std::format(R"({{ "sexlab": {{ "narration": {{ "silence_seconds": {} }} }} }})", a_value);
			const std::string why = a_why;
			VmCall("SkyrimNetApi", "PatchConfig", [a_value, why](const Answer& a) {
				SKSE::log::info("{} take-over: SNSL silence nudge -> {} s ({}): {} -- S477", kTag, a_value, why, a.truthy ? "ok" : "refused");
			}, RE::BSFixedString("Plugin_SkyrimNet_SexLab"), RE::BSFixedString(patch));
		}

		void SnslQuiet(bool a_on)
		{
			if (!g_snsl || !PublicGetPluginConfigValue) return;
			if (a_on && !g_snslByUs) {
				const std::string was = PublicGetPluginConfigValue("SkyrimNet_SexLab", "sexlab.narration.silence_seconds", "8");
				double v = 0;
				if (!SnslNumber(was, v) || v <= 0.0) return;   // already off (or unreadable): nothing to take over
				g_snslByUs = true;
				g_snslWas = std::format("{}", v);
				{
					std::ofstream f(kSnslGuard, std::ios::trunc);
					f << g_snslWas;
				}
				SnslWrite(0.0, std::format("the scene; yours was {} s", g_snslWas).c_str());
				g_snslSilence = 0.0;
			} else if (!a_on && g_snslByUs) {
				g_snslByUs = false;
				double v = 0;
				if (SnslNumber(g_snslWas, v)) SnslWrite(v, "put back");
				std::remove(kSnslGuard);
			}
		}

		// a value left by a game that closed mid-scene
		void SnslRecover()
		{
			std::string was;
			{
				std::ifstream f(kSnslGuard);
				if (!f || !(f >> was)) return;
			}
			double v = 0;
			if (SnslNumber(was, v) && v > 0.0) SnslWrite(v, "put back after a game that closed mid-scene");
			std::remove(kSnslGuard);
		}

		// D-DT53 / D-DT58: the chat box
		std::string g_holdBy;
		double      g_holdSince = 0;
		bool        g_ignoreMenu = false;

		struct Sink : RE::BSTEventSink<SKSE::ModCallbackEvent>
		{
			RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent* a_event, RE::BSTEventSource<SKSE::ModCallbackEvent>*) override
			{
				if (!a_event) return RE::BSEventNotifyControl::kContinue;
				const std::string_view n = a_event->eventName.c_str() ? a_event->eventName.c_str() : "";
				const int what = n == "SkyrimNet_SpeechStarted" ? 0 : n == "SkyrimNet_AudioStarted" ? 1 : n == "SkyrimNet_AudioEnded" ? 2 : -1;
				if (what >= 0) {
					std::lock_guard lk(g_sx);
					g_sounds.push_back({ ProbeNow(), what, a_event->sender ? a_event->sender->GetFormID() : 0 });
					if (g_sounds.size() > 400) g_sounds.pop_front();
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		} g_sink;

		// SNSL's silence nudge (SkyrimNet_SexLab_Scene.psc SilenceTick): sexlab.narration.silence_seconds (default 8, 0 = off), and
		// only while stage narration is Direct. Read from SkyrimNet's plugin config.
		double SnslSilence()
		{
			if (!g_snsl || !PublicGetPluginConfigValue) return 0.0;
			const auto level = PublicGetPluginConfigValue("SkyrimNet_SexLab", "sexlab.narration.stage_level", "Direct");
			double s = 8.0;
			try {
				s = std::stod(PublicGetPluginConfigValue("SkyrimNet_SexLab", "sexlab.narration.silence_seconds", "8"));
			} catch (...) {
			}
			return level == "Direct" && s > 0.0 ? s : 0.0;
		}

		RE::Actor* Get(std::uint32_t id) { return id ? RE::TESForm::LookupByID<RE::Actor>(id) : nullptr; }
		bool Usable(std::uint32_t id)
		{
			auto* a = Get(id);
			return a && !a->IsChild() && !a->IsDead() && a->Is3DLoaded();   // R0
		}
		bool HasPlugin(const char* a_name)
		{
			auto* d = RE::TESDataHandler::GetSingleton();
			return d && (d->LookupLoadedModByName(a_name) || d->LookupLoadedLightModByName(a_name));
		}
		void Count(const std::string& a_outcome, const Turn& t)
		{
			++g_sessionOutcomes[a_outcome];
			if (auto it = g_tracks.find(t.scene); it != g_tracks.end()) ++it->second.outcomes[a_outcome];
		}

		void Finish(const std::string& a_outcome, const std::string& a_detail)
		{
			if (!g_turn) return;
			auto t = *g_turn;
			g_turn.reset();
			Count(a_outcome, t);
			SKSE::log::info("{} turn #{} {} {}{}{}", kTag, t.no, a_outcome, t.player ? std::string("player") : NameOf(t.holder),
				t.retry ? " (retry)" : "", a_detail.empty() ? "" : " - " + a_detail);
			if (a_outcome == "CUT" && !t.retry && !t.closing) g_retryHolder = t.holder;   // D-DT54: asked again once
		}

		bool Held(double now)
		{
			auto* ui = RE::UI::GetSingleton();
			if (!ui) return false;
			const bool paused = ui->GameIsPaused();
			const char* by = paused ? "paused" : ui->IsMenuOpen("MagelightFocus") ? "MagelightFocus" : ui->IsMenuOpen("PrismaUI_FocusMenu") ? "PrismaUI_FocusMenu" : "";
			if (!*by) {
				if (!g_holdBy.empty()) SKSE::log::info("{} turns: hold ended ({}, {:.0f} s)", kTag, g_holdBy, now - g_holdSince);
				g_holdBy.clear();
				g_ignoreMenu = false;
				return false;
			}
			if (g_holdBy != by) {
				g_holdBy = by;
				g_holdSince = now;
				SKSE::log::info("{} turns: hold by {}", kTag, by);
			}
			// 7.2 point 3: a focus menu left open by another mod must not silence Dirty Talk forever
			if (!paused && !g_ignoreMenu && now - g_holdSince > 120.0) {
				g_ignoreMenu = true;
				SKSE::log::info("{} turns: {} open 120 s with the game running; ignored until it closes", kTag, by);
			}
			return paused || !g_ignoreMenu;
		}

		bool Busy(double now)
		{
			if (g_audioOpen > 0 && now - g_lastAudio > 30.0) {   // a line that never reported AudioEnded
				SKSE::log::info("{} turns: audio open {} s with no end; counted as ended", kTag, static_cast<int>(now - g_lastAudio));
				g_audioOpen = 0;
				g_lastQuiet = now;
			}
			return g_audioOpen > 0 || now < g_pendingUntil;
		}

		std::string Classify(const Heard& h)
		{
			if (h.kind == "dialogue_player_text" || h.kind == "dialogue_player_stt") return "player";
			if (h.kind == "direct_narration") {
				if (!h.source.empty()) return h.source.starts_with("tton_") ? "OStimNet" : (h.source.starts_with("sdb_") || h.source.starts_with("ded_")) ? "DeD" : "trigger " + h.source;
				return h.empty ? "scene comment (OStimNet)" : "narration (unknown)";
			}
			if (h.from == kPlayer) return "player (LLM)";
			return "";
		}

		void Send(double now, std::uint32_t a_holder, std::uint32_t a_target, const std::string& a_cls, const std::string& a_scene, bool a_player, bool a_closing,
			double a_silence, std::string a_cue = {})
		{
			Turn t;
			t.no = ++g_turnNo;
			t.holder = a_holder;
			t.target = a_target;
			t.cls = a_cls;
			t.scene = a_scene;
			t.sent = now;
			t.player = a_player;
			t.closing = a_closing;
			t.retry = a_holder == g_retryHolder && !a_player;
			if (t.retry) g_retryHolder = 0;
			++g_sent;
			if (static_cast<int>(Setting("turn.narrate")) == 2 && !a_player) ++g_sinceNarr;   // S478
			g_lastHolder = a_holder;
			g_picked[a_holder] = now;
			if (auto it = g_tracks.find(a_scene); it != g_tracks.end()) ++it->second.sent;
			std::string how;
			if (a_player) {
				if (Setting("turn.player_llm") >= 0.5f) {
					VmCall("SkyrimNetApi", "TriggerPlayerDialogue", [](const Answer&) {});
					how = "the LLM speaks for the player";
				} else {
					how = "a pause for the player";
				}
			} else {
				const std::string me = NameOf(a_holder), you = a_target ? NameOf(a_target) : std::string{};
				std::string cue = !a_cue.empty() ? a_cue : a_closing ? std::format("{} has one last thing to say as it ends.", me) :
				                        a_cls == "participant" ? (you.empty() ? std::format("{} says something in the heat of the moment.", me) :
				                                                                std::format("{} says something to {} in the heat of the moment.", me, you)) :
				                                                 std::format("{} reacts out loud to what is happening in front of them.", me);
				std::string note;   // S543: directions go to the cue card, never into the event
				// S478 (D-DT75): at the peak, short lines
				if (auto it = g_tracks.find(a_scene); it != g_tracks.end() && Setting("turn.phases") >= 0.5f && it->second.phase == 2 && !a_closing)
					note = "What you say now is short and breathless.";
				// S478 (D-DT76): narration woven into every Nth line
				const int every = std::clamp(static_cast<int>(Setting("turn.narrate_every")), 2, 12);
				if (static_cast<int>(Setting("turn.narrate")) == 1 && !a_closing && ++g_sinceNarr >= every) {
					g_sinceNarr = 0;
					note += (note.empty() ? "" : " ") + std::string("Begin with one short sentence in asterisks that describes the scene as a whole, then speak.");
					SKSE::log::info("{} narration turn (woven) on {} -- S478", kTag, me);
				}
				// S478 (D-DT69): conductor mode - let the current line finish, drop SkyrimNet's queued follow-ups
				if (Setting("turn.conductor") >= 0.5f) {
					VmCall("SkyrimNetApi", "PurgeDialogue", [](const Answer&) {}, true);
					SKSE::log::info("{} turn conductor: purge before {} -- S478", kTag, me);
				}
				CueNote(a_holder, note);   // an empty one clears the last
				VmCall("SkyrimNetApi", "DirectNarration", [](const Answer&) {}, RE::BSFixedString(cue), Get(a_holder), Get(a_target));
				how = std::format("narration to {}", you.empty() ? std::string("all") : you);
				g_pendingUntil = std::max(g_pendingUntil, now + 15.0);
			}
			SKSE::log::info("{} turn #{} send {} ({}{}) - {}; silence {:.1f} s", kTag, t.no, a_player ? std::string("player") : NameOf(a_holder), a_cls,
				t.retry ? ", retry" : "", how, a_silence);
			g_turn = t;
		}

		// S443 (the user, replacing D-DT25's "every second turn"): the people in the scene are the main speakers and take turns
		// with each other; every Nth line (any source) goes to an onlooker for flavor, a priority onlooker (cuckolded > enemies >
		// family) before a regular one. The player's pause (LLM off) stands in for every 4th participant turn.
		bool Grace(const Seat& a_seat, double now);   // S494m (D-DT145), below
		std::optional<Seat> Pick(const std::vector<Seat>& a_seats, bool a_snslWait)
		{
			std::vector<Seat> part, pri, reg;
			const Seat* player = nullptr;
			for (const auto& s : a_seats) {
				if (s.player) {
					if (!s.onlooker) player = &s;
					continue;
				}
				if (!Usable(s.id)) continue;
				if (PublicIsActorBusy && PublicIsActorBusy(s.id)) continue;
				if (!s.onlooker) {
					if (s.sexlab && a_snslWait) continue;   // SNSL's own nudge has this gap (S443)
					part.push_back(s);
				} else {
					if (Grace(s, ProbeNow())) continue;   // S494m (D-DT145)
					(s.rank > 0 ? pri : reg).push_back(s);
				}
			}
			if (g_peak) reg.clear();   // S478 (D-DT75): at the peak only onlookers with a stake speak
			const auto spoke = [](const Seat& s) { auto it = g_spokeAt.find(s.id); return it == g_spokeAt.end() ? -1.0 : it->second; };
			const int every = static_cast<int>(Setting("turn.onlooker_every"));
			const bool onlookerDue = every > 0 && g_sinceOnlooker >= every - 1;
			// S482 (bug, [REV-251]): the player was added to the participants after this check, so a scene whose other participant
			// could not speak right then gave the turn to an onlooker. The player in the scene now counts as a participant here.
			const bool playerHere = player != nullptr && Setting("turn.player_llm") >= 0.5f;
			// S482 (the user): with the LLM speaking for the player, every 3rd participant turn is the player's, whoever spoke last
			if (player && Setting("turn.player_llm") >= 0.5f && !onlookerDue && g_partTurns % 3 == 2 && g_lastSpeaker != kPlayer) {
				return *player;   // S482: the player's share, logged at the send
			}
			if ((onlookerDue || (part.empty() && !playerHere)) && (!pri.empty() || !reg.empty())) {
				const bool regular = reg.empty() ? false : pri.empty() || (g_onlookerTurns % 3 == 2);   // two of three onlooker turns to priority
				auto& pool = regular ? reg : pri;
				if (pool.size() > 1) std::erase_if(pool, [](const Seat& s) { return s.id == g_lastOnlooker; });
				std::stable_sort(pool.begin(), pool.end(), [&](const Seat& x, const Seat& y) { return x.rank != y.rank ? x.rank > y.rank : spoke(x) < spoke(y); });
				return pool.front();
			}
			if (player && Setting("turn.player_llm") >= 0.5f) part.push_back(*player);
			else if (player && g_partTurns % 4 == 3) return *player;
			if (part.empty()) return std::nullopt;
			if (g_retryHolder)
				for (const auto& s : part)
					if (s.id == g_retryHolder) return s;
			// take turns: whoever of the scene spoke longest ago (by any source), never the last speaker while another can speak
			if (part.size() > 1) std::erase_if(part, [](const Seat& s) { return s.id == g_lastSpeaker; });
			std::stable_sort(part.begin(), part.end(), [&](const Seat& x, const Seat& y) { return spoke(x) < spoke(y); });
			return part.front();
		}

		void EndScene(const std::string& a_key, Track& tr, double now)
		{
			std::string outc, src;
			for (const auto& [k, v] : tr.outcomes) outc += std::format("{}{} {}", outc.empty() ? "" : ", ", k, v);
			for (const auto& [k, v] : tr.sources) src += std::format("{}{} {}", src.empty() ? "" : ", ", k, v);
			std::string session;
			for (const auto& [k, v] : g_sessionOutcomes) session += std::format("{}{} {}", session.empty() ? "" : ", ", k, v);
			SKSE::log::info("{} turns summary scene {}: {:.0f} s, {} turn(s) sent; outcomes [{}]; lines by source [{}]; session [{}]; lead purges {}", kTag, a_key, now - tr.start,
				tr.sent, outc, src, session, g_leadPurges);
			g_leadPurges = 0;
			// D-DT56: one closing turn when a scene with an orgasm ends
			if (tr.orgasms.empty() || Setting("turn.closing") < 0.5f) return;
			std::uint32_t holder = 0, target = 0;
			double best = -1.0;
			for (const auto& [id, t] : tr.orgasms)
				if (id != kPlayer && t > best && Usable(id) && IsHumanoid(Get(id))) {
					best = t;
					holder = id;
				}
			if (!holder)
				for (const auto id : tr.actors)
					if (id != kPlayer && Usable(id) && IsHumanoid(Get(id))) holder = id;
			if (!holder) return;
			for (const auto id : tr.actors)
				if (id != holder && (id == kPlayer || !target)) target = id;
			g_closing = Closing{ holder, target, now, 0.0, now, a_key };
			CardKeep(holder, now + 600.0);   // S475: through a pause; trimmed to 30 s when the turn is sent
			SKSE::log::info("{} closing turn queued: {} (scene {})", kTag, NameOf(holder), a_key);
		}
	}

	namespace
	{
		// S478: a participant (not the player) of a scene to react, whoever spoke longest ago; a_not = someone to leave out
		std::optional<Seat> PickPart(const std::string& a_scene, std::uint32_t a_not)
		{
			std::optional<Seat> best;
			double bestAt = 1e18;
			for (const auto& s : Seats()) {
				if (s.scene != a_scene || s.onlooker || s.player || s.id == a_not || !Usable(s.id) || !IsHumanoid(Get(s.id))) continue;
				if (PublicIsActorBusy && PublicIsActorBusy(s.id)) continue;
				const auto it = g_spokeAt.find(s.id);
				const double at = it == g_spokeAt.end() ? -1.0 : it->second;
				if (at < bestAt) {
					bestAt = at;
					best = s;
				}
			}
			return best;
		}

		std::string ActsOf(const std::string& a_scene)
		{
			for (const auto& s : Scenes()) {
				if (std::format("{}{}", s.sexlab ? "s" : "o", s.tid) != a_scene) continue;
				std::set<std::string> seen;
				std::string out;
				for (const auto& a : s.acts)
					if (!a.type.empty() && seen.insert(a.type).second) out += (out.empty() ? "" : ", ") + a.type;
				return out;
			}
			return {};
		}

		// the narrator for D-DT76 narrator turns: SkyrimNet's own "Narrator" virtual NPC if the player has one, else DeD's
		void EnsureNarrator()
		{
			if (g_narrAsked) return;
			g_narrAsked = true;
			VmCall("SkyrimNetApi", "GetVirtualNPCUUID", [](const Answer& a) {
				if (!a.text.empty()) {
					g_narrUuid = a.text;
					SKSE::log::info("{} narrator: SkyrimNet's Narrator ({}) -- S478", kTag, a.text);
					return;
				}
				VmCall("SkyrimNetApi", "RegisterVirtualNPC", [](const Answer& r) {
					VmCall("SkyrimNetApi", "EnableVirtualNPC", [](const Answer&) {
						VmCall("SkyrimNetApi", "GetVirtualNPCUUID", [](const Answer& u) {
							g_narrUuid = u.text;
							SKSE::log::info("{} narrator: DeD's scene narrator registered ({}) -- S478", kTag, u.text.empty() ? std::string("NO UUID") : u.text);
						}, RE::BSFixedString("ded_scene_narrator"));
					}, RE::BSFixedString("ded_scene_narrator"));
					(void)r;
				}, RE::BSFixedString("ded_scene_narrator"), RE::BSFixedString("Narrator"), RE::BSFixedString(""), RE::BSFixedString("private"), RE::BSFixedString(""));
			}, RE::BSFixedString("Narrator"));
		}

		void SendNarration(double now, const std::string& a_scene, const char* a_why)
		{
			auto it = g_tracks.find(a_scene);
			if (it == g_tracks.end() || g_narrUuid.empty()) return;
			auto& tr = it->second;
			std::vector<std::string> who, watching;
			for (const auto id : tr.actors) who.push_back(id == kPlayer ? NameOf(RE::PlayerCharacter::GetSingleton()) : NameOf(id));
			for (const auto& s : Seats())
				if (s.scene == a_scene && s.onlooker) watching.push_back(s.player ? NameOf(RE::PlayerCharacter::GetSingleton()) : NameOf(s.id));
			std::string list;
			for (std::size_t i = 0; i < who.size(); ++i) list += (i ? (i + 1 == who.size() ? " and " : ", ") : "") + who[i];
			std::string cue = who.size() > 1 ? std::format("{} are together", list) : std::format("{} is alone with their pleasure", list);   // S543
			if (!watching.empty()) {
				std::string w;
				for (std::size_t i = 0; i < watching.size(); ++i) w += (i ? (i + 1 == watching.size() ? " and " : ", ") : "") + watching[i];
				cue += std::format("; {} watch{}", w, watching.size() == 1 ? "es" : "");
			}
			if (const auto acts = ActsOf(a_scene); !acts.empty()) cue += "; going on now: " + acts;
			if (Setting("turn.phases") >= 0.5f) cue += std::format(". {}", kPhaseFact[tr.phase]);
			else cue += ".";
			if (Setting("turn.conductor") >= 0.5f) VmCall("SkyrimNetApi", "PurgeDialogue", [](const Answer&) {}, true);
			NarratorNote("Describe the scene as a whole in two or three present-tense sentences. No dialogue.");
			VmCall("SkyrimNetApi", "DirectNarrationByUUID", [](const Answer&) {}, RE::BSFixedString(cue), RE::BSFixedString(g_narrUuid), RE::BSFixedString(""));
			g_pendingUntil = std::max(g_pendingUntil, now + 15.0);
			g_sinceNarr = 0;
			if (tr.phase == 2) tr.peakNarrated = true;
			SKSE::log::info("{} narration turn (narrator) scene {} ({}) -- S478", kTag, a_scene, a_why);
		}
	}

	namespace   // S494m (D-DT145 / D-DT152): the MARAS bridge in the turns
	{
		std::uint64_t g_mSeq = 0;           // the last MARAS catch seen
		bool          g_mHolding = false;
		double        g_mAt = 0.0;
		int           g_mBase = 0;
		std::vector<std::uint32_t> g_mWho;
		std::map<std::uint32_t, double> g_onlookSince;          // onlooker -> since when
		std::set<std::uint32_t> g_graceLogged;
		std::map<std::string, std::set<std::uint32_t>> g_cueSeen;   // scene -> onlookers whose forced catch was queued
		struct Ended { std::vector<std::uint32_t> actors; int phase = 0; bool left = false; double at = 0.0; };
		std::vector<Ended> g_recentEnds;

		int StartsOf(const std::vector<std::uint32_t>& a_ids)
		{
			int n = 0;
			for (const auto id : a_ids)
				if (auto it = g_bySpeaker.find(id); id && it != g_bySpeaker.end()) n += it->second.starts;
			return n;
		}

		// MARAS's catch owns the moment: Dirty Talk holds its own turns until the three people's reaction lines are done
		// (2 lines and quiet) or 30 s
		void MarasWatch(double now)
		{
			if (!MarasOn()) return;
			const auto c = MarasLastCatch();
			if (c.seq && c.seq != g_mSeq) {
				g_mSeq = c.seq;
				if (now - c.at < 30.0) {
					g_mHolding = true;
					g_mAt = c.at;
					g_mWho = { c.cheater, c.partner, c.victim };
					g_mBase = StartsOf(g_mWho);
					SKSE::log::info("{} MARAS {} {} + {}, seen by {}: holding Dirty Talk turns -- S494m", kTag, c.open ? "open walk-in" : "catch", NameOf(c.cheater),
						NameOf(c.partner), NameOf(c.victim));
				}
			}
			if (!g_mHolding) return;
			const int lines = StartsOf(g_mWho) - g_mBase;
			if ((lines >= 2 && !Busy(now)) || now - g_mAt >= 30.0) {
				g_mHolding = false;
				SKSE::log::info("{} MARAS catch hold done ({} lines, {:.0f} s) -- S494m", kTag, lines, now - g_mAt);
			}
		}

		// a closed MARAS partner watching waits for MARAS's catch before their first Dirty Talk turn
		bool Grace(const Seat& a_seat, double now)
		{
			if (a_seat.rank != 3 || !MarasOn()) return false;
			const double g = std::clamp(static_cast<double>(Setting("maras.grace")), 0.0, 30.0);
			const auto since = g_onlookSince.find(a_seat.id);
			if (g <= 0.0 || since == g_onlookSince.end()) return false;
			const auto c = MarasLastCatch();
			if (c.seq && c.victim == a_seat.id && c.at >= since->second - 1.0) return false;   // the catch came: the hold took over
			const auto tr = g_tracks.find(a_seat.scene);
			if (tr == g_tracks.end() || !MarasPartnerIn(a_seat.id, tr->second.actors)) return false;
			if (now - since->second < g) return true;
			if (g_graceLogged.insert(a_seat.id).second)
				SKSE::log::info("{} MARAS: no catch within {:.0f} s: {} speaks -- S494m", kTag, g, NameOf(a_seat.id));
			return false;
		}
	}

	std::string ScenePhaseLine(const std::string& a_scene)
	{
		if (Setting("turn.phases") < 0.5f) return {};
		const auto it = g_tracks.find(a_scene);
		return it == g_tracks.end() ? std::string{} : std::string(kPhaseLine[it->second.phase]);
	}

	void TurnsOnSpeech(const std::string& a_type, std::uint32_t a_from, std::uint32_t a_to, const std::string& a_data)
	{
		Heard h{ ProbeNow(), a_type, a_from, a_to, {}, false };
		if (a_type == "direct_narration") {
			static const std::regex trig(R"(\b((tton|sdb|ded|snsl|sexlab|ostim)[a-z0-9_]*))", std::regex::icase);
			std::smatch m;
			if (std::regex_search(a_data, m, trig)) h.source = m[1].str();
			std::string text = a_data;
			try {
				const auto j = nlohmann::json::parse(a_data);
				if (j.is_object()) text = j.value("text", j.value("content", a_data));
			} catch (...) {
			}
			h.empty = text.find_first_not_of(" \t\r\n\"{}") == std::string::npos;
		}
		std::lock_guard lk(g_sx);
		g_heard.push_back(std::move(h));
		if (g_heard.size() > 200) g_heard.pop_front();
	}

	void TurnsInit()
	{
		if (auto* src = SKSE::GetModCallbackEventSource()) src->AddEventSink(&g_sink);
		g_snsl = HasPlugin("SkyrimNet_SexLab.esp");
		g_ostimNet = HasPlugin("TT_OStimNet.esp");
		SKSE::log::info("{} turns: speech events hooked; SNSL={} OStimNet={}; chat hosts: Magelight focus and Prisma UI focus are asked by name", kTag,
			g_snsl, g_ostimNet);
	}

	void TurnsOnLoad()
	{
		{
			std::lock_guard lk(g_sx);
			g_heard.clear();
			g_sounds.clear();
		}
		OStimMute(false);   // S477
		SnslQuiet(false);
		SnslRecover();
		g_audioOpen = 0;
		g_pendingUntil = 0;
		g_lastQuiet = ProbeNow();
		g_turn.reset();
		g_closing.reset();
		g_tracks.clear();
		g_picked.clear();
		g_retryHolder = g_lastHolder = 0;
		g_spokeAt.clear();
		g_lastSpeaker = g_lastOnlooker = 0;
		g_sinceOnlooker = g_onlookerTurns = g_partTurns = 0;
		g_holdBy.clear();
		g_ignoreMenu = false;
		g_events.clear();   // S478
		g_ostimPlayerMuted = g_peak = false;
		g_sinceNarr = 0;
		g_miniAt = 0;
		g_narrUuid.clear();
		g_narrAsked = false;
		EnsureNarrator();   // S494c (F5): looked up at the load, so the first approach has its walk-over line
	}

	void TurnsTick(double now)
	{
		std::deque<Heard> heard;
		std::deque<Sound> sounds;
		{
			std::lock_guard lk(g_sx);
			heard.swap(g_heard);
			sounds.swap(g_sounds);
		}
		const double thr = std::clamp(static_cast<double>(Setting("turn.silence")), 2.0, 60.0);
		double thrEff = thr;   // S478: with the phase's pace
		const bool wasBusy = Busy(now);
		const double quietBefore = g_lastQuiet;

		// the scenes, their orgasms (D-DT55's drop) and their end
		std::set<std::string> live;
		for (const auto& s : Scenes()) {
			if (!s.sex) continue;   // S534: no scene turns in a hug or a dance
			const std::string key = std::format("{}{}", s.sexlab ? "s" : "o", s.tid);
			live.insert(key);
			auto [it, fresh] = g_tracks.try_emplace(key);
			if (fresh) {
				it->second.start = now;
				it->second.sexlab = s.sexlab;
				if (s.sexlab) g_snslSilence = g_snslByUs ? 0.0 : SnslSilence();   // S477: 0 while the nudge is ours
				SKSE::log::info("{} turns: scene {} on ({} actor(s)); threshold {:.0f} s{}", kTag, key, s.actors.size(), thr,
					s.sexlab ? (g_snslSilence > 0 ? std::format("; SNSL nudge at {:.0f} s, Dirty Talk from {:.0f} s", g_snslSilence, g_snslSilence + 4.0) :
					                                std::string("; SNSL nudge off")) : std::string{});
				const Ended* cont = nullptr;   // S494m (D-DT145): MARAS's "allowed, join" restart: the same people plus one within 10 s
				if (MarasOn())
					for (const auto& r : g_recentEnds)
						if (now - r.at <= 10.0 && s.actors.size() > r.actors.size() &&
							std::all_of(r.actors.begin(), r.actors.end(), [&](std::uint32_t x) { return std::find(s.actors.begin(), s.actors.end(), x) != s.actors.end(); }))
							cont = &r;
				if (cont) SKSE::log::info("{} turns: scene {} goes on from the one that ended {:.1f} s ago (MARAS's join): no start turn, phase kept -- S494m", kTag, key, now - cont->at);
				if (!s.sexlab) {   // S478 (D-DT73): the start, once OStimNet's own start comment is muted
					if (!cont) g_events.push_back({ "start", key, {}, 0, now + 2.0 });
					if (g_ostimNet && !g_ostimByUs)
						VmCall("OStimNet", "IsMuted", [](const Answer& a) { g_ostimPlayerMuted = a.truthy; });
				}
				it->second.pos = s.sceneId;
				it->second.firstPos = s.sceneId;   // S494k
				it->second.phase = cont ? cont->phase : 0;
				it->second.leftOpening = cont && cont->left;
				if (Setting("turn.phases") >= 0.5f) SKSE::log::info("{} phase {}: - -> {} -- S478", kTag, key, kPhase[0]);
			}
			auto& tr = it->second;
			tr.actors = s.actors;
			for (const auto id : s.actors)
				if (const double o = OrgasmAt(id); o > 0) tr.orgasms[id] = o;
			if (!s.sexlab) {
				// S478 (D-DT73): a position change, steady for 8 s, at most one per 20 s
				if (s.sceneId == tr.pos) {
					tr.posPending.clear();
				} else if (s.sceneId != tr.posPending) {
					tr.posPending = s.sceneId;
					tr.posAt = now;
				} else if (now - tr.posAt >= 8.0 && now - tr.posEvAt >= 20.0) {
					tr.pos = s.sceneId;
					tr.posPending.clear();
					tr.posEvAt = now;
					g_events.push_back({ "position", key, {}, 0, now });
				}
				// S478 (D-DT73): an orgasm; several within 5 s are one reaction
				for (const auto& [id, t] : tr.orgasms) {
					auto& seen = tr.orgSeen[id];
					if (seen == t) continue;
					seen = t;
					const bool merged = std::any_of(g_events.begin(), g_events.end(), [&](const Ev& e) { return e.kind == "orgasm" && e.scene == key && now - e.at < 5.0; });
					if (!merged) g_events.push_back({ "orgasm", key, {}, id, now });
				}
			}
			// S478 (D-DT75): the phase
			if (Setting("turn.phases") >= 0.5f) {
				int col = 0;
				for (const auto id : s.actors) {
					int v = 0;
					col = std::max(col, ArousalColumn(id, v));
				}
				// S494k (the user: no arbitrary timers; the dialogue treated the scene as over while it ran): SexLab P+ gives the
				// stage's place (the first, a middle one, a climax or the last); OStim and older SexLab: arousal and the first
				// position change. An orgasm is an event, not a phase: no afterglow inside a running scene (the closing turn follows it).
				int ph = s.stageHint >= 0 ? s.stageHint : col >= 2 ? 2 : (col >= 1 || s.sceneId != tr.firstPos) ? 1 : 0;
				if (ph == 0 && tr.leftOpening) ph = 1;   // back on the first stage: not "just begun" again
				if (ph == tr.phase) {
					tr.phPending = -1;
				} else if (ph != tr.phPending) {
					tr.phPending = ph;
					tr.phAt = now;
				} else if (now - tr.phAt >= 8.0) {
					SKSE::log::info("{} phase {}: {} -> {} ({}) -- S478 S494k", kTag, key, kPhase[tr.phase], kPhase[ph], s.stageHint >= 0 ? "the stage" : "arousal / position");
					tr.phase = ph;
					tr.phPending = -1;
					if (ph >= 1) tr.leftOpening = true;
					if (static_cast<int>(Setting("turn.narrate")) == 2 && !(ph == 2 && tr.peakNarrated)) g_events.push_back({ "narration", key, "phase", 0, now });
				}
			}
		}
		for (auto it = g_tracks.begin(); it != g_tracks.end();) {
			if (live.contains(it->first)) {
				++it;
				continue;
			}
			if (g_turn && g_turn->scene == it->first && !g_turn->closing) Finish("EXPIRED", "the scene ended");
			g_recentEnds.push_back({ it->second.actors, it->second.phase, it->second.leftOpening, now });   // S494m
			g_cueSeen.erase(it->first);
			EndScene(it->first, it->second, now);
			it = g_tracks.erase(it);
		}
		{   // S477: the take-over, while Dirty Talk runs a scene of that kind
			const bool run = Setting("dt.on") >= 0.5f && Setting("turn.on") >= 0.5f;
			const bool ost = std::any_of(g_tracks.begin(), g_tracks.end(), [](const auto& t) { return !t.second.sexlab; });
			const bool sl = std::any_of(g_tracks.begin(), g_tracks.end(), [](const auto& t) { return t.second.sexlab; });
			OStimMute(run && ost && Setting("turn.mute_ostimnet") >= 0.5f);
			SnslQuiet(run && sl && Setting("turn.snsl_quiet") >= 0.5f);
			// S478 (D-DT74): while the nudge is ours, SNSL's mini-game summary is context only: a short-lived event, no turn
			if (g_snslByUs && now - g_miniAt >= 20.0) {
				g_miniAt = now;
				for (const auto& [key, t] : g_tracks) {
					if (!t.sexlab || t.actors.empty()) continue;
					const std::string k = key;
					VmCall("SkyrimNet_SexLab_OrgasmEngine", "GetMiniGameSummary", [k](const Answer& a) {
						if (a.text.find_first_not_of(" \t\r\n") == std::string::npos) return;
						VmCall("SkyrimNetApi", "RegisterShortLivedEvent", [](const Answer&) {}, RE::BSFixedString("ded_dt_minigame_" + k), RE::BSFixedString("ded_dt_minigame"),
							RE::BSFixedString(a.text), RE::BSFixedString(""), 60000, static_cast<RE::Actor*>(nullptr), static_cast<RE::Actor*>(nullptr));
						SKSE::log::info("{} mini-game summary as context ({} chars) -- S478", kTag, a.text.size());
					}, Get(t.actors.front()));
				}
			}
			g_peak = Setting("turn.phases") >= 0.5f && std::any_of(g_tracks.begin(), g_tracks.end(), [](const auto& t) { return t.second.phase == 2; });
			if (g_tracks.empty() && !g_events.empty()) g_events.clear();
		}

		// lines: sources for the summary, the outcome of the waiting turn, SKIPPED
		for (const auto& h : heard) {
			g_lastQuiet = std::max(g_lastQuiet, h.t);
			if (h.kind != "dialogue") g_pendingUntil = std::max(g_pendingUntil, h.t + 15.0);
			else g_pendingUntil = std::max(g_pendingUntil, h.t + 8.0);
			const bool ours = g_turn && !g_turn->ours && h.kind == "direct_narration" && h.from == g_turn->holder && h.t - g_turn->sent < 6.0 && !g_turn->player;
			if (ours) {
				g_turn->ours = true;
				continue;
			}
			std::string src = Classify(h);
			if (h.kind == "direct_narration") {
				g_lastNarrSource = src;
				g_lastNarrAt = h.t;
			}
			if (h.kind == "dialogue") {
				const bool fromTurn = g_turn && !g_turn->player && h.from == g_turn->holder;
				src = fromTurn ? "Dirty Talk" : h.from == kPlayer ? "player (LLM)" : h.t - g_lastNarrAt < 8.0 ? g_lastNarrSource : "SkyrimNet";
			}
			for (auto& [k, tr] : g_tracks) ++tr.sources[src.empty() ? "unknown" : src];
			// S482 (the user: "Let's grab those next lines early"): with "Dirty Talk leads the scene's talk" on, a line SkyrimNet
			// chose by itself (not a Dirty Talk turn, not narration-driven, not an answer to the player) is let finish and
			// whatever SkyrimNet queued behind it is dropped, so the next slot is Dirty Talk's. An answer to the player (12 s) stays.
			if (h.kind == "dialogue" && src == "SkyrimNet" && !g_tracks.empty() && !g_closing && Setting("turn.conductor") >= 0.5f &&
				Setting("turn.on") >= 0.5f && Setting("dt.on") >= 0.5f) {
				const auto pa = g_spokeAt.find(kPlayer);
				const bool answer = pa != g_spokeAt.end() && h.t - pa->second < 12.0;
				if (answer) {
					SKSE::log::info("{} turn lead: {}'s line answers the player; SkyrimNet's queue kept -- S482", kTag, NameOf(h.from));
				} else if (h.t - g_leadPurgeAt >= 1.0) {
					g_leadPurgeAt = h.t;
					++g_leadPurges;
					VmCall("SkyrimNetApi", "PurgeDialogue", [](const Answer&) {}, true);
					SKSE::log::info("{} turn lead: {}'s line was SkyrimNet's own pick; it finishes, its queued follow-ups are dropped -- S482", kTag, NameOf(h.from));
				}
			}
			if (h.kind == "dialogue" && h.from) {   // S443: who spoke, for taking turns and the onlooker cadence
				g_spokeAt[h.from] = h.t;
				CardOnSpoke(h.from);   // S488: the element draw moves on with each of their lines
				g_lastSpeaker = h.from;
				const auto seats = Seats();
				const auto it = std::find_if(seats.begin(), seats.end(), [&](const Seat& s) { return s.id == h.from; });
				if (it != seats.end() && it->onlooker && !it->player) {
					g_sinceOnlooker = 0;
					g_lastOnlooker = h.from;
				} else if (it != seats.end()) {
					++g_sinceOnlooker;
				}
			}
			// S477 (bug): a player line - typed, spoken, or written by the LLM for the player - arrives as dialogue_player_*, never
			// as dialogue, so the rotation did not see the player speak: the player then always looked longest-silent and could get
			// every participant turn in a row ([REV-244] s1).
			if (h.kind == "dialogue_player_text" || h.kind == "dialogue_player_stt") {
				g_spokeAt[kPlayer] = h.t;
				g_lastSpeaker = kPlayer;
				if (!g_tracks.empty()) {
					++g_sinceOnlooker;
					SKSE::log::info("{} rotation: the player spoke ({}) -- S477", kTag, h.kind == "dialogue_player_stt" ? "voice" : "text");
				}
			}
			if (g_closing && h.kind == "dialogue" && h.from != g_closing->holder && h.t > g_closing->ended) {
				SKSE::log::info("{} closing turn skipped: {} spoke after the scene ended ({})", kTag, NameOf(h.from), src);
				g_closing.reset();
			}
			if (!g_turn) {
				// SKIPPED (7.7): a silence over half the threshold was running and someone else spoke first
				if (!wasBusy && !g_tracks.empty() && h.t - quietBefore > thr / 2.0 && h.t - quietBefore < thr) {
					for (auto& [k, tr] : g_tracks) ++tr.outcomes["SKIPPED"];
					++g_sessionOutcomes["SKIPPED"];
					SKSE::log::info("{} turn SKIPPED: {} spoke after {:.1f} s of silence ({})", kTag, NameOf(h.from), h.t - quietBefore, src.empty() ? "unknown" : src);
				}
				continue;
			}
			auto& t = *g_turn;
			if (t.player) {
				if (h.kind == "dialogue_player_text" || h.kind == "dialogue_player_stt" || (h.kind == "dialogue" && h.from == kPlayer)) Finish("SPOKEN", "the player");
				continue;
			}
			if (t.phase != 0) continue;
			if (h.kind == "direct_narration" || h.kind == "dialogue_player_text" || h.kind == "dialogue_player_stt") {
				t.foreign = true;
				t.foreignSource = src;
			} else if (h.kind == "dialogue") {
				if (h.from == t.holder) {
					t.phase = 1;
					t.spokeAt = h.t;
				} else {
					Finish("OVERRIDDEN", std::format("{} spoke first ({})", NameOf(h.from), src.empty() ? "unknown" : src));
				}
			}
		}

		// sounds: the busy state, and the audio of a turn's line (CUT, D-DT54)
		for (const auto& s : sounds) {
			{   // S494j
				auto& b = g_bySpeaker[s.who];
				if (s.what == 0) b.pendUntil = std::max(b.pendUntil, s.t + 15.0);
				if (s.what == 1) { ++b.open; ++b.starts; b.last = s.t; b.pendUntil = 0.0; }
				if (s.what == 2) { b.open = std::max(0, b.open - 1); b.last = s.t; }
			}
			if (s.what == 0) g_pendingUntil = std::max(g_pendingUntil, s.t + 15.0);
			if (s.what == 1) {
				++g_audioOpen;
				g_lastAudio = s.t;
				g_pendingUntil = 0;
				if (g_turn && !g_turn->player && g_turn->phase <= 1 && s.who == g_turn->holder && g_turn->audioStart < 0) g_turn->audioStart = s.t;
			}
			if (s.what == 2) {
				g_audioOpen = std::max(0, g_audioOpen - 1);
				g_lastAudio = s.t;
				g_lastQuiet = std::max(g_lastQuiet, s.t);
				if (g_turn && g_turn->phase == 1 && s.who == g_turn->holder && g_turn->audioStart >= 0) {
					if (s.t - g_turn->audioStart < 1.0) Finish("CUT", std::format("audio {:.1f} s (inferred)", s.t - g_turn->audioStart));
					else Finish(g_turn->foreign ? "COMBINED" : "SPOKEN", g_turn->foreign ? "with " + g_turn->foreignSource : std::string{});
				}
			}
		}

		// S494m: MARAS's catch, the onlookers' arrival, the forced catch (D-DT145 / D-DT152)
		std::erase_if(g_recentEnds, [&](const Ended& r) { return now - r.at > 10.0; });
		MarasWatch(now);
		{
			std::set<std::uint32_t> watching;
			for (const auto& st : Seats()) {
				if (!st.onlooker) continue;
				watching.insert(st.id);
				g_onlookSince.try_emplace(st.id, now);
				if (!st.cue.empty() && g_tracks.contains(st.scene) && g_cueSeen[st.scene].insert(st.id).second) {
					g_events.push_back({ "forcedcatch", st.scene, st.cue, st.id, now });
					SKSE::log::info("{} forced catch: {} -- queued -- S494m", kTag, st.cue);
				}
			}
			std::erase_if(g_onlookSince, [&](const auto& kv) { return !watching.contains(kv.first); });
			std::erase_if(g_graceLogged, [&](std::uint32_t x) { return !watching.contains(x); });
		}

		// timeouts
		if (g_turn) {
			auto& t = *g_turn;
			if (t.player && Setting("turn.player_llm") < 0.5f && now - t.sent >= 4.0) Finish("PASSED", "the player did not speak in 4 s");
			else if (t.player && now - t.sent >= 20.0) Finish("EXPIRED", "no player line");
			else if (!t.player && t.phase == 0 && now - t.sent >= 20.0) Finish("EXPIRED", "no line from the holder in 20 s");
			else if (!t.player && t.phase == 1 && now - t.spokeAt >= 30.0) Finish(t.foreign ? "COMBINED" : "SPOKEN", "audio not seen");
		}
		const bool busy = Busy(now);
		const double silence = busy ? 0.0 : now - g_lastQuiet;

		// S452 (the user): tilt SkyrimNet's own speaker picker toward the rotation's choice, every tick
		{
			std::uint32_t next = 0;
			if (!g_tracks.empty() && Setting("turn.on") >= 0.5f && Setting("dt.on") >= 0.5f && Setting("turn.steer") >= 0.5f)
				if (const auto p = Pick(Seats(), false); p && !p->player) next = p->id;
			if (next != g_markLast) {
				auto* a = next ? RE::TESForm::LookupByID<RE::Actor>(next) : nullptr;
				SKSE::log::info("{} next speaker mark -> {}", kTag, a ? NameOf(a) : std::string("nobody"));
				g_markLast = next;
			}
			CardSetNext(next);
		}

		// S475: the closing turn's wait counts only time with the game running (a pause after the scene no longer uses it up)
		const bool held = Held(now);
		if (g_closing) {
			const double dt = std::max(0.0, now - g_closing->tick);
			g_closing->tick = now;
			if (!held) g_closing->waited += dt;
		}
		if (g_turn || Setting("turn.on") < 0.5f || Setting("dt.on") < 0.5f || held) return;   // S452: the master switch

		// D-DT56: the closing turn, once the last line has ended. S475: it waits for the line still playing when the scene ended
		// (the 20 s start when that audio ends), up to 60 s of running game time in all.
		if (g_closing) {
			if (!busy && !g_closing->quietSeen) {
				g_closing->quietSeen = true;
				g_closing->waited = std::min(g_closing->waited, 40.0);
				SKSE::log::info("{} closing turn: the last line has ended ({:.1f} s after the scene) -- S475", kTag, g_closing->waited);
			}
			if (g_closing->waited > 60.0) {
				SKSE::log::info("{} closing turn dropped: no silence within 60 s of running game time -- S475", kTag);
				g_closing.reset();
			} else if (!busy && silence >= 2.0) {
				const auto c = *g_closing;
				g_closing.reset();
				CardKeep(c.holder, now + 30.0);
				if (Usable(c.holder)) Send(now, c.holder, c.target, "closing", c.scene, false, true, silence);
			}
			return;
		}
		if (g_mHolding) return;   // S494m (D-DT145): MARAS's catch has the moment
		// S478 (D-DT73 / D-DT76): event turns and narrator turns, before the silence path
		if (static_cast<int>(Setting("turn.narrate")) == 2 && !g_tracks.empty()) EnsureNarrator();
		while (!g_events.empty()) {
			const auto e = g_events.front();
			const auto tr = g_tracks.find(e.scene);
			if (tr == g_tracks.end()) {
				g_events.pop_front();
				continue;
			}
			if (e.kind != "narration" && e.kind != "forcedcatch") {   // S494m: the forced catch is Dirty Talk's word in any scene
				const bool taken = !tr->second.sexlab && (g_ostimByUs || g_ostimPlayerMuted);
				if (Setting("turn.events") < 0.5f || !taken) {
					if (Setting("turn.events") >= 0.5f) SKSE::log::info("{} event turn {} scene {}: not taken (OStimNet not muted, its own comment stands) -- S478", kTag, e.kind, e.scene);
					g_events.pop_front();
					continue;
				}
			} else if (g_narrUuid.empty() || (tr->second.phase == 2 && tr->second.peakNarrated)) {
				if (now - e.at > 20.0) g_events.pop_front();
				else break;
				continue;
			}
			if (now < e.at) break;
			if (busy || silence < 1.0) {
				if (now - e.at > (e.kind == "forcedcatch" ? 50.0 : 20.0)) {   // S482: 20 s (was 10); S494m: the forced catch waits out MARAS's hold
					SKSE::log::info("{} event turn {}: dropped (no quiet in 20 s) -- S482", kTag, e.kind);
					g_events.pop_front();
					continue;
				}
				return;   // wait for quiet; the silence path waits with it
			}
			g_events.pop_front();
			if (e.kind == "narration") {
				SendNarration(now, e.scene, e.detail.c_str());
				return;
			}
			std::uint32_t holder = 0, target = 0;
			std::string cue;
			if (e.kind == "orgasm") {
				if (e.who != kPlayer && Usable(e.who) && IsHumanoid(Get(e.who))) {
					holder = e.who;
					for (const auto id : tr->second.actors)
						if (id != holder && (id == kPlayer || !target)) target = id;
					cue = std::format("{} comes.", NameOf(holder));
				} else if (const auto p = PickPart(e.scene, e.who)) {
					holder = p->id;
					target = e.who;
					cue = std::format("{} reacts to {} coming.", NameOf(holder), e.who == kPlayer ? NameOf(RE::PlayerCharacter::GetSingleton()) : NameOf(e.who));
				}
			} else if (e.kind == "forcedcatch") {   // S494m (D-DT152): the one who sees it
				if (Usable(e.who)) {
					holder = e.who;
					cue = e.detail;
					for (const auto& st : Seats())
						if (st.id == e.who) target = st.target;
					SKSE::log::info("{} forced catch: {} -- S494m", kTag, e.detail);
				}
			} else if (const auto p = PickPart(e.scene, 0)) {
				holder = p->id;
				target = p->target;
				const std::string you = target ? (target == kPlayer ? NameOf(RE::PlayerCharacter::GetSingleton()) : NameOf(target)) : std::string("the others");
				if (e.kind == "start") cue = std::format("{} reacts as it begins with {}.", NameOf(holder), you);
				else {
					const auto acts = ActsOf(e.scene);
					cue = acts.empty() ? std::format("{} reacts to the change of position.", NameOf(holder)) : std::format("{} reacts to the change: {}.", NameOf(holder), acts);
				}
			}
			if (!holder) {
				SKSE::log::info("{} event turn {}: nobody to react -- S478", kTag, e.kind);
				continue;
			}
			SKSE::log::info("{} event turn {} {}: sent -- S478", kTag, e.kind, NameOf(holder));
			++g_partTurns;
			Send(now, holder, target, "event:" + e.kind, e.scene, false, false, silence, cue);
			return;
		}
		// S478 (D-DT76): a narrator turn every Nth turn
		if (static_cast<int>(Setting("turn.narrate")) == 2 && !g_narrUuid.empty() && !g_tracks.empty() && !busy && silence >= thr * 0.5 &&
			g_sinceNarr >= std::clamp(static_cast<int>(Setting("turn.narrate_every")), 2, 12)) {
			const auto& [key, tr] = *g_tracks.begin();
			if (!(tr.phase == 2 && tr.peakNarrated)) {
				SendNarration(now, key, "every Nth turn");
				return;
			}
		}
		{   // S478 (D-DT75): the phase sets the pace
			double m = 1.0;
			if (Setting("turn.phases") >= 0.5f && !g_tracks.empty()) {
				m = g_peak ? kPhaseMult[2] : 1.5;
				for (const auto& [k, t] : g_tracks)
					if (!g_peak && t.phase == 1) m = 1.0;
			}
			thrEff = std::clamp(thr * m, 2.0, 90.0);
			// S482: leading, the slot is already Dirty Talk's: a short breath after the last line (2 s, by phase), not the silence wait
			if (Setting("turn.conductor") >= 0.5f) thrEff = std::clamp(2.0 * m, 1.2, 4.0);
		}
		if (g_tracks.empty() || busy || silence < thrEff) return;
		// S443 (replaces D-DT45): in a SexLab scene whose SNSL silence nudge runs, SNSL has the first say: Dirty Talk waits for
		// SNSL's threshold + 4 s (SNSL checks every 2 s), then gives the turn itself, to the scene's people as anywhere else.
		const bool sexlab = std::any_of(g_tracks.begin(), g_tracks.end(), [](const auto& t) { return t.second.sexlab; });
		const bool snslWait = sexlab && g_snslSilence > 0.0 && silence < g_snslSilence + 4.0 && Setting("turn.conductor") < 0.5f;   // S482: leading, no wait
		if (snslWait && sexlab && std::all_of(g_tracks.begin(), g_tracks.end(), [](const auto& t) { return t.second.sexlab; })) return;

		const auto seats = Seats();
		const auto pick = Pick(seats, snslWait);
		if (!pick) return;
		if (pick->onlooker) {
			++g_onlookerTurns;
			g_lastOnlooker = pick->id;
			g_sinceOnlooker = 0;
		} else {
			++g_partTurns;
		}
		if (pick->player) SKSE::log::info("{} rotation: the player's turn ({}; participant turns so far {}) -- S482", kTag,
			Setting("turn.player_llm") >= 0.5f ? "the LLM speaks for them" : "a pause for them", g_partTurns);
		const char* cls = pick->player ? "player" : !pick->onlooker ? "participant" : pick->rank == 3 ? "cuckolded" : pick->rank == 2 ? "enemy" :
		                  pick->rank == 1 ? "family" : "onlooker";
		Send(now, pick->player ? kPlayer : pick->id, pick->target, cls, pick->scene, pick->player, false, silence);
	}
	// S494 (spec 8.8.3): the approach's pacing asks whether a line is being written or played now
	bool TurnsAudioBusy(double a_now) { return Busy(a_now); }

	// S494j: a line of one of these speakers (or of no actor: the narrator) is being written or played now
	bool TurnsBusyFor(double a_now, std::uint32_t a_one, std::uint32_t a_two, std::string& a_who)
	{
		bool busy = false;
		for (const auto id : { a_one, a_two, std::uint32_t{ 0 } }) {
			auto it = g_bySpeaker.find(id);
			if (it == g_bySpeaker.end()) continue;
			auto& b = it->second;
			if (b.open > 0 && a_now - b.last > 30.0) b.open = 0;   // never reported AudioEnded
			if (b.open > 0 || a_now < b.pendUntil) {
				busy = true;
				a_who += std::format("{}{} ({})", a_who.empty() ? "" : ", ", id ? NameOf(id) : std::string("the narrator"), b.open > 0 ? "speaking" : "being written");
			}
		}
		return busy;
	}
	int TurnsLinesStartedFor(std::uint32_t a_one, std::uint32_t a_two)
	{
		int n = 0;
		for (const auto id : { a_one, a_two, std::uint32_t{ 0 } })
			if (auto it = g_bySpeaker.find(id); it != g_bySpeaker.end()) n += it->second.starts;
		return n;
	}

	// S494 (spec 8.8.1, D-DT121 / D-DT123): the approach's walk-over line, by the scene narrator. false = no narrator yet
	bool TurnsNarrate(const std::string& a_cue)
	{
		EnsureNarrator();
		if (g_narrUuid.empty()) return false;
		NarratorNote("Describe it in one or two present-tense sentences. No dialogue.");   // S543
		VmCall("SkyrimNetApi", "DirectNarrationByUUID", [](const Answer&) {}, RE::BSFixedString(a_cue), RE::BSFixedString(g_narrUuid), RE::BSFixedString(""));
		return true;
	}
}
