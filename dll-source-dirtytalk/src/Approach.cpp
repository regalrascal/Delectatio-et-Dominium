// DeD Dirty Talk - approaches (spec 8). Adults only (R0). Game thread unless noted. ASCII only.
// DT-6a (S484): poll -> score -> decision -> walk -> opener -> reply -> accepted (a scene) or refused (try again, up to the
// cap). Off by default (D-DT27).
// DT-6b (S485, spec 8.4): the physical methods. GS Poses and Baka register theirs by ModEvent
// (DeD_DT_ApproachMethodReg, "id|owner|use|sexes|flags|tag|name|label"; asked again by DeD_DT_ApproachMethodsAsk);
// Dirty Talk sends DeD_DT_ApproachMethod (sender the approacher, "ticket|owner|id|tag|target|forced|quiet") and hears
// DeD_DT_ApproachMethodDone ("ticket|result": done / won / escaped / scene_started / failed). DeD_DT_ApproachRelease
// (sender the approacher, the target's id) lets a held pose go. No module requires another (rule 13).
// use: opener / yes / forced / scene. sexes: F, M, m (a man only with appr.mengs). flags: x preferred (Explicit
// suggestion), d Dominant kink only, t the target poses (a player target only with appr.pcshow).
// S486 (the user's rulings, D-DT92..D-DT102): several approaches at once (appr.max, 1 by default, 3 at most); the pair is
// drawn from the top 3, lightly weighted by score; cooldowns between approaches, for the approacher and for the pair
// (real time, reset at a load; manual approaches skip them); "NPCs may approach you" Off / Ask first / On; who-with-whom
// pairing; the spoken re-prompt; the answer popup; manual approaches (the panel, the Director's DeD_DT_ApproachStart);
// the player approaching (popups); Baka's and GS Poses' own cues held back during approaches (appr.quiet) with
// approach lines instead; onlookers told of NPC-NPC approaches; Dirty Talk's own scene start through SkyrimNet-SexLab or
// OStimNet first.
// S490 (the user's test of [REV-259]): the pair is locked against other scene starts (SkyrimNet-SexLab's own
// skyrimnet_sexlab_scene_actor_lock, appr.lock) from the order until Dirty Talk's own start; with the player in it the
// approach is the conversation's focus (appr.focus: the talk going on is cut, others' queued follow-ups are dropped) and
// the LLM voices the player (appr.pcvoice when they approach, on by default; appr.pcvoiceto when approached, off by
// default, it voices what the popup picked); the popups are a Dirty Talk Magelight page (the game's message box only
// without Magelight); the timers stop while the game is paused; the busy refusal names the reason; the self-test hooks.
#include "PCH.h"
#include "Checks.h"
#include "Approach.h"
#include "Cues.h"
#include "Kinks.h"
#include "Module.h"
#include "Scene.h"
#include "Vm.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <deque>
#include <list>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <unordered_map>

#include <nlohmann/json.hpp>

#include "PublicAPI.h"
#include "DeDPairing.h"   // S544: who with whom
#include "DeDUI_API.h"

namespace DT
{
	using json = nlohmann::json;

	namespace
	{
		constexpr std::uint32_t kPlayer = 0x14;
		constexpr const char* kBusy = "DeD Dirty Talk approach";
		constexpr float  kArriveAt = 180.0f;   // S489: the required spot, about 2.5 m
		constexpr float  kDrift = 420.0f;      // S489: about 6 m
		constexpr double kWalkFor = 60.0;      // S489: then teleport. S494j (the user): the hard cap; a walk with no progress goes sooner
		constexpr double kStuckFor = 20.0;     // S494j (the user): no 150 units closed in 20 s of play time = stuck: the teleport
		constexpr float  kProgress = 150.0f;
		constexpr double kSettleCap = 30.0;    // S494j (the user): the walk-over's lines finish first (up to 2 lines, this long at most)

		enum class Stage { Idle, Asking, Deciding, Walking, Opener, Reply, Judging, Refused, Scene, Forced, Handoff, Popup, Confirm, Seduce };
		const char* StageName(Stage s)
		{
			switch (s) {
			case Stage::Idle: return "idle";
			case Stage::Asking: return "asking";
			case Stage::Deciding: return "deciding";
			case Stage::Walking: return "walking";
			case Stage::Opener: return "opener";
			case Stage::Reply: return "reply";
			case Stage::Judging: return "judging";
			case Stage::Refused: return "refused";
			case Stage::Scene: return "scene";
			case Stage::Forced: return "forced";
			case Stage::Handoff: return "handoff";
			case Stage::Popup: return "popup";
			case Stage::Confirm: return "confirm";
			case Stage::Seduce: return "seduction";
			}
			return "?";
		}

		struct Flight
		{
			Stage         stage = Stage::Idle;
			std::uint32_t from = 0, to = 0;
			double        since = 0.0;        // the stage's start
			int           attempt = 0;
			int           score = 0;
			std::string   opener, reply;
			bool          unclear = false;
			std::uint32_t ticket = 0;         // this flight's answers carry it
			bool          dead = false;       // ended; removed after the tick
			bool          started = false;    // the walk began (the cooldowns count it as an approach)
			bool          manual = false;     // S486: ordered by the user: no gate, no cooldowns
			bool          reprompted = false; // S486: the spoken "well?" was asked
			std::string   popup;              // S486: which popup is open
			std::vector<std::string> options; // S486: the popup's method ids, by button
			// S485 (DT-6b): the method in flight
			std::string   method, muse, mresult, tag;   // id, its use, its result, the scene hint
			std::string   tried;                        // opener ids used so far ("," separated)
			std::uint32_t mticket = 0;
			bool          mpending = false;
			double        msent = 0.0;
			bool          forced = false;               // the scene comes from a forced method
			bool          yesDone = false;              // the after-a-yes hug / kiss ran
			double        listenFrom = 0.0;             // the player's words count from here
			double        openerAt = 0.0;               // S506: the opener's words arrived (0 = not yet); the answer waits for the voice
			bool          openerHeard = false;          // S506: the opener's voice was seen playing
			// S489: the walk and the hold
			double        walkStart = 0.0;
			std::uint32_t walkSeq = 0;                  // the walk call in flight (older answers are dropped)
			int           walkFails = 0;
			bool          teleported = false;
			bool          arrived = false;              // the pair is together: the drift check is on
			// S494j: the walk's progress, and the wait for the walk-over's lines once there
			float         bestDist = 0.0f;
			double        progressAt = 0.0;
			bool          settling = false;
			double        settleFrom = 0.0;
			int           settleBase = 0;
			bool          settleBusy0 = false;
			std::vector<std::uint32_t> held;            // NPCs this flight holds with the hold package
			// S490
			std::vector<std::uint32_t> locked;          // actors this flight put the SexLab scene lock on
			double        lockAt = 0.0;                 // the lock was last put on (put on again every 5 s)
			bool          focus = false;                // the approach is the conversation's focus (appr.focus, the player in it)
			double        focusSeen = 0.0;              // other people's lines after this are dropped (0 = focus not begun)
			bool          pcAsked = false;              // the LLM was asked to answer for the approached player
			// S494 (spec 8.8): the approach as a scene of its own
			int           astage = -1;                  // 0 walk-over, 1 opener, 2 seduction, 3 decision, 4 foreplay, 5 refusal, 6 hand-off
			double        astageAt = 0.0;
			int           lines = 0;                    // lines in this stage (the approach's people and the onlookers near)
			bool          capped = false;               // the stage's line cap was reached
			double        heardTo = 0.0;                // lines up to here are counted
			double        lastHeard = 0.0;              // the last line of the approach
			int           nudges = 0;                   // silence nudges in this stage (the target, then an onlooker)
			double        holdFrom = 0.0;               // the next action waits for the line playing (cap 15 s)
			bool          refused = false;              // the approach ended on a no (the target stays cool, D-DT122)
			// seduction (D-DT119, D-DT124)
			int           pcLines = 0, tLines = 0;
			double        lastPc = 0.0, lastT = 0.0;
			double        tAnswered = 0.0, pcPrompted = 0.0;
			std::string   exchange;
			// S494c
			std::string   voice;                        // the action's line, said once the action is seen to start (F1)
			double        voiceAt = 0.0;
			std::uint32_t voiceTicket = 0;
			bool          consent = false;              // the player said yes (Baka's player-target exception, F1)
			bool          scenePicked = false;          // the scene-type popup was asked (F6)
			bool          direct = false;               // the player picked the scene of the type: start it directly
			std::string   tagFrom;                      // the method the scene type came from
			bool          forceIssue = false;           // S494e: the player forced the issue after the last no (a Baka struggle, its own ending)
			// S494g (AG-1, spec 8.9): the aggressive approach: closing in, the seize, the struggle decides
			bool          aggr = false;
			std::string   seizeId;                      // the seize method (Baka's forced set)
			std::string   mannerFrom, mannerTo;         // S543: the decision's words for how each goes about it (keys)
			std::string   why, ties;                    // S542: kept for the ordinary question after a no to force
			// S534: the one-time test order ("<target id>|own|<1 or 2>[|forced]"): Dirty Talk's own start on this framework
			int           ownFw = 0;                    // 0 no order, 1 SexLab, 2 OStim
			bool          ownForced = false;
			double        sceneSeen = 0.0;              // a scene took one of them while waiting; its type is still being read
		};

		std::list<Flight> g_flights;   // stable addresses
		Flight*           F = nullptr; // the flight being worked on

		struct Use
		{
			Flight* prev;
			explicit Use(Flight& f) : prev(F) { F = &f; }
			~Use() { F = prev; }
		};

		std::uint32_t g_ticketSeq = 0;
		std::uint32_t g_mseq = 0;
		bool          g_askPending = false;
		double        g_askAt = 0.0;

		struct Method { std::string id, owner, use, sexes, flags, tag, name, label; };
		std::mutex          g_mx;
		std::vector<Method> g_methods;   // upserted by (id, use); never cleared in a session (owners re-send at each load)

		double g_nextPoll = 0.0;
		double g_lastStart = -1e9, g_lastEnd = -1e9;   // S486 (D-DT93): the gap between approaches
		bool   g_noRouteLogged = false;
		std::unordered_map<std::uint64_t, double> g_pairUntil;    // (from, to) -> no new approach before (ProbeNow)
		std::unordered_map<std::uint32_t, double> g_fromUntil;    // approacher cooldown

		// lines heard (any thread writes)
		std::mutex g_lx;
		struct Line { double t = 0.0; std::string text; };
		std::unordered_map<std::uint32_t, Line> g_lines;

		// answers from SkyrimNet's thread pool, the VM, the owners and the message box, handed to the game thread
		std::mutex g_ax;
		struct Reply { std::uint32_t ticket = 0; std::string kind, answer, error; bool ok = false; std::string json; };
		std::deque<Reply> g_answers;
		void Post(Reply r)
		{
			std::lock_guard lk(g_ax);
			g_answers.push_back(std::move(r));
		}

		// manual starts from the Director's ModEvent (any thread)
		struct Order { std::uint32_t from = 0, to = 0; int ownFw = 0; bool ownForced = false; };   // S534: ownFw / ownForced = the test order
		std::deque<Order> g_starts;
		std::atomic<bool> g_testHeard{ false };   // S490: the self-test's ModEvent came back
		double            g_lastTick = 0.0;       // S490: a gap between ticks = the game was paused
		bool              g_pausedLogged = false; // S493e: one line per pause

		// S494: every line heard, for the approach's turn count (g_lx)
		struct Said { double t = 0.0; std::uint32_t who = 0; std::string text; std::uint32_t to = 0; };   // S542: to (0 = not named)
		std::deque<Said> g_said;
		// S494 (the user): NPCs follow GS Poses' and Baka's own filters (read from their StorageUtil keys)
		std::atomic<int> g_gsWho{ 1 };       // S544 GSAnim.Who: 0 anyone, 1 women, 2 men
		std::atomic<int> g_gsMen{ 0 };       // S544 GSAnim.MenPoses: 0 curated, 1 all poses
		std::atomic<int> g_bakaPair{ 1 };    // S544 SNBaka.Pair: a pairing number (DeDPairing.h), 1 women as targets
		std::atomic<int> g_bakaFw{ 0 };      // S534: Baka's Scene Framework (SNBaka.SexBackend): 0 Auto, 1 SexLab, 2 OStim
		double           g_nextFilter = 0.0;
		// S494 (8.8.5): the approach cards, the cool-off notes and the scene's "how it began" lines (any thread reads)
		std::mutex g_cx;
		std::unordered_map<std::uint32_t, std::string> g_acards;
		struct Timed { std::string text; double until = 0.0; std::uint32_t other = 0; };
		std::unordered_map<std::uint32_t, Timed> g_began, g_cool;
		double g_nextCards = 0.0;
		// S494g (AG-1): Baka's player-target policy (SNBaka.PlayerTargetPolicy: 0 off, 1 on, 2 ask) and who feels stronger (DeDService)
		std::atomic<int> g_bakaPolicy{ 0 };
		std::unordered_map<std::uint64_t, bool> g_stronger;   // g_cx
		// S542: DeDService's dominance score split up: without the trait, and in all (g_cx); its switch and "Stronger by" (DeD General)
		struct Might { float own = 0.0f, total = 0.0f; };
		std::unordered_map<std::uint32_t, Might> g_might;
		std::atomic<bool>  g_domOn{ true };
		std::atomic<float> g_domBy{ 10.0f };

		std::mt19937& Rng()
		{
			static std::mt19937 rng{ std::random_device{}() };
			return rng;
		}

		std::uint64_t PairKey(std::uint32_t a, std::uint32_t b) { return (static_cast<std::uint64_t>(a) << 32) | b; }
		RE::Actor* Get(std::uint32_t id) { return id ? RE::TESForm::LookupByID<RE::Actor>(id) : nullptr; }
		bool HasPlugin(const char* n)
		{
			auto* d = RE::TESDataHandler::GetSingleton();
			return d && (d->LookupLoadedModByName(n) || d->LookupLoadedLightModByName(n));
		}

		std::string LineText(const std::string& a_data)
		{
			try {
				const auto j = nlohmann::json::parse(a_data);
				if (j.is_object())
					for (const char* k : { "text", "content", "speech", "dialogue", "message", "line" })
						if (j.contains(k) && j[k].is_string()) return j[k].get<std::string>();
				if (j.is_string()) return j.get<std::string>();
			} catch (...) {
			}
			return a_data;
		}

		std::string Trim(std::string s)
		{
			const auto a = s.find_first_not_of(" \t\r\n\"");
			if (a == std::string::npos) return {};
			return s.substr(a, s.find_last_not_of(" \t\r\n\"") - a + 1);
		}

		std::string Lower(std::string s)
		{
			for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			return s;
		}

		bool InScene(std::uint32_t id)
		{
			for (const auto& s : Scenes())
				if (s.Has(id)) return true;
			bool sexlab = false;
			return InSceneFaction(id, sexlab);   // S534: the frameworks' own factions (the thread number comes a second or two later)
		}

		// S534: what is known about the scene an actor is in. unread = in one, but its type is not known yet
		struct SceneLook { bool in = false, unread = false, soft = false; std::string type; };
		SceneLook LookAt(std::uint32_t id)
		{
			for (const auto& s : Scenes())
				if (s.Has(id)) {
					if (s.sexlab) return { true, false, false, "sexual" };
					return { true, !s.typeKnown, s.typeKnown && !s.sex, !s.typeKnown ? "unread" : s.type.empty() ? "none" : s.type };
				}
			bool sexlab = false;
			if (!InSceneFaction(id, sexlab)) return {};
			return { true, !sexlab, false, sexlab ? "sexual" : "unread" };
		}

		// S534: one of the two is in a scene already (a hug and a dance too): logged by name; true = nothing may start
		bool SceneHas(std::uint32_t a_from, std::uint32_t a_to)
		{
			for (const auto id : { a_from, a_to })
				if (const auto l = LookAt(id); l.in) {
					SKSE::log::info("{} approach: {} is in a {} scene, not started -- S534", kTag, NameOf(id), l.type);
					return true;
				}
			return false;
		}

		bool InFlight(std::uint32_t id)
		{
			return std::any_of(g_flights.begin(), g_flights.end(), [&](const Flight& f) { return !f.dead && (f.from == id || f.to == id); });
		}

		bool PublicHere(RE::Actor* a)
		{
			if (auto* cell = a->GetParentCell(); cell && cell->IsExteriorCell()) return true;
			auto* loc = a->GetCurrentLocation();
			if (!loc) return false;
			for (const char* k : { "LocTypeInn", "LocTypeStore", "LocTypeTemple", "LocTypeCastle", "LocTypeGuild", "LocTypeJail" })
				if (loc->HasKeywordString(k)) return true;
			return false;
		}

		bool Menus()
		{
			auto* ui = RE::UI::GetSingleton();
			if (!ui) return true;
			if (ui->GameIsPaused()) return true;
			for (const char* m : { "Dialogue Menu", "BarterMenu", "ContainerMenu", "GiftMenu", "Crafting Menu", "Training Menu", "Sleep/Wait Menu", "MagelightFocus",
					 "PrismaUI_FocusMenu" })
				if (ui->IsMenuOpen(m)) return true;
			return false;
		}

		// D-DT33, S486 (D-DT101): the groups ticked; the player as the one approached by "NPCs may approach you"
		bool Ticked(RE::Actor* a, const char* a_side)
		{
			const std::string p = std::string("appr.") + a_side + ".";
			if (a->IsPlayerRef()) return std::string_view(a_side) == "to" ? Setting("appr.pc") >= 0.5f : false;
			const int s = PersonSex(a);   // S544; 2 = either
			if (!((s != 0 && Setting(p + "women") >= 0.5f) || (s != 1 && Setting(p + "men") >= 0.5f))) return false;
			return a->IsPlayerTeammate() ? Setting(p + "companions") >= 0.5f : Setting(p + "npcs") >= 0.5f;
		}

		// S486 (D-DT101): who with whom; S544: a pairing number (men and women each their own choice), as in every module
		bool PairOk(RE::Actor* a, RE::Actor* t)
		{
			return DeDPairing::Allowed(static_cast<int>(Setting("appr.pairing") + 0.5f), PersonSex(a), PersonSex(t));
		}

		// S536 (the user: Saadia and Sigrid "held by quests" in a quiet field, no name in the log): only a scene that is
		// playing holds an approach, and the log names the scene and its quest (once a minute per actor and scene).
		// S547 (the user: Sigrid "had no excuse to suddenly stop"; a follower mod's gesture scene took her at her opener): small
		// talk never holds or ends an approach. a_act: the running pair is taken out of it.
		bool InQuestScene(RE::Actor* a, bool a_act = false)
		{
			auto* sc = a->GetCurrentScene();
			if (!sc) return false;
			if (SmallTalk(a, "an approach", a_act) == 1) return false;
			const bool playing = sc->isPlaying && !sc->isShuttingDown;
			static std::mutex lk;
			static std::map<std::pair<std::uint32_t, std::uint32_t>, std::chrono::steady_clock::time_point> said;
			std::lock_guard g(lk);
			const auto now = std::chrono::steady_clock::now();
			auto& last = said[{ a->GetFormID(), sc->GetFormID() }];
			if (last.time_since_epoch().count() == 0 || now - last > std::chrono::seconds(60)) {
				last = now;
				auto* q = sc->parentQuest;
				const auto file = [](const RE::TESForm* f) { const auto* x = f ? f->GetFile(0) : nullptr; return std::string(x ? x->GetFilename() : "?"); };
				const auto str = [](const char* s) { return std::string(s && *s ? s : "-"); };
				SKSE::log::info("{} SCENE-HOLD {}: scene {:08X} '{}' ({}) of quest {:08X} '{}' \"{}\" ({}), playing {}, shutting down {}, phase {} -> {} -- S536", kTag,
					NameOf(a->GetFormID()), sc->GetFormID(), str(sc->GetFormEditorID()), file(sc), q ? q->GetFormID() : 0, q ? str(q->GetFormEditorID()) : "-",
					q ? str(q->GetName()) : "-", file(q), sc->isPlaying, sc->isShuttingDown, static_cast<std::int32_t>(sc->currentPhaseIndex),
					playing ? "an approach waits" : "not playing, ignored");
			}
			return playing;
		}

		// S490: why an actor cannot take part now ("" = free). a_busy: SkyrimNet's busy mark counts (an order skips it)
		std::string FreeWhy(RE::Actor* a, bool a_busy = true)
		{
			if (!a) return "gone";
			if (!a->Is3DLoaded()) return "not nearby";
			if (a->IsDead()) return "dead";
			if (a->IsChild()) return "a child";
			if (!IsHumanoid(a)) return "not a person";
			if (a->IsInCombat()) return "in combat";
			if (a->IsOnMount()) return "on a mount";
			if (InScene(a->GetFormID())) return "in a scene";
			// S517 (the user: Sigrid, downed, started an approach on the downed player in a party defeat): states where an
			// approach never fits
			if (auto d = DeDStateWhy(a->GetFormID()); !d.empty()) return d;
			if (auto* st = a->AsActorState()) {
				if (st->IsBleedingOut() || st->IsUnconscious()) return "bleeding out or unconscious";
				if (st->GetKnockState() != RE::KNOCK_STATE_ENUM::kNormal) return "knocked down";
				if (st->IsSwimming()) return "swimming";
				if (st->IsWeaponDrawn()) return "weapon drawn";
				switch (st->GetSitSleepState()) {
				case RE::SIT_SLEEP_STATE::kWantToSleep:
				case RE::SIT_SLEEP_STATE::kWaitingForSleepAnim:
				case RE::SIT_SLEEP_STATE::kIsSleeping:
				case RE::SIT_SLEEP_STATE::kWantToWake:
					return "asleep";
				default:
					break;
				}
			}
			if (a->IsInRagdollState() || a->IsInKillMove()) return "knocked down or in a kill move";
			if (a->IsInMidair()) return "in the air";
			if (InQuestScene(a)) return "in a quest scene";
			if (a_busy && PublicIsActorBusy && !a->IsPlayerRef() && PublicIsActorBusy(a->GetFormID())) return "marked busy in SkyrimNet";
			return {};
		}

		bool Free(RE::Actor* a) { return FreeWhy(a).empty(); }

		std::vector<const Tie*> TiesTo(const std::vector<Tie>& a_ties, RE::Actor* a_other)
		{
			std::vector<const Tie*> out;
			const auto base = a_other->GetActorBase() ? a_other->GetActorBase()->GetFormID() : 0;
			for (const auto& t : a_ties)
				if (!t.hidden && (t.otherRef == a_other->GetFormID() || (!t.otherRef && t.otherBase == base))) out.push_back(&t);
			return out;
		}

		bool HasKink(std::uint32_t a_actor, const char* a_key)
		{
			const int k = KinkFromKey(a_key);
			const auto v = KinkStore::Of(a_actor);
			return std::any_of(v.begin(), v.end(), [&](const KinkEntry& e) { return e.kink == k; });
		}

		std::string KinkText(std::uint32_t a_actor)
		{
			std::string s;
			for (const auto& e : KinkStore::Of(a_actor))
				if (!KinkAt(e.kink).gone && (KinkAt(e.kink).group == 0 || std::string_view(KinkAt(e.kink).key) == "dominant" ||
											std::string_view(KinkAt(e.kink).key) == "submissive"))   // S494k: kinks (and Dominant / Submissive as before)
					s += (s.empty() ? "" : ", ") + std::string(KinkAt(e.kink).name);
			return s;
		}

		// ---- S485 (DT-6b): the methods ----
		std::vector<std::string> Split(const std::string& s, char c)
		{
			std::vector<std::string> out;
			std::size_t a = 0;
			for (;;) {
				const auto b = s.find(c, a);
				out.push_back(Trim(s.substr(a, b == std::string::npos ? std::string::npos : b - a)));
				if (b == std::string::npos) break;
				a = b + 1;
			}
			return out;
		}

		void Send(const char* a_event, const std::string& a_str, float a_num, RE::TESForm* a_sender)
		{
			auto* src = SKSE::GetModCallbackEventSource();
			if (!src) return;
			SKSE::ModCallbackEvent ev{ a_event, RE::BSFixedString(a_str.c_str()), a_num, a_sender };
			src->SendEvent(&ev);
		}

		std::string IdText(std::uint32_t a_id) { return std::to_string(static_cast<std::int32_t>(a_id)); }   // Papyrus reads a signed Int

		void Release()   // a pose the owner holds for this flight lets go
		{
			if (F->from && F->method.size()) Send("DeD_DT_ApproachRelease", IdText(F->to), 0.0f, Get(F->from));
		}

		bool MethodOn(const Method& m) { return Setting("appr.moff." + m.id) < 0.5f; }

		std::vector<Method> Eligible(const char* a_use, RE::Actor* a, RE::Actor* t, bool a_seize = false)
		{
			std::vector<Method> out;
			if (!a || !t) return out;
			if (std::string_view(a_use) == "forced" && !a_seize && Setting("appr.forced") < 0.5f) return out;
			const bool opener = std::string_view(a_use) == "opener";
			const bool player = a->IsPlayerRef();
			const int gsWho = g_gsWho.load(), gsMen = g_gsMen.load(), baka = g_bakaPair.load();   // S544
			const int as = player ? 0 : PersonSex(a), ts = player ? 0 : PersonSex(t);
			std::lock_guard lk(g_mx);
			for (const auto& m : g_methods) {
				if (m.use != a_use || !MethodOn(m)) continue;
				if (m.flags.find('t') != std::string::npos && t->IsPlayerRef() && Setting("appr.pcshow") < 0.5f) continue;
				if (m.flags.find('f') != std::string::npos && !IsFemale(t)) continue;   // S494c (the user, F1): breasts and the like need a woman's body
				if (opener && m.owner == "baka" && m.id == "Struggle") continue;   // S494g (D-DT137): a seize belongs to the aggressive approach
				if (opener && player && Setting("appr.pcall") < 0.5f &&   // S494g (D-DT140): the player's openers of their own sex, as NPCs'
					!(IsFemale(a) ? m.sexes.find('F') != std::string::npos : m.sexes.find_first_of("Mm") != std::string::npos))
					continue;
				// S494 (the user): the player approaching has every method; NPCs follow GS Poses' and Baka's own filters
				if (!player) {
					bool ok = true;
					if (m.owner == "gs-poses") {   // the one who poses: the target for 't' methods, else the approacher
						const int poser = m.flags.find('t') != std::string::npos ? ts : as;
						ok = DeDPairing::WhoAllowed(gsWho, poser) && (poser != 0 || gsMen == 1 || m.sexes.find_first_of("Mm") != std::string::npos);
					} else if (m.owner == "baka") {
						ok = DeDPairing::Allowed(baka, as, ts);
					} else {
						ok = IsFemale(a) ? m.sexes.find('F') != std::string::npos : m.sexes.find_first_of("Mm") != std::string::npos;
					}
					if (!ok) continue;
					if (m.flags.find('d') != std::string::npos && !HasKink(a->GetFormID(), "dominant")) continue;
				}
				out.push_back(m);
			}
			std::stable_sort(out.begin(), out.end(), [](const Method& x, const Method& y) { return (x.flags.find('x') != std::string::npos) > (y.flags.find('x') != std::string::npos); });
			return out;
		}

		std::optional<Method> Find(const std::string& a_id, const char* a_use)
		{
			std::lock_guard lk(g_mx);
			for (const auto& m : g_methods)
				if (m.use == a_use && Lower(m.id) == Lower(a_id)) return m;
			return std::nullopt;
		}

		// ---- S494g (AG-1, spec 8.9): the aggressive approach's helpers ----
		bool IsSeize(const std::string& id)
		{
			for (const char* s : { "Struggle", "ChokeHug", "BackHugMolest", "ForcedKiss", "DrugFood" })
				if (id == s) return true;
			return false;
		}

		bool MealPlace(RE::Actor* a)   // D-DT135: a meal or a drink to hand: an inn, a jarl's hall, a home
		{
			auto* cell = a ? a->GetParentCell() : nullptr;
			if (!cell || cell->IsExteriorCell()) return false;
			auto* loc = a->GetCurrentLocation();
			if (!loc) return false;
			for (const char* k : { "LocTypeInn", "LocTypeCastle", "LocTypeHouse", "LocTypeDwelling", "LocTypePlayerHouse" })
				if (loc->HasKeywordString(k)) return true;
			return false;
		}

		// the seize methods: all of them for the player; for NPCs the drugged meal only where food is to hand
		std::vector<Method> Seizes(RE::Actor* a, RE::Actor* t)
		{
			std::vector<Method> out;
			for (const auto& m : Eligible("forced", a, t, true))
				if (IsSeize(m.id) && (m.id != "DrugFood" || (a && a->IsPlayerRef()) || MealPlace(a))) out.push_back(m);
			return out;
		}

		// S542 (the user): who is never taken by force by an NPC: a setting per tie, all on by default. Either one's tie counts;
		// exes are no partners
		std::string TieForbids(RE::Actor* a, RE::Actor* t)
		{
			const auto look = [](const std::vector<Tie>& a_ties, RE::Actor* a_other) -> std::string {
				for (const auto* x : TiesTo(a_ties, a_other)) {
					if (x->role == Role::Friend && Setting("aggr.tie.friend") >= 0.5f) return "friends";
					if (x->role == Role::Ally && Setting("aggr.tie.ally") >= 0.5f) return "allies";
					if (IsPartner(x->role) && Setting("aggr.tie.partner") >= 0.5f) return "partners";
					if (CategoryOf(x->role) == Category::Family && Setting("aggr.tie.family") >= 0.5f) return "family";
				}
				return {};
			};
			if (auto w = look(TiesOf(a), t); !w.empty()) return w;
			return look(TiesOf(t), a);
		}

		// S542 (the user): never out of a conversation: a line between the two in the last 2 minutes, or a line of the player's to
		// nobody named in the last 20 s (the one it was meant for may still be thinking of an answer)
		bool TalkingWithPlayer(std::uint32_t a_npc)
		{
			const double now = ProbeNow();
			std::lock_guard lk(g_lx);
			return std::any_of(g_said.begin(), g_said.end(), [&](const Said& x) {
				const double ago = now - x.t;
				if (x.who == kPlayer) return (x.to == a_npc && ago <= 120.0) || (x.to == 0 && ago <= 20.0);
				return x.who == a_npc && x.to == kPlayer && ago <= 120.0;
			});
		}

		// S542: what the two said to each other lately, for the force question
		std::string LatelySaid(std::uint32_t a, std::uint32_t t)
		{
			std::vector<Said> got;
			{
				std::lock_guard lk(g_lx);
				for (const auto& x : g_said)
					if (!x.text.empty() && ((x.who == a && (x.to == t || x.to == 0)) || (x.who == t && (x.to == a || x.to == 0)))) got.push_back(x);
			}
			std::string s;
			for (std::size_t i = got.size() > 8 ? got.size() - 8 : 0; i < got.size(); ++i)
				s += std::format("{}{}: {}", s.empty() ? "" : "\n", NameOf(got[i].who), got[i].text);
			return s;
		}

		RE::Actor* GuardNear(RE::Actor* a, float r)
		{
			if (auto* pl = RE::ProcessLists::GetSingleton(); pl && a)
				for (auto& h : pl->highActorHandles) {
					auto o = h.get();
					if (o && !o->IsDead() && o->IsGuard() && o->GetPosition().GetDistance(a->GetPosition()) <= r) return o.get();
				}
			return nullptr;
		}

		bool AggrPlaceOk(RE::Actor* a)   // D-DT134: never in public / no guard near / anywhere
		{
			switch (static_cast<int>(Setting("aggr.public"))) {
			case 0: return !PublicHere(a);
			case 1: return GuardNear(a, 2500.0f) == nullptr;
			default: return true;
			}
		}

		// S494k (the user): who an NPC approaches follows the approacher's orientation (the Sexual behavior tab: yours, SeverActions',
		// SexLab's, else straight); an asexual or celibate NPC starts none. The target's orientation is never a barrier (the reply reads it)
		bool OrientOk(RE::Actor* a, RE::Actor* t)
		{
			if (Setting("appr.samesex") < 0.5f) return true;   // anything goes
			OrientationAskSexLab(a);   // cached for the next poll
			const int o = OrientationOf(a->GetFormID());
			if (o == kAsexual || HasKink(a->GetFormID(), "celibate")) return false;
			const bool same = IsFemale(a) == IsFemale(t);
			return o == kBi || (same ? o == kGay : o == kStraight);
		}

		// S494k (the user, D: the kinks did not show): the target's kinks that bear on being taken, for the lines in the moment
		std::string TargetKinkHint(std::uint32_t a_to, bool a_force)
		{
			std::string h;
			if (a_force && HasKink(a_to, "cnc")) h += " You have a taste for consensual non-consent: you fight it, but part of you is thrilled.";
			if (HasKink(a_to, "submissive")) h += " You are submissive by nature: part of you wants to give in.";
			return h;
		}

		// S542: DomDescribe's text ("70 (trait 35, rank 0, level 5.0, combat 3.0, gender 0, extra 3.0)") read into a score without
		// the trait and the total; asked each time, the answer is there from the next poll on
		std::optional<Might> MightOf(RE::Actor* a)
		{
			const auto id = a->GetFormID();
			VmCall("DeDService", "DomDescribe", [id](const Answer& r) {
				if (r.text.find("(trait ") == std::string::npos) return;
				Might m;
				m.total = std::strtof(r.text.c_str(), nullptr);
				for (const char* k : { "rank ", "level ", "combat ", "gender ", "extra " })
					if (const auto p = r.text.find(k); p != std::string::npos) m.own += std::strtof(r.text.c_str() + p + std::string_view(k).size(), nullptr);
				std::lock_guard lk(g_cx);
				g_might[id] = m;
			}, a);
			std::lock_guard lk(g_cx);
			const auto it = g_might.find(id);
			return it == g_might.end() ? std::nullopt : std::optional<Might>(it->second);
		}

		// D-DT130; S542 (the user): the Dominant kink alone is not enough: such an NPC must be ahead by "Stronger by" with the
		// trait's own points left out. With the dominance score switched off the kink lets the question be asked; the AI judges
		bool Stronger(RE::Actor* a, RE::Actor* t)
		{
			if (HasKink(a->GetFormID(), "dominant")) {
				if (!g_domOn.load()) return true;
				const auto ma = MightOf(a), mt = MightOf(t);
				return ma && mt && ma->own - mt->total >= g_domBy.load();
			}
			const auto key = (static_cast<std::uint64_t>(a->GetFormID()) << 32) | t->GetFormID();
			VmCall("DeDService", "DomFeelsStronger", [key](const Answer& r) {
				std::lock_guard lk(g_cx);
				g_stronger[key] = r.truthy;
			}, a, t);
			std::lock_guard lk(g_cx);
			const auto it = g_stronger.find(key);
			return it != g_stronger.end() && it->second;
		}

		// S490 (the user): the LLM voices the player in an approach: appr.pcvoice when the player approaches (on by default),
		// appr.pcvoiceto when the player is approached (off by default). The cue goes in as a short-lived event, then
		// SkyrimNet writes the player's line.
		bool PlayerVoiced()
		{
			if (!F) return false;
			if (F->from == kPlayer) return Setting("appr.pcvoice") >= 0.5f;
			if (F->to == kPlayer) return Setting("appr.pcvoiceto") >= 0.5f;
			return false;
		}

		void SayPlayer(std::uint32_t a_to, const std::string& a_cue)
		{
			if (!PlayerVoiced()) return;   // the player speaks for themself
			static std::uint32_t seq = 0;
			const std::string id = std::format("ded_dt_approach_pc_{}", ++seq);
			VmCall("SkyrimNetApi", "RegisterShortLivedEvent", [](const Answer&) { VmCall("SkyrimNetApi", "TriggerPlayerDialogue", [](const Answer&) {}); },
				RE::BSFixedString(id), RE::BSFixedString("ded_dt_approach"), RE::BSFixedString(a_cue), RE::BSFixedString(""), static_cast<std::int32_t>(30000), Get(kPlayer),
				Get(a_to));
			SKSE::log::info("{} approach: the LLM voices the player toward {} -- S490", kTag, NameOf(a_to));
		}

		// S543: a_cue is stored and replayed by SkyrimNet: what happened, as a story fact. a_note is for the speaker's card only
		void Say(std::uint32_t a_from, std::uint32_t a_to, const std::string& a_cue, const std::string& a_note = {})
		{
			CueNote(a_from, "What you say now is short, in your own words and voice." + a_note);
			if (a_from == kPlayer) return SayPlayer(a_to, a_cue);   // S490: only with the setting; else the player speaks for themself
			VmCall("SkyrimNetApi", "DirectNarration", [](const Answer&) {}, RE::BSFixedString(a_cue), Get(a_from), Get(a_to));
		}

		// ---- S489: the hold (the Daedric modes' pattern: DoNothing at priority 100, then EvaluatePackage) ----
		constexpr const char* kHeldList = "DeD.DT.Held";   // StorageUtil form list on None: saved, so a load can release
		RE::TESPackage* HoldPackage()
		{
			static RE::TESPackage* pkg = nullptr;
			static bool looked = false;
			if (!looked) {
				looked = true;
				auto* d = RE::TESDataHandler::GetSingleton();
				pkg = d ? d->LookupForm<RE::TESPackage>(0x807, "DeD_Framework.esp") : nullptr;
				if (!pkg) SKSE::log::warn("{} approach hold: no hold package (DeD_Framework.esp 0x807); NPCs are not held -- S489", kTag);
			}
			return pkg;
		}

		void Evaluate(std::uint32_t a_id)
		{
			if (auto* a = Get(a_id)) a->EvaluatePackage();
		}

		void Hold(std::uint32_t a_id)
		{
			if (!a_id || a_id == kPlayer) return;   // the player is never held (the user, S489)
			if (std::find(F->held.begin(), F->held.end(), a_id) != F->held.end()) return;
			auto* a = Get(a_id);
			auto* pkg = HoldPackage();
			if (!a || !pkg) return;
			F->held.push_back(a_id);
			VmCall("ActorUtil", "AddPackageOverride", [a_id](const Answer&) { Evaluate(a_id); }, a, pkg, static_cast<std::int32_t>(100), static_cast<std::int32_t>(1));
			VmCall("StorageUtil", "FormListAdd", [](const Answer&) {}, static_cast<RE::TESForm*>(nullptr), RE::BSFixedString(kHeldList), static_cast<RE::TESForm*>(a), false);
			SKSE::log::info("{} approach hold ON: {} -- S489", kTag, NameOf(a_id));
		}

		void Unhold(std::uint32_t a_id)
		{
			auto* a = Get(a_id);
			auto* pkg = HoldPackage();
			if (!a || !pkg) return;
			VmCall("ActorUtil", "RemovePackageOverride", [a_id](const Answer&) { Evaluate(a_id); }, a, pkg);
			VmCall("StorageUtil", "FormListRemove", [](const Answer&) {}, static_cast<RE::TESForm*>(nullptr), RE::BSFixedString(kHeldList), static_cast<RE::TESForm*>(a), true);
			SKSE::log::info("{} approach hold OFF: {} -- S489", kTag, NameOf(a_id));
		}

		void UnholdAll()
		{
			for (const auto id : F->held) Unhold(id);
			F->held.clear();
			for (const auto id : { F->from, F->to })   // the faces go back to their own business
				if (auto* a = Get(id); a && id != kPlayer) VmCallForm(a, "Actor", "ClearLookAt", [](const Answer&) {});
		}

		// ---- S490: the SexLab scene lock (SkyrimNet-SexLab's own eligibility key): neither of the pair starts another scene ----
		constexpr const char* kLockKey = "skyrimnet_sexlab_scene_actor_lock";
		constexpr const char* kLockedList = "DeD.DT.Locked";   // StorageUtil form list on None: saved, so a load can release

		void Lock(double now)
		{
			if (Setting("appr.lock") < 0.5f) return;
			F->lockAt = now;
			for (const auto id : { F->from, F->to }) {
				auto* a = Get(id);
				if (!a) continue;
				// put on again every 5 s: Baka's own 15 s SexLab start hold may take the key off when it ends
				VmCall("StorageUtil", "SetIntValue", [](const Answer&) {}, static_cast<RE::TESForm*>(a), RE::BSFixedString(kLockKey), static_cast<std::int32_t>(1));
				if (std::find(F->locked.begin(), F->locked.end(), id) != F->locked.end()) continue;
				F->locked.push_back(id);
				VmCall("StorageUtil", "FormListAdd", [](const Answer&) {}, static_cast<RE::TESForm*>(nullptr), RE::BSFixedString(kLockedList), static_cast<RE::TESForm*>(a), false);
				SKSE::log::info("{} approach scene lock ON: {} (no other scene starts until the approach's own) -- S490", kTag, NameOf(id));
			}
		}

		void UnlockOne(std::uint32_t a_id)
		{
			auto* a = Get(a_id);
			if (!a) return;
			VmCall("StorageUtil", "UnsetIntValue", [](const Answer&) {}, static_cast<RE::TESForm*>(a), RE::BSFixedString(kLockKey));
			VmCall("StorageUtil", "FormListRemove", [](const Answer&) {}, static_cast<RE::TESForm*>(nullptr), RE::BSFixedString(kLockedList), static_cast<RE::TESForm*>(a), true);
		}

		void Unlock(const char* a_why)
		{
			for (const auto id : F->locked) {
				UnlockOne(id);
				SKSE::log::info("{} approach scene lock OFF: {} ({}) -- S490", kTag, NameOf(id), a_why);
			}
			F->locked.clear();
		}

		void Face(std::uint32_t a_who, std::uint32_t a_at)
		{
			auto* a = Get(a_who);
			auto* t = Get(a_at);
			if (a && t && a_who != kPlayer) VmCallForm(a, "Actor", "SetLookAt", [](const Answer&) {}, static_cast<RE::TESObjectREFR*>(t), false);
		}

		// ---- S494 (spec 8.8): stages, turns and pacing ----
		constexpr float kNear = 1050.0f;   // about 15 m: the onlookers of an approach (the scene's range)
		constexpr int   kStageCap = 3;     // lines a stage (D-DT115), not in the seduction
		constexpr const char* kAName[] = { "walk-over", "opener", "seduction", "decision", "foreplay", "refusal", "hand-off" };

		bool NearPair(std::uint32_t a_id)
		{
			auto* o = Get(a_id);
			auto* t = Get(F->to);
			auto* a = Get(F->from);
			if (!o || !t || !a) return false;
			return o->GetPosition().GetDistance(t->GetPosition()) <= kNear || o->GetPosition().GetDistance(a->GetPosition()) <= kNear;
		}

		void StageEvent(const std::string& a_cue)
		{
			if (Setting("appr.onlookers") < 0.5f && F->from != kPlayer && F->to != kPlayer) return;
			VmCall("SkyrimNetApi", "RegisterEvent", [](const Answer&) {}, RE::BSFixedString("ded_dt_approach"), RE::BSFixedString(a_cue), Get(F->from), Get(F->to));
		}

		void AStage(int a_stage, double now)
		{
			if (F->astage == a_stage && a_stage != 1) return;
			F->astage = a_stage;
			F->astageAt = now;
			F->lines = 0;
			F->capped = false;
			F->nudges = 0;
			F->holdFrom = 0.0;
			F->lastHeard = now;
			F->heardTo = std::max(F->heardTo, now);
			SKSE::log::info("{} approach stage A{} {}: {} -> {} -- S494", kTag, a_stage, kAName[a_stage], NameOf(F->from), NameOf(F->to));
		}

		// a line is being written or played: the next action waits for it, up to 15 s (8.8.3)
		bool HoldForLine(double now)
		{
			if (!TurnsAudioBusy(now)) {
				F->holdFrom = 0.0;
				return false;
			}
			if (F->holdFrom <= 0.0) F->holdFrom = now;
			if (now - F->holdFrom < 15.0) return true;
			SKSE::log::info("{} approach: the line still plays after 15 s; the next action goes ahead -- S494", kTag);
			F->holdFrom = 0.0;
			return false;
		}

		// an onlooker with a stake in the pair (a tie to either of them), for a turn (D-DT88: no stake, no guaranteed turn)
		RE::Actor* StakeOnlooker()
		{
			auto* a = Get(F->from);
			auto* t = Get(F->to);
			if (!a || !t) return nullptr;
			if (auto* pl = RE::ProcessLists::GetSingleton())
				for (auto& h : pl->highActorHandles) {
					auto o = h.get();
					if (!o || o.get() == a || o.get() == t || o->IsDead() || o->IsChild() || !IsHumanoid(o.get()) || InScene(o->GetFormID()) || InFlight(o->GetFormID())) continue;
					if (!NearPair(o->GetFormID())) continue;
					const auto ties = TiesOf(o.get());
					if (!TiesTo(ties, a).empty() || !TiesTo(ties, t).empty()) return o.get();
				}
			return nullptr;
		}

		void RunMethod(const Method& m, double now)
		{
			Release();
			F->method = m.id;
			F->muse = m.use;
			F->mresult.clear();
			F->mticket = ++g_mseq;
			F->mpending = true;
			F->msent = now;
			const bool quiet = Setting("appr.quiet") >= 0.5f;
			const bool consent = F->to == kPlayer && F->consent && (m.use == "yes" || F->aggr);   // S494c (F1); S494g: the player let the seize happen
			// S494k: field 9 only for a seize (a scene after one was flagged too); field 10: the target's CNC / Submissive (no tears, D3)
			const bool kinky = (F->aggr || F->forced || m.use == "forced") && (HasKink(F->to, "cnc") || HasKink(F->to, "submissive"));
			const std::string str = std::format("{}|{}|{}|{}|{}|{}|{}|{}|{}|{}", F->mticket, m.owner, m.id, F->tag.empty() ? std::string("-") : F->tag, IdText(F->to), F->forced ? 1 : 0,
				quiet ? 1 : 0, consent ? 1 : 0, F->aggr && IsSeize(m.id) ? 1 : 0, kinky ? 1 : 0);
			Send("DeD_DT_ApproachMethod", str, static_cast<float>(F->mticket), Get(F->from));
			SKSE::log::info("{} approach method {} ({}, {}) {} -> {} tag='{}' forced={} quiet={} sent -- S486", kTag, m.id, m.owner, m.use, NameOf(F->from), NameOf(F->to),
				F->tag, F->forced, quiet);
			// S486 (D-DT99): with the owners' own cues held back, the approach says what happens, in the pair's voices
			if (quiet && (m.use == "yes" || m.use == "forced") && !m.label.empty()) {   // S494c (F1): said once the action is seen to start
				F->voice = F->aggr ?   // S494g (8.9.3 G1): a threat, an order or a taunt (draft)
					std::format("{} {}, with a threat on their lips.", NameOf(F->from), m.label) :
					std::format("{} {}, with words to match{}.", NameOf(F->from), m.label, MannerClause(MannerFor::Approach, F->mannerFrom, F->from));   // S543
				F->voiceAt = now + 2.0;
				F->voiceTicket = F->mticket;
			}
		}

		void Register(const std::string& a_str)
		{
			const auto f = Split(a_str, '|');
			if (f.size() < 8 || f[0].empty() || f[2].empty()) {
				SKSE::log::info("{} approach method registration refused (want 8 fields): '{}' -- S485", kTag, a_str);
				return;
			}
			Method m{ f[0], f[1], Lower(f[2]), f[3], f[4], Lower(f[5]), f[6], f[7] };
			std::lock_guard lk(g_mx);
			for (auto& x : g_methods)
				if (x.id == m.id && x.use == m.use) {
					x = m;
					return;
				}
			g_methods.push_back(m);
			SKSE::log::info("{} approach method registered: {} ({}, {}, sexes {}, flags '{}', tag '{}') -- S485", kTag, m.id, m.owner, m.use, m.sexes, m.flags, m.tag);
		}

		struct MethodSink : RE::BSTEventSink<SKSE::ModCallbackEvent>
		{
			RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent* a_event, RE::BSTEventSource<SKSE::ModCallbackEvent>*) override
			{
				if (!a_event) return RE::BSEventNotifyControl::kContinue;
				const std::string str = a_event->strArg.c_str() ? a_event->strArg.c_str() : "";
				if (a_event->eventName == "DeD_DT_ApproachMethodReg") {
					Register(str);
				} else if (a_event->eventName == "DeD_DT_ApproachMethodDone") {
					const auto f = Split(str, '|');
					if (f.size() >= 2) Post({ 0, "method", Lower(f[1]), f[0], true, {} });   // error = the method ticket
				} else if (a_event->eventName == "DeD_DT_ApproachStart" && str == "selftest") {   // S490: the self-test's own event
					g_testHeard = true;
					SKSE::log::info("{} self-test: DeD_DT_ApproachStart heard -- S490", kTag);
				} else if (a_event->eventName == "DeD_DT_ApproachStart") {   // S486 (D-DT96): the Director; sender the approacher, str the target
					auto* s = a_event->sender ? a_event->sender->As<RE::Actor>() : nullptr;
					std::int32_t t = 0;
					try {
						t = std::stoi(str);
					} catch (...) {
					}
					Order o{ s ? s->GetFormID() : 0, static_cast<std::uint32_t>(t) };
					if (const auto f = Split(str, '|'); f.size() >= 2 && Lower(Trim(f[1])) == "own") {   // S534: the test order
						const auto fw = f.size() >= 3 ? Trim(f[2]) : std::string{};
						o.ownFw = fw == "1" ? 1 : fw == "2" ? 2 : 0;
						o.ownForced = f.size() >= 4 && Lower(Trim(f[3])) == "forced";
						if (!o.ownFw) {
							SKSE::log::info("{} approach test order not understood: '{}' -- S534", kTag, str);
							t = 0;
						}
					}
					if (s && t) {
						std::lock_guard lk(g_ax);
						g_starts.push_back(o);
					}
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		} g_methodSink;

		// ---- S486 (D-DT98 / D-DT102): the game's message box (S490: only when the Magelight page is not there) ----
		struct BoxAnswer : RE::IMessageBoxCallback
		{
			std::uint32_t ticket;
			std::string   what;
			BoxAnswer(std::uint32_t a_ticket, std::string a_what) : ticket(a_ticket), what(std::move(a_what)) {}
			void Run(std::uint8_t a_button) override { Post({ ticket, "popup", what, std::to_string(a_button), true, {} }); }
		};

		void GameBox(std::uint32_t ticket, const std::string& a_what, const std::string& a_body, const std::vector<std::string>& a_buttons)
		{
			auto* tasks = SKSE::GetTaskInterface();
			if (!tasks) return;
			tasks->AddUITask([ticket, a_what, a_body, a_buttons]() {
				auto* fm = RE::MessageDataFactoryManager::GetSingleton();
				auto* is = RE::InterfaceStrings::GetSingleton();
				const auto* cr = fm && is ? fm->GetCreator<RE::MessageBoxData>(is->messageBoxData) : nullptr;
				auto* mb = cr ? cr->Create() : nullptr;
				if (!mb) {
					Post({ ticket, "popup", a_what, "255", true, {} });
					return;
				}
				mb->callback = RE::BSTSmartPointer<RE::IMessageBoxCallback>(new BoxAnswer(ticket, a_what));
				mb->bodyText = a_body.c_str();
				for (const auto& b : a_buttons) mb->buttonText.push_back(b.c_str());
				RE::MessageBoxMenu::QueueMessage(mb);
			});
			SKSE::log::info("{} approach popup '{}' shown as the game's message box ({} buttons) -- S486", kTag, a_what, a_buttons.size());
		}

		// ---- S490 (the user): the popups are the Dirty Talk Magelight page views/dirtytalk/choice ----
		constexpr const char* kUiModule = "dirtytalk";
		constexpr const char* kChoiceView = "choice";

		const DeDUI::Api2* UI()
		{
			static const DeDUI::Api2* ui = nullptr;
			if (!ui) ui = DeDUI::RequestApi2();
			return ui;
		}

		struct BoxOpen
		{
			std::uint32_t            ticket = 0;
			std::string              what, body;
			std::vector<std::string> buttons;
			int                      cancel = -1;   // the button Escape picks (-1 = none: the popup counts as not shown)
			bool                     page = false;  // the page is open now
		};
		BoxOpen g_box;          // game thread
		int     g_testPick = -9;   // the self-test's popup answer

		void Picked(int b, const char* a_how)
		{
			g_box.page = false;
			if (b < 0) b = g_box.cancel;
			SKSE::log::info("{} approach popup page '{}' -> button {} ({}) -- S490", kTag, g_box.what, b, a_how);
			if (g_box.what == "selftest") {
				g_testPick = b < 0 ? -1 : b;
				return;
			}
			Post({ g_box.ticket, "popup", g_box.what, std::to_string(b < 0 ? 255 : b), true, {} });
		}

		void OnChoicePick(const char*, const char* a_view, const char*, const char* a_payload, void*)
		{
			if (!a_view || std::string_view(a_view) != kChoiceView || !g_box.page) return;
			int b = -1;
			try {
				b = std::stoi(a_payload ? a_payload : "-1");
			} catch (...) {
			}
			if (auto* ui = UI()) ui->CloseView(kUiModule, kChoiceView);
			Picked(b, "picked");
		}

		void OnChoiceClosed(const char*, const char* a_view, DeDUI::CloseReason a_reason, void*)
		{
			if (!a_view || std::string_view(a_view) != kChoiceView || !g_box.page) return;
			if (a_reason == DeDUI::CloseReason::Escape) return Picked(-1, "Escape");
			g_box.page = false;
			SKSE::log::warn("{} approach popup page '{}' closed (reason {}); the game's message box instead -- S490", kTag, g_box.what, static_cast<int>(a_reason));
			if (g_box.what == "selftest") {
				g_testPick = -2;
				return;
			}
			GameBox(g_box.ticket, g_box.what, g_box.body, g_box.buttons);
		}

		// the page when Magelight and dirtytalk.json are there; false = not shown
		bool Page(std::uint32_t a_ticket, const std::string& a_what, const std::string& a_body, const std::vector<std::string>& a_buttons, int a_cancel)
		{
			auto* ui = UI();
			if (!ui || !ui->IsAvailable() || !ui->IsModuleInstalled(kUiModule)) return false;
			ui->SetHandler(kUiModule, &OnChoicePick, &OnChoiceClosed, nullptr);
			const json j{ { "title", "Dirty Talk" }, { "body", a_body }, { "buttons", a_buttons }, { "cancel", a_cancel } };
			const std::string js = "window.dedt_open_choice(" + j.dump(-1, ' ', true, json::error_handler_t::replace) + ")";
			g_box = { a_ticket, a_what, a_body, a_buttons, a_cancel, true };
			if (ui->OpenView(kUiModule, kChoiceView, js.c_str(), DeDUI::kOpenFocus | DeDUI::kOpenPause)) {
				SKSE::log::info("{} approach popup '{}' shown on the Dirty Talk page ({} buttons) -- S490", kTag, a_what, a_buttons.size());
				return true;
			}
			g_box.page = false;
			SKSE::log::warn("{} approach popup page '{}' could not open (another menu holds the cursor?) -- S490", kTag, a_what);
			return false;
		}

		// S511 (the user: "I opened the SN text box to respond to her before the pop-up came up ... the pop-up came up, but as
		// the message box fallback ... is there a way the message send could be paused with other menus open?"): while a text
		// box or another page holds the cursor, the popup waits (the flight stays in its popup stage, its 120 s clock held) and
		// opens as the page once the cursor is free; after 60 s of real time it opens anyway (the page, or the message box).
		struct BoxWait
		{
			bool                     on = false;
			std::uint32_t            ticket = 0;
			std::string              what, body;
			std::vector<std::string> buttons;
			int                      cancel = -1;
			std::chrono::steady_clock::time_point from{};
		};
		BoxWait g_boxWait;   // game thread

		const char* CursorHeldBy()
		{
			auto* ui = RE::UI::GetSingleton();
			if (!ui) return nullptr;
			for (const char* m : { "MagelightFocus", "PrismaUI_FocusMenu", "Console", "Journal Menu", "MessageBoxMenu" })
				if (ui->IsMenuOpen(m)) return m;
			return nullptr;
		}

		bool Box(const std::string& a_what, const std::string& a_body, const std::vector<std::string>& a_buttons, int a_cancel = -1)
		{
			if (a_buttons.empty()) return false;
			F->popup = a_what;
			if (const char* m = CursorHeldBy()) {
				g_boxWait = { true, F->ticket, a_what, a_body, a_buttons, a_cancel, std::chrono::steady_clock::now() };
				SKSE::log::info("{} approach popup '{}' waits: '{}' holds the cursor (a text box?) - it opens once that closes, 60 s at most -- S511",
					kTag, a_what, m);
				return true;
			}
			if (!Page(F->ticket, a_what, a_body, a_buttons, a_cancel)) GameBox(F->ticket, a_what, a_body, a_buttons);
			return true;
		}

		// S511: the waiting popup, each tick of its flight's popup stage; true = still waiting
		bool BoxWaiting()
		{
			if (!g_boxWait.on || g_boxWait.ticket != F->ticket) return false;
			const double waited = std::chrono::duration<double>(std::chrono::steady_clock::now() - g_boxWait.from).count();
			const char* m = CursorHeldBy();
			if (m && waited < 60.0) return true;
			BoxWait w = std::move(g_boxWait);
			g_boxWait = {};
			SKSE::log::info("{} approach popup '{}' opens now: {} after {:.1f} s -- S511", kTag, w.what,
				m ? "still held, 60 s cap" : "the cursor is free", waited);
			if (!Page(w.ticket, w.what, w.body, w.buttons, w.cancel)) GameBox(w.ticket, w.what, w.body, w.buttons);
			return false;
		}

		std::string TieText(const std::vector<const Tie*>& a_ties)
		{
			std::string s;
			for (const auto* t : a_ties) {
				std::string r = t->label.empty() ? std::string(RoleName(t->role)) : t->label;   // S494m: MARAS's word
				if (!r.empty()) r[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(r[0])));
				s += (s.empty() ? "their " : " and their ") + r;
			}
			return s;
		}

		// 8.1: the score; nullopt = excluded (D-DT27). a_why gets the reasons named in the decision and the opener.
		// a_gate false (a manual approach): the arousal gate is skipped; the exclusions stay.
		std::optional<int> Score(RE::Actor* a, RE::Actor* t, std::string& a_why, std::string& a_tieText, bool a_gate = true)
		{
			int arousal = 0;
			ArousalColumn(a->GetFormID(), arousal);
			if (a_gate && arousal < static_cast<int>(Setting("appr.arousal"))) return std::nullopt;
			int score = arousal;
			std::vector<std::string> why;
			const auto ties = TiesTo(TiesOf(a), t);
			a_tieText = TieText(ties);
			const bool incest = HasKink(a->GetFormID(), "incest");
			for (const auto* x : ties) {
				const auto cat = CategoryOf(x->role);
				if (cat == Category::Violation) return std::nullopt;   // the player's rapist / victim (D-DT27)
				if (x->role == Role::Enemy || x->role == Role::Nemesis || x->role == Role::ArchNemesis) return std::nullopt;
				if (cat == Category::Family && !incest) return std::nullopt;
				if (cat == Category::Family) {
					score += 20;
					why.push_back("a forbidden pull toward family");
				} else if (IsEx(x->role)) {   // S540: an ex is no partner, but no stranger either (draft text)
					score += 10;
					why.push_back("they used to be together");
				} else if (cat == Category::Romance) {
					score += 30;
					why.push_back("they are together");
				} else if (x->role == Role::Friend || x->role == Role::Ally) {
					score += 15;
				}
			}
			// S540: Lovers Ledger: past partners find their way back more easily (read now, used from the next poll on)
			LedgerAsk(a->GetFormID(), t->GetFormID(), "");
			if (const auto h = LedgerSays(a->GetFormID(), t->GetFormID()); h.known && h.times > 0) {
				score += h.times > 5 ? 10 : 5;
				if (std::none_of(ties.begin(), ties.end(), [](const Tie* x) { return CategoryOf(x->role) == Category::Romance; }))
					why.push_back("they have slept together before");   // draft text
			}
			FactsRead(t);   // the target's tattoo and cum (read now, used from the next poll on)
			const auto& f = FactsOf(t->GetFormID());
			const std::string tn = NameOf(t);
			if (!f.mark.empty()) {
				score += 10;
				why.push_back(std::format("the tattoo on {} ({})", tn, f.mark));
			}
			if (f.cum) {
				score += 10;
				why.push_back(std::format("the cum still on {}", tn));
			}
			if (HasKink(a->GetFormID(), "exhibitionism") && PublicHere(a)) {
				score += 5;
				why.push_back("the thrill of being seen");
			}
			if (HasKink(a->GetFormID(), "anal")) why.push_back("a taste for anal");
			if (HasKink(a->GetFormID(), "dominant")) why.push_back("a wish to take charge");
			if (HasKink(a->GetFormID(), "submissive")) why.push_back("a wish to be taken");
			for (const auto& w : why) a_why += (a_why.empty() ? "" : "; ") + w;
			return score;
		}

		void Clear(const char* a_why)
		{
			Release();   // S485: a held approach pose lets go
			UnholdAll();   // S489
			Unlock("the approach ended");   // S490
			if (g_box.page && g_box.ticket == F->ticket) {   // S490: its popup goes with it
				g_box.page = false;
				if (auto* ui = UI()) ui->CloseView(kUiModule, kChoiceView);
			}
			for (const auto id : { F->from, F->to })
				if (id && id != kPlayer && PublicClearActorBusy) PublicClearActorBusy(id);
			if (F->stage != Stage::Idle)
				SKSE::log::info("{} approach {} -> {} ended at {} ({}), attempt {}{} -- S486", kTag, NameOf(F->from), NameOf(F->to), StageName(F->stage), a_why, F->attempt,
					F->manual ? ", manual (no cooldowns)" : "");
			const double now = ProbeNow();
			if (F->aggr && F->refused && F->to != kPlayer && F->from) {   // S494g (D-DT133): wary after an attempt to take them by force
				std::lock_guard lk(g_cx);
				g_cool[F->to] = { std::format("{} tried to take you by force a little while ago and you broke free. You are wary of them and keep your distance.", NameOf(F->from)),
					now + 60.0 * std::max(1.0f, Setting("aggr.cooldown")), F->from };
				SKSE::log::info("{} approach: {} is wary of {} for {} min (card note) -- S494g", kTag, NameOf(F->to), NameOf(F->from), static_cast<int>(std::max(1.0f, Setting("aggr.cooldown"))));
			} else if (F->refused && F->to != kPlayer && F->from) {   // S494 (D-DT122): the target stays cool to the approacher for the pair's cooldown
				std::lock_guard lk(g_cx);
				g_cool[F->to] = { std::format("You turned {} down a little while ago. You are still cool toward them, and a second try would not sway you easily.", NameOf(F->from)),
					now + 60.0 * std::max(1.0f, Setting("appr.cooldown")), F->from };
				SKSE::log::info("{} approach: {} stays cool to {} for {} min (card note) -- S494", kTag, NameOf(F->to), NameOf(F->from), static_cast<int>(std::max(1.0f, Setting("appr.cooldown"))));
			}
			{
				std::lock_guard lk(g_cx);
				for (const auto id : { F->from, F->to }) g_acards.erase(id);
			}
			if (F->from && !F->manual) {   // S486 (D-DT93): real time, reset at a load; manual approaches skip them
				g_pairUntil[PairKey(F->from, F->to)] = now + 60.0 * std::max(1.0f, Setting(F->aggr ? "aggr.cooldown" : "appr.cooldown"));   // S494g
				const double self = F->started ? 60.0 * std::max(1.0f, Setting("appr.fromcool")) : 60.0 * std::max(1.0f, Setting("appr.cooldown")) / 2.0;
				g_fromUntil[F->from] = std::max(g_fromUntil[F->from], now + self);
				if (F->started) g_lastEnd = now;
			}
			F->stage = Stage::Idle;
			F->dead = true;
		}

		void Stage_(Stage s, double now)
		{
			F->stage = s;
			F->since = now;
		}

		// S543: one question's answer by its id (a decision with two questions); a_bare = the single answer, the fallback
		std::string Picked(const Reply& r, const char* a_id, const std::string& a_bare = {})
		{
			try {
				const auto j = nlohmann::json::parse(r.json.empty() ? "{}" : r.json);
				if (j.is_object() && j.contains("answers") && j["answers"].is_object() && j["answers"].contains(a_id) && j["answers"][a_id].is_object())
					if (auto s = Trim(j["answers"][a_id].value("choice", std::string{})); !s.empty()) return s;   // rule 9
			} catch (...) {
			}
			return a_bare;
		}

		bool Ask(const char* a_template, const nlohmann::json& a_ctx, const char* a_kind)
		{
			if (!PublicSendCustomDecisionToLLM) return false;
			const auto ticket = F->ticket;
			const std::string kind = a_kind;
			const std::string ctx = a_ctx.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
			return PublicSendCustomDecisionToLLM(a_template, ctx.c_str(), 0, [ticket, kind](const char* answer, const char* json, int ok) {
				Reply r{ ticket, kind, answer ? answer : "", {}, ok == 1, json ? json : "" };
				if (!r.ok) {
					try {
						r.error = nlohmann::json::parse(json ? json : "{}").value("error", std::string("?"));
					} catch (...) {
						r.error = "?";
					}
				}
				Post(std::move(r));
			});
		}

		std::string PlaceText(RE::Actor* a)
		{
			auto* loc = a->GetCurrentLocation();
			const char* n = loc ? loc->GetName() : nullptr;
			return n && *n ? std::string("in ") + n : std::string{};
		}

		std::string TimeText()
		{
			auto* cal = RE::Calendar::GetSingleton();
			const float h = cal ? cal->GetHour() : 12.0f;
			return h < 5 ? "Deep night" : h < 9 ? "Morning" : h < 12 ? "Late morning" : h < 14 ? "Midday" : h < 18 ? "Afternoon" : h < 21 ? "Evening" : "Night";
		}

		std::string Nearby(RE::Actor* a, RE::Actor* t)
		{
			std::string s;
			int n = 0;
			const auto aTies = TiesOf(a);
			if (auto* pl = RE::ProcessLists::GetSingleton())
				for (auto& h : pl->highActorHandles) {
					auto o = h.get();
					if (!o || o.get() == a || o.get() == t || o->IsDead() || !IsHumanoid(o.get()) || o->GetPosition().GetDistance(t->GetPosition()) > 1050.0f) continue;
					if (++n > 5) break;
					std::string x = NameOf(o.get());
					for (const auto* tie : TiesTo(aTies, o.get()))
						if (CategoryOf(tie->role) == Category::Romance) x += std::format(" ({}'s {})", NameOf(a), Lower(RoleName(tie->role)));
					s += (s.empty() ? "" : ", ") + x;
				}
			if (auto* pc = RE::PlayerCharacter::GetSingleton(); pc && pc != a && pc != t && pc->GetPosition().GetDistance(t->GetPosition()) <= 1050.0f)
				s += (s.empty() ? "" : ", ") + NameOf(pc) + " (the player)";
			return s;
		}

		// S486 (D-DT100): onlookers hear of an approach between two NPCs (never one with the player in it, so no player-thought lane)
		void TellOnlookers()
		{
			if (Setting("appr.onlookers") < 0.5f || F->from == kPlayer || F->to == kPlayer) return;
			const std::string cue = std::format("{} walks up to {} and openly makes a pass at them.", NameOf(F->from), NameOf(F->to));
			VmCall("SkyrimNetApi", "RegisterEvent", [](const Answer&) {}, RE::BSFixedString("ded_dt_approach"), RE::BSFixedString(cue), Get(F->from), Get(F->to));
		}

		void SendOpener(double now)
		{
			auto* a = Get(F->from);
			auto* t = Get(F->to);
			if (!a || !t) return Clear("an actor is gone");
			std::optional<Method> m;
			if (!F->method.empty() && F->muse == "opener") m = Find(F->method, "opener");
			{
				std::lock_guard lk(g_lx);
				g_lines.erase(F->from);
			}
			if (F->focus && F->focusSeen <= 0.0) {   // S490 (the user): the approach interrupts the talk going on
				F->focusSeen = now;
				VmCall("SkyrimNetApi", "PurgeDialogue", [](const Answer&) {}, true);   // S494 (D-DT107 amended): the line finishes, the queued ones go
				SKSE::log::info("{} approach focus: the line being spoken finishes, the queued ones are dropped, for {} -> {} -- S494", kTag, NameOf(a), NameOf(t));
			}
			if (F->from != kPlayer || PlayerVoiced()) {   // S490: the player's opener in the LLM's words (appr.pcvoice)
				std::string why, ties;
				Score(a, t, why, ties, false);
				const std::string an = NameOf(a), tn = NameOf(t);
				std::string cue = F->attempt <= 1 ?
					std::format("{} has walked up to {}, wanting {} right now, and makes that plain{}.", an, tn, tn, MannerClause(MannerFor::Approach, F->mannerFrom, F->from)) :   // S543
					std::format("{} does not give up on {} yet and tries once more, another way.", an, tn);
				if (!why.empty()) cue += std::format(" On their mind: {}.", why);
				// S485 (DT-6b): the method starts with the words, so the words and the body agree (8.3)
				if (m && !m->label.empty()) cue += std::format(" As they speak, {} {}.", an, m->label);
				Say(F->from, F->to, cue);
				if (F->attempt <= 1) TellOnlookers();
			}
			AStage(1, now);   // S494
			if (F->attempt > 1) StageEvent(std::format("{} tries once more with {}.", NameOf(a), NameOf(t)));
			SKSE::log::info("{} approach opener {} -> {} (attempt {}, method {}) -- S486", kTag, NameOf(a), NameOf(t), F->attempt, m ? m->id : std::string("words"));
			Stage_(Stage::Opener, now);
			F->listenFrom = now;
			F->reprompted = false;
			F->openerAt = 0.0;   // S506
			F->openerHeard = false;
			if (m) {
				F->tried += m->id + ",";
				RunMethod(*m, now);
			} else {
				Release();
				F->method.clear();
				F->mpending = false;
			}
		}

		// S518 (user: "Bending/presenting should favour doggy, and anything with breasts should favour boobjob"): the scene type
		// a gesture implies when its owner registered none
		std::string MethodTag(const Method& a_m)
		{
			if (!a_m.tag.empty()) return a_m.tag;
			if (a_m.id == "PosePresent") return "doggy";
			if (a_m.id == "FlirtBreast" || a_m.id == "TouchBreasts" || a_m.id == "SuckBreasts") return "boobjob";
			return {};
		}

		// S518 (the S517c run: the riding gesture almost every time - all four explicit gestures came marked preferred and a
		// breeding kink sorted the riding one first): the openers used last are remembered across approaches
		std::deque<std::string> g_recentOpeners;
		std::mutex              g_recentMx;   // its own lock: the callers may hold g_mx
		void NoteOpener(const std::string& a_id)
		{
			if (a_id.empty()) return;
			std::lock_guard lk(g_recentMx);
			std::erase(g_recentOpeners, a_id);
			g_recentOpeners.push_front(a_id);
			while (g_recentOpeners.size() > 3) g_recentOpeners.pop_back();
		}
		bool RecentOpener(const std::string& a_id)
		{
			std::lock_guard lk(g_recentMx);
			return std::find(g_recentOpeners.begin(), g_recentOpeners.end(), a_id) != g_recentOpeners.end();
		}

		// S485: the opener for another try: a method not used yet, else words (8.6 "another way")
		void PickRetry()
		{
			Release();   // the last opener pose lets go
			const auto all = Eligible("opener", Get(F->from), Get(F->to));
			std::vector<Method> fresh;
			for (const auto& m : all)
				if (F->tried.find(m.id + ",") == std::string::npos) fresh.push_back(m);
			F->muse = "opener";
			if (fresh.empty()) {
				F->method.clear();
				return;
			}
			F->method = fresh[std::uniform_int_distribution<std::size_t>(0, fresh.size() - 1)(Rng())].id;
		}

		// S494 (the user): the scene type: the gesture's own (the blowjob gestures oral, the riding one cowgirl), else a kink of
		// the approacher, then of the target (oral -> oral, anal -> anal, breeding -> vaginal); "" = any
		std::string PickSceneTag()
		{
			if (!F->tag.empty()) {
				SKSE::log::info("{} approach scene type '{}' from the method {} -- S494", kTag, F->tag, F->tagFrom.empty() ? std::string("-") : F->tagFrom);
				return F->tag;
			}
			for (const auto id : { F->from, F->to }) {
				std::vector<std::pair<const char*, const char*>> fits;
				for (const auto& [k, tag] : { std::pair{ "oral", "oral" }, std::pair{ "anal", "anal" }, std::pair{ "breeding", "vaginal" } })
					if (HasKink(id, k)) fits.push_back({ k, tag });
				if (fits.empty()) continue;
				const auto& p = fits[std::uniform_int_distribution<std::size_t>(0, fits.size() - 1)(Rng())];
				SKSE::log::info("{} approach scene type '{}' from {}'s {} kink -- S494", kTag, p.second, NameOf(id), p.first);
				return p.second;
			}
			return {};
		}

		// The scene hint for SexLab's tag search
		std::string SexLabTags(const std::string& a_tag, bool a_forced, bool a_maleTarget)
		{
			std::string t = a_tag == "cowgirl" ? "Cowgirl" : a_tag == "vaginal" ? "Vaginal" : a_tag == "oral" ? (a_maleTarget ? "Blowjob" : "Oral") : a_tag == "anal" ? "Anal"
			              : a_tag == "doggy" ? "Doggy" : a_tag == "boobjob" ? "Boobjob" : "";   // S518
			if (a_forced) t += t.empty() ? "Aggressive" : ",Aggressive";
			return t;
		}

		std::string PlaceText(RE::Actor* a);
		void OwnScene(const char* a_reason);
		bool OwnBarred(std::uint32_t a_from, std::uint32_t a_to);   // S534
		void Walk();
		void Teleport(const char* a_why);
		void Arrive(double now);
		void Settle(double now);   // S494j

		// S485 (D-DT30): Baka's hand-off when Baka registered one, else Dirty Talk's own
		void StartScene(double now)
		{
			auto* a = Get(F->from);
			auto* t = Get(F->to);
			if (!a || !t || a->IsChild() || t->IsChild()) return Clear("an actor is gone");   // R0
			if (SceneHas(F->from, F->to)) return Clear("one of them is already in a scene");   // S534: before Baka's hand-off too
			if (!F->scenePicked) F->tag = PickSceneTag();   // S494
			// S494c (the user, F6): with the player in it, the scene of the type, or the usual scene popup
			if ((F->from == kPlayer || F->to == kPlayer) && !F->tag.empty() && !F->scenePicked) {
				F->scenePicked = true;
				static const std::unordered_map<std::string, std::string> kLabel{ { "oral", "an oral" }, { "anal", "an anal" }, { "vaginal", "a vaginal" },
					{ "cowgirl", "a cowgirl / reverse cowgirl" }, { "doggy", "a doggy-style" }, { "boobjob", "a boobjob" } };   // S518 (draft)
				const auto it = kLabel.find(F->tag);
				const std::string what = it != kLabel.end() ? it->second : "a " + F->tag;
				if (Box("scene", std::format("Start {} scene with {} now, or use the usual scene popup?", what, NameOf(F->from == kPlayer ? F->to : F->from)),
						{ std::format("Start {} scene", what), "Use the usual scene popup" }, 1)) {
					SKSE::log::info("{} approach scene popup: '{}' or the usual one -- S494c", kTag, F->tag);
					return Stage_(Stage::Popup, now);
				}
			}
			// S534: Baka's hand-off, or why not
			auto hand = Find("scene", "scene");
			if (hand && !MethodOn(*hand)) hand.reset();
			const char* own = F->ownFw ? "test" : F->direct ? "popup" : !hand ? "no Baka" : nullptr;
			if (own && OwnBarred(F->from, F->to)) return Clear("the own start was refused");   // before anyone is told of the scene
			AStage(6, now);
			StageEvent(std::format("{} and {} go further: the approach turns into sex.", NameOf(a), NameOf(t)));
			if (F->focus) {   // 8.8.5: the approach's queued lines are dropped (no repeats in the scene)
				VmCall("SkyrimNetApi", "PurgeDialogue", [](const Answer&) {}, true);
				SKSE::log::info("{} approach hand-off: the approach's queued lines are dropped -- S494", kTag);
			}
			{
				const auto place = PlaceText(t);
				const std::string how = std::format("This scene began as {}'s pass at {}{}{}.", NameOf(a), NameOf(t), place.empty() ? "" : " " + place,
					F->opener.empty() ? "" : std::format(" (it opened with: \"{}\")", F->opener.substr(0, 160)));
				std::lock_guard lk(g_cx);
				for (const auto id : { F->from, F->to }) g_began[id] = { how, now + 180.0, 0 };
			}
			UnholdAll();   // S489: the frameworks place the actors themselves
			Unlock("the approach's own scene starts");   // S490
			if (!own) {
				RunMethod(*hand, now);
				Stage_(Stage::Handoff, now);
				return;
			}
			OwnScene(own);
		}

		// ---- S486 (D-DT97): Dirty Talk's own start: SkyrimNet-SexLab / OStimNet first, SexLab / OStim directly last ----
		struct SceneJob
		{
			std::uint32_t from = 0, to = 0;
			std::string   tag, tags;
			bool          forced = false;
			int           fw = 1;
			std::uint32_t ticket = 0;   // S534: the flight, for an answer that ends it
		};

		// S534 (part C): may Dirty Talk start a scene itself now? Asked before every own start, SexLab too: the popup's choice,
		// a silent Baka and a game without Baka never ask Baka's guards.
		constexpr float kFightNear = 3000.0f;   // Baka's fCombatOverRadius

		bool LiveFight(RE::Actor* x)   // Baka's _HasLiveCombatTarget: the combat flag alone lingers
		{
			if (!x || x->IsDead() || !x->IsInCombat()) return false;
			const auto foe = x->GetActorRuntimeData().currentCombatTarget.get();
			if (!foe || foe->IsDead() || foe->IsDisabled() || DeDDownedNow(foe->GetFormID()) || FactsOf(foe->GetFormID()).onGround) return false;
			auto* st = foe->AsActorState();
			return !(st && st->IsBleedingOut());
		}

		std::uint32_t FightNearPlayer()   // who fights, 0 = nobody
		{
			auto* pc = RE::PlayerCharacter::GetSingleton();
			if (!pc) return 0;
			if (LiveFight(pc)) return kPlayer;
			if (auto* pl = RE::ProcessLists::GetSingleton())
				for (auto& h : pl->highActorHandles) {
					auto o = h.get();
					if (o && o.get() != pc && o->GetPosition().GetDistance(pc->GetPosition()) < kFightNear && LiveFight(o.get())) return o->GetFormID();
				}
			return 0;
		}

		bool OwnBarred(std::uint32_t a_from, std::uint32_t a_to)   // true = logged, nothing may start
		{
			auto* a = Get(a_from);
			auto* t = Get(a_to);
			std::string guard, more;
			if (!a || !t) guard = "a missing actor";
			else if (a->IsChild() || t->IsChild()) guard = "child";   // R0
			else if (SceneHas(a_from, a_to)) guard = "scene";
			else if (a_from == kPlayer || a_to == kPlayer) {
				if (const auto who = FightNearPlayer()) {
					guard = "fight";
					more = std::format(" ({} has a living combat target)", NameOf(who));
				}
			}
			if (guard.empty()) return false;
			SKSE::log::info("{} approach own start: refused by {}, nothing started{} -- S534", kTag, guard, more);
			return true;
		}

		// the same for a start that comes later (after another script's answer): the flight ends with it
		bool JobBarred(const SceneJob& j)
		{
			if (!OwnBarred(j.from, j.to)) return false;
			Post({ j.ticket, "own", "refused", {}, true, {} });
			return true;
		}

		void OStimQuick(const SceneJob& j);

		// S534 (part B): the shared OStim start in the core (DeD_OStimStart.psc) works out the victim, the order, the scene and
		// OStimNet's claim. Not there, or an answer that is no number: OThread.QuickStart
		void OStimPair(const SceneJob& j)
		{
			const auto fallback = [j] {
				SKSE::log::info("{} approach own start: shared script not reachable -> OThread.QuickStart -- S534", kTag);
				OStimQuick(j);
			};
			const bool sent = VmCall("DeD_OStimStart", "StartPair", [j, fallback](const Answer& r) {
				if (!r.isInt) return fallback();
				if (r.number < 0) {
					SKSE::log::info("{} approach own start: OStim started nothing ({}) acting={} other={} forced={} type='{}' -- S534", kTag, r.number, NameOf(j.from), NameOf(j.to),
						j.forced ? 1 : 0, j.tag);
					return Post({ j.ticket, "own", "none", {}, true, {} });
				}
				SKSE::log::info("{} approach own start: OStim thread {} acting={} other={} forced={} type='{}' -- S534", kTag, r.number, NameOf(j.from), NameOf(j.to), j.forced ? 1 : 0, j.tag);
			}, Get(j.from), Get(j.to), static_cast<bool>(j.forced), RE::BSFixedString(j.tag.c_str()));
			if (!sent) fallback();
		}

		void DirectScene(const SceneJob& j)
		{
			auto* a = Get(j.from);
			auto* t = Get(j.to);
			if (!a || !t) return;
			if (j.fw == 2) return OStimPair(j);
			if (JobBarred(j)) return;   // S534
			VmCall("SexLabUtil", "GetAPI", [j](const Answer& r) {
				auto* a = Get(j.from);
				auto* t = Get(j.to);
				if (!r.object || !a || !t) {
					SKSE::log::info("{} approach scene -> SexLab failed (no API) -- S486", kTag);
					return;
				}
				VmCallOn(r.object, "QuickStart", [j](const Answer& q) {
					SKSE::log::info("{} approach scene {} + {} -> SexLab directly {} -- S486", kTag, NameOf(j.from), NameOf(j.to), q.forms.empty() || !q.forms[0] ? "failed" : "started");
				}, a, t, static_cast<RE::Actor*>(nullptr), static_cast<RE::Actor*>(nullptr), static_cast<RE::Actor*>(nullptr), j.forced ? t : static_cast<RE::Actor*>(nullptr),
					RE::BSFixedString("DeDDirtyTalk"), RE::BSFixedString(j.tags.c_str()));
			});
		}

		// OStim without the shared script (S486 / S494): ordered by sex only, no claim
		void OStimQuick(const SceneJob& j)
		{
			auto* a = Get(j.from);
			auto* t = Get(j.to);
			if (!a || !t || JobBarred(j)) return;   // S534
			std::vector<RE::Actor*> actors{ a, t };
			if (IsFemale(a) && !IsFemale(t)) actors = { t, a };   // OStim's first actor is the man
			const auto quick = [j](std::vector<RE::Actor*> a_actors, std::string a_scene) {
				VmCall("OThread", "QuickStart", [j, a_scene](const Answer& q) {
					SKSE::log::info("{} approach scene {} + {} -> OStim directly {} (thread {}, scene '{}') -- S494", kTag, NameOf(j.from), NameOf(j.to),
						q.isInt && q.number >= 0 ? "started" : "failed", q.isInt ? q.number : -1, a_scene);
				}, a_actors, RE::BSFixedString(a_scene.c_str()), static_cast<RE::TESObjectREFR*>(nullptr));
			};
			if (j.tag.empty()) return quick(actors, "");
			// S494 (the user): the scene of that type: OStim's scene tags for cowgirl, its actions for the rest
			const auto done = [j, actors, quick](const Answer& r) {
				SKSE::log::info("{} approach scene: OStim scene for '{}': '{}' -- S494", kTag, j.tag, r.text.empty() ? std::string("none, any scene") : r.text);
				quick(actors, r.text);
			};
			if (j.tag == "cowgirl")
				VmCall("OLibrary", "GetRandomSceneWithAnySceneTagCSV", done, actors, RE::BSFixedString("cowgirl,reversecowgirl"));
			else if (j.tag == "doggy")   // S518
				VmCall("OLibrary", "GetRandomSceneWithAnySceneTagCSV", done, actors, RE::BSFixedString("doggystyle,doggy"));
			else {
				const std::string act = j.tag == "vaginal" ? "vaginalsex" : j.tag == "anal" ? "analsex" : j.tag == "boobjob" ? "boobjob" : IsFemale(t) ? "cunnilingus" : "blowjob";
				VmCall("OLibrary", "GetRandomSceneWithAction", done, actors, RE::BSFixedString(act.c_str()));
			}
		}

		// SkyrimNet-SexLab Integration's own start event (Baka's _HandOffSexLab, from the DLL): ModEvent.Create / Push* / Send,
		// one call after the other (each answer starts the next)
		using Step = std::function<void(int, Done)>;
		void RunSteps(std::shared_ptr<std::vector<Step>> a_steps, SceneJob j, std::string a_tags, int h, std::size_t i)
		{
			if (i >= a_steps->size()) {
				VmCall("ModEvent", "Send", [j, a_tags](const Answer&) {
					SKSE::log::info("{} approach scene {} + {} -> SkyrimNet-SexLab Integration (tags '{}', forced {}) -- S486", kTag, NameOf(j.from), NameOf(j.to), a_tags, j.forced);
				}, h);
				return;
			}
			auto& step = (*a_steps)[i];
			step(h, [a_steps, j, a_tags, h, i](const Answer&) { RunSteps(a_steps, j, a_tags, h, i + 1); });
		}

		void SexLabIntegration(const SceneJob& j, std::string a_tags)
		{
			auto* a = Get(j.from);
			auto* t = Get(j.to);
			if (!a || !t || JobBarred(j)) return;   // S534
			const std::string intent = j.forced ? "sexual assault" : "sexual activities";
			const std::string style = j.forced ? "forcefully" : "normally";
			auto* victim = j.forced ? t : nullptr;
			auto steps = std::make_shared<std::vector<Step>>();
			const auto str = [](std::string s) { return Step([s](int h, Done d) { VmCall("ModEvent", "PushString", std::move(d), h, RE::BSFixedString(s.c_str())); }); };
			const auto form = [](RE::TESForm* f) { return Step([f](int h, Done d) { VmCall("ModEvent", "PushForm", std::move(d), h, f); }); };
			steps->push_back(str(intent));
			steps->push_back(form(a));
			steps->push_back(form(t));
			steps->push_back(form(victim));
			steps->push_back(str(style));
			steps->push_back(str(a_tags));
			steps->push_back(Step([](int h, Done d) { VmCall("ModEvent", "PushInt", std::move(d), h, 1); }));   // the approacher speaks, as the giver
			steps->push_back(str(""));
			steps->push_back(str(""));
			steps->push_back(form(nullptr));
			VmCall("ModEvent", "Create", [steps, j, a_tags](const Answer& c) {
				if (c.number == 0) {
					SKSE::log::info("{} approach scene: SkyrimNet-SexLab event not made -> SexLab directly -- S486", kTag);
					return DirectScene(j);
				}
				RunSteps(steps, j, a_tags, c.number, 0);
			}, RE::BSFixedString("SkyrimNet_SexLab_Action_Start"));
		}

		// S534 (part D): which framework: the test order, Dirty Talk's own setting, Baka's Scene Framework (while Baka is there),
		// SkyrimNet-SexLab's player-scene switch, SexLab first. What is not installed is skipped. 0 = none installed
		int PickFramework(std::string& a_from)
		{
			const bool sl = HasPlugin("SexLab.esm"), os = HasPlugin("OStim.esp");
			const auto has = [&](int fw) { return (fw == 1 && sl) || (fw == 2 && os); };
			if (has(F->ownFw)) {
				a_from = "test order";
				return F->ownFw;
			}
			if (const int fw = static_cast<int>(Setting("appr.fw")); has(fw)) {
				a_from = "own setting";
				return fw;
			}
			// the stored value outlives Baka in a save: it counts only while Baka registered its scene method
			if (const auto m = Find("scene", "scene"); m && m->owner == "baka" && has(g_bakaFw.load())) {
				a_from = "Baka";
				return g_bakaFw.load();
			}
			if ((F->from == kPlayer || F->to == kPlayer) && HasPlugin("SkyrimNet_SexLab.esp")) {   // as Baka's _PlayerSceneOwner: 0 SexLab, 1 OStim
				auto* d = RE::TESDataHandler::GetSingleton();
				if (auto* g = d ? d->LookupForm<RE::TESGlobal>(0x808, "SkyrimNet_SexLab.esp") : nullptr) {
					const int owner = static_cast<int>(g->value);
					const int fw = owner == 0 ? 1 : owner == 1 ? 2 : 0;
					if (has(fw)) {
						a_from = "player switch";
						return fw;
					}
				}
			}
			a_from = "default";
			return sl ? 1 : os ? 2 : 0;
		}

		void OwnScene(const char* a_reason)
		{
			Release();
			UnholdAll();   // S489
			if (OwnBarred(F->from, F->to)) return Clear("the own start was refused");   // S534 (R0 in it)
			if (F->ownForced) F->forced = true;   // S534: the test order's forced start
			SceneJob j{ F->from, F->to, F->tag, SexLabTags(F->tag, F->forced, Get(F->to) && !IsFemale(Get(F->to))), F->forced, 1, F->ticket };
			std::string source;
			const int fw = PickFramework(source);
			if (fw != 0)
				SKSE::log::info("{} approach own start: framework {} from {}, reason {} -- S534", kTag, fw == 1 ? "SexLab" : "OStim", source, a_reason);
			if (fw == 0) {
				SKSE::log::info("{} approach scene: neither SexLab nor OStim is installed -- S484", kTag);
				return Clear("no framework");
			}
			j.fw = fw;
			if (PublicClearActorBusy && j.from != kPlayer) PublicClearActorBusy(j.from);
			if (PublicClearActorBusy && j.to != kPlayer) PublicClearActorBusy(j.to);
			const std::string pos = j.tag;   // S494: cowgirl asked for as itself (no match -> SexLab directly with the Cowgirl tag)
			if (fw == 2) {   // S534: always the shared start; OStimNet's StartOstimSex is not used (its parameters change by version)
				OStimPair(j);
			} else if (F->direct) {   // S494c (F6): the player picked the scene of the type: straight to SexLab, no integration popup
				SKSE::log::info("{} approach scene: the player picked '{}': started directly -- S494c", kTag, j.tag);
				DirectScene(j);
			} else if (HasPlugin("SkyrimNet_SexLab.esp")) {
				if (pos.empty()) {
					SexLabIntegration(j, "");
				} else {
					VmCall("SkyrimNet_SexLab_AnimDb", "AnimDb_ResolveTags", [j](const Answer& r) {
						if (r.text.empty()) {
							SKSE::log::info("{} approach scene: SkyrimNet-SexLab has no animation for '{}' -> SexLab directly -- S486", kTag, j.tag);
							return DirectScene(j);
						}
						SexLabIntegration(j, r.text);
					}, RE::BSFixedString(pos.c_str()), 2);
				}
			} else {
				DirectScene(j);
			}
			if (j.forced) DynForcedApproach(j.from, j.to, ProbeNow());   // S494m (D-DT151): never counts for lovers
			SKSE::log::info("{} approach {} {} -> {}: Dirty Talk's own scene start through {} (tag '{}') -- S486", kTag, j.forced ? "forced" : "accepted", NameOf(j.from), NameOf(j.to),
				fw == 1 ? "SexLab" : "OStim", j.tag);
			Stage_(Stage::Confirm, ProbeNow());   // S489: wait up to 20 s for the scene to show
		}

		void Judge(double now)
		{
			auto* a = Get(F->from);
			auto* t = Get(F->to);
			if (!a || !t) return Clear("an actor is gone");
			int arousal = 0;
			ArousalColumn(t->GetFormID(), arousal);
			json ctx{ { "approacherId", F->from }, { "targetId", F->to }, { "approacherName", NameOf(a) }, { "targetName", NameOf(t) },
				{ "targetIsPlayer", t->IsPlayerRef() }, { "opener", F->opener }, { "reply", F->reply }, { "ties", TieText(TiesTo(TiesOf(t), a)) },
				{ "kinks", KinkText(t->GetFormID()) }, { "nature", NatureText(t->GetFormID(), false) }, { "arousal", arousal },   // S494k
				{ "attempt", F->attempt }, { "place", PlaceText(t) }, { "public", PublicHere(t) },   // S494m: were inside the S494k comment, never sent
				{ "gesture", "" }, { "exchange", F->exchange }, { "difficulty", "" },
				{ "standing", CommitStanding(t, a) }, { "approacherStanding", CommitStanding(a, t) } };   // S494m (D-DT150)
			if (F->from == kPlayer && !F->exchange.empty()) {   // S494 (D-DT124): a suggestion, not a rule
				static constexpr const char* kDiff[] = {
					"lean strongly toward yes (the player's setting: Always yes)",
					"lean toward yes unless it is plainly out of character (the player's setting: Easy)",
					"no lean either way; decide by who they are and how the talk went (the player's setting: Maybe)",
					"lean toward no unless the talk truly won them over (the player's setting: Hard to get)",
					"lean strongly toward no (the player's setting: Never)" };
				ctx["difficulty"] = kDiff[std::clamp(static_cast<int>(Setting("appr.difficulty")), 0, 4)];
			}
			AStage(3, now);
			if (!F->method.empty())   // S485: what the approacher did with the words
				if (auto m = Find(F->method, F->muse.c_str())) ctx["gesture"] = m->label;
			if (!Ask("ded_dirty_talk/approach_reply", ctx, "reply")) return Clear("the reply decision was not sent");
			Stage_(Stage::Judging, now);
		}

		constexpr std::size_t kMaxButtons = 40;   // S494e (the user: Spank still missing at 16; the page scrolls)
		// S486 (D-DT98): the player approaching picks with popups
		void PlayerPickOpener(double now)
		{
			F->options.clear();
			std::vector<std::string> buttons;
			if (!Seizes(Get(F->from), Get(F->to)).empty() && F->to != kPlayer) {   // S494g (D-DT137); S494k (the user): the top button
				buttons.push_back("Take them by force...");
				F->options.push_back("+seize");
			}
			buttons.push_back("Words only");
			F->options.push_back("");
			for (const auto& m : Eligible("opener", Get(F->from), Get(F->to))) {
				if (buttons.size() >= kMaxButtons) break;   // S493e: was 8 (Spank, the 11th male opener, never showed)
				buttons.push_back(m.name);
				F->options.push_back(m.id);
			}
			buttons.push_back("Never mind");
			F->options.push_back("-");
			if (!Box("p_open", std::format("How do you approach {}?", NameOf(F->to)), buttons, static_cast<int>(buttons.size()) - 1)) return Clear("no popup");
			Stage_(Stage::Popup, now);
		}

		void PlayerPickReaction(double now)
		{
			const int cap = std::clamp(static_cast<int>(Setting("appr.attempts")), 1, 5);
			F->options.clear();
			std::vector<std::string> buttons{ "Accept the refusal" };
			F->options.push_back("");
			if (F->attempt < cap) {
				buttons.push_back("Try again, another way");
				F->options.push_back("+retry");
				for (const auto& m : Eligible("forced", Get(F->from), Get(F->to))) {
					if (buttons.size() >= kMaxButtons) break;   // S493e: was 8 (Spank, the 11th male opener, never showed)
					buttons.push_back("Force it: " + m.name);
					F->options.push_back(m.id);
				}
			} else if (auto s = Find("Struggle", "forced"); s && MethodOn(*s) && F->to != kPlayer) {   // S494e (the user): the last no can still be fought
				buttons.push_back("Force the issue (struggle)");
				F->options.push_back("+force");
			}
			if (!Box("p_react", std::format("{} turns you down. What do you do?", NameOf(F->to)), buttons, 0)) return Clear("no popup");
			Stage_(Stage::Popup, now);
		}

		void PlayerPickForeplay(double now)
		{
			F->options.clear();
			std::vector<std::string> buttons{ "Straight to it" };
			F->options.push_back("");
			for (const auto& m : Eligible("yes", Get(F->from), Get(F->to))) {
				if (buttons.size() >= kMaxButtons) break;   // S493e: was 8 (Spank, the 11th male opener, never showed)
				buttons.push_back(m.name);
				F->options.push_back(m.id);
			}
			if (buttons.size() == 1) return StartScene(now);
			if (!Box("p_fore", std::format("{} is willing. How do you begin?", NameOf(F->to)), buttons, 0)) return StartScene(now);
			Stage_(Stage::Popup, now);
		}

		void OnRefused(double now, bool a_unclear)
		{
			const int cap = std::clamp(static_cast<int>(Setting("appr.attempts")), 1, 5);
			F->unclear = a_unclear;
			F->refused = true;   // S494 (D-DT122): a retry or a forced method clears it again
			AStage(5, now);
			if (!a_unclear) StageEvent(std::format("{} turns {} down.", NameOf(F->to), NameOf(F->from)));
			if (auto* o = Setting("appr.onlookers") >= 0.5f && !a_unclear ? StakeOnlooker() : nullptr) {   // R3: a refusal in public is worth a reaction
				Say(o->GetFormID(), F->from, std::format("{} saw {} turn {} down and has something to say about it.", NameOf(o), NameOf(F->to), NameOf(F->from)));
				SKSE::log::info("{} approach turn -> {} (onlooker with a stake) at the refusal -- S494", kTag, NameOf(o));
			}
			if (F->from == kPlayer) return PlayerPickReaction(now);   // S486: the player decides with a popup
			if (F->attempt >= cap) {
				SKSE::log::info("{} approach refused -> accept (attempt cap {}) -- S484", kTag, cap);
				Say(F->from, F->to, std::format("{} takes the no and lets it go{}.", NameOf(F->from), MannerClause(MannerFor::LetGo, {}, F->from)));
				return Clear("refused, cap reached");
			}
			json ctx{ { "approacherId", F->from }, { "approacherName", NameOf(F->from) }, { "targetName", NameOf(F->to) }, { "opener", F->opener },
				{ "reply", F->reply }, { "unclear", a_unclear }, { "attempt", F->attempt }, { "attemptsLeft", cap - F->attempt }, { "forced", json::array() } };
			for (const auto& m : Eligible("forced", Get(F->from), Get(F->to)))   // S485 (DT-6b): Baka's forced methods, when on
				ctx["forced"].push_back({ { "key", m.id }, { "text", m.label } });
			ctx["nature"] = NatureText(F->from, false);   // S543
			if (!Ask("ded_dirty_talk/approach_refused", ctx, "refused")) return Clear("the refusal decision was not sent");
			Stage_(Stage::Refused, now);
		}

		void Accepted(double now)
		{
			Stage_(Stage::Scene, now);   // the scene starts a moment later (the words first)
			F->refused = false;
			F->consent = true;   // S494c (F1)
			AStage(4, now);
			StageEvent(std::format("{} says yes to {}.", NameOf(F->to), NameOf(F->from)));
			SKSE::log::info("{} approach accepted: {} + {}; the foreplay runs to its end before the scene -- S490", kTag, NameOf(F->from), NameOf(F->to));
		}

		void StartWalk(double now)
		{
			auto* a = Get(F->from);
			auto* t = Get(F->to);
			if (!a || !t) return Clear("an actor is gone");
			if (PublicSetActorBusy && F->from != kPlayer) PublicSetActorBusy(F->from, kBusy);
			F->attempt = 1;
			F->started = true;
			if (!F->manual) g_lastStart = now;
			Lock(now);   // S490: neither of them starts another scene now
			F->focus = Setting("appr.focus") >= 0.5f && (F->from == kPlayer || F->to == kPlayer);   // S490: never NPC-NPC
			if (F->from == kPlayer) {   // the player walks for themself
				F->arrived = true;
				Hold(F->to);   // S489: the NPC they approach stays put
				return PlayerPickOpener(now);
			}
			Stage_(Stage::Walking, now);
			AStage(0, now);   // S494
			if (F->aggr) {   // S494g (8.9.3 G0): closing in, menacing, not flirty (draft)
				SKSE::log::info("{} approach G0 closing in: {} -> {} (aggressive, seize {}) -- S494g", kTag, NameOf(a), NameOf(t), F->seizeId.empty() ? std::string("-") : F->seizeId);
				StageEvent(std::format("{} drops what they were doing and closes in on {} with a hard, hungry look.", NameOf(a), NameOf(t)));
				if (Setting("appr.narrate") >= 0.5f)
					TurnsNarrate(std::format("{} closes in on {} with menace, no flirting, only intent; {} senses it too late.",
						NameOf(a), NameOf(t), NameOf(t)));
			} else if (Setting("appr.narrate") >= 0.5f) {   // D-DT121 / D-DT123: one dedicated narrator line
				const bool told = TurnsNarrate(std::format("{} heads toward {} with unmistakable intent, and {} notices.", NameOf(a), NameOf(t), NameOf(t)));
				SKSE::log::info("{} approach walk-over narration {} -- S494", kTag, told ? "sent" : "skipped (no narrator yet)");
			}
			F->walkStart = now;
			F->walkFails = 0;
			F->progressAt = now;   // S494j
			if (auto* a0 = Get(F->from); a0 && Get(F->to)) F->bestDist = a0->GetPosition().GetDistance(Get(F->to)->GetPosition());
			Hold(F->to);   // S489: an NPC target stays put while the approacher comes over (the player never)
			Walk();
		}

		// S489: one walk call toward the target where they are now (the target may have moved: called again until there)
		void Walk()
		{
			auto* a = Get(F->from);
			auto* t = Get(F->to);
			if (!a || !t) return;
			const auto ticket = F->ticket;
			const auto seq = ++F->walkSeq;
			VmCallForm(a, "Actor", "PathToReference", [ticket, seq](const Answer& w) { Post({ ticket, "walk", w.truthy ? "arrived" : "failed", std::to_string(seq), true }); },
				static_cast<RE::TESObjectREFR*>(t), 1.0f);
			SKSE::log::info("{} approach walk {} -> {} (call {}) -- S489", kTag, NameOf(a), NameOf(t), seq);
		}

		// S489 (the user: teleporting is an acceptable workaround): the walk timed out or kept failing
		void Teleport(const char* a_why)
		{
			auto* a = Get(F->from);
			auto* t = Get(F->to);
			if (!a || !t) return Clear("an actor is gone");
			if (F->teleported) return;
			F->teleported = true;
			const double walked = ProbeNow() - F->walkStart;
			SKSE::log::info("{} approach walk {} -> {}: {:.0f} units left, the last {:.0f} units closed {:.0f} s ago -- S494j", kTag, NameOf(a), NameOf(t),
				a->GetPosition().GetDistance(t->GetPosition()), kProgress, ProbeNow() - F->progressAt);
			F->walkStart = ProbeNow();   // S490: the teleport gets its own clock
			const float ang = t->GetAngleZ();
			const float dx = std::sin(ang) * 90.0f, dy = std::cos(ang) * 90.0f;   // in front of the target
			const auto ticket = F->ticket;
			const auto seq = ++F->walkSeq;
			VmCallForm(a, "ObjectReference", "MoveTo", [ticket, seq](const Answer&) { Post({ ticket, "walk", "teleported", std::to_string(seq), true }); },
				static_cast<RE::TESObjectREFR*>(t), dx, dy, 0.0f, false);
			SKSE::log::info("{} approach walk {} -> {}: {} (after {:.0f} s); teleported in front of them -- S489 S494i", kTag, NameOf(a), NameOf(t), a_why, walked);
		}

		void StartScene(double now);

		// ---- S494g (AG-1, 8.9.3): G1 the seize, G2 the struggle, G3 the outcome ----
		void RunSeize(double now)
		{
			auto m = F->seizeId.empty() ? std::nullopt : Find(F->seizeId, "forced");
			if (!m) {   // D-DT132: no Baka (no seize methods): straight to an aggressive scene
				SKSE::log::info("{} approach seize: no seize method (no Baka): straight to an aggressive scene -- S494g", kTag);
				F->forced = true;
				F->yesDone = true;
				F->scenePicked = true;
				return StartScene(now);
			}
			F->forced = false;
			Stage_(Stage::Forced, now);
			RunMethod(*m, now);
		}

		void Seize(double now)
		{
			auto* a = Get(F->from);
			auto* t = Get(F->to);
			if (!a || !t) return Clear("an actor is gone");
			AStage(1, now);
			SKSE::log::info("{} approach G1 seize: {} -> {} ({}) -- S494g", kTag, NameOf(a), NameOf(t), F->seizeId.empty() ? std::string("-") : F->seizeId);
			StageEvent(std::format("{} grabs {} by force.", NameOf(a), NameOf(t)));
			RE::Actor* guard = GuardNear(t, 1500.0f);
			if (Setting("aggr.witness") >= 0.5f) {   // D-DT134: a witness with a stake, or a guard, steps in (a setting, off by default)
				if (auto* w = StakeOnlooker() ? StakeOnlooker() : guard) {
					Say(w->GetFormID(), F->from, std::format("{} sees {} grab {} by force and steps in to stop it.", NameOf(w), NameOf(a), NameOf(t)));
					SKSE::log::info("{} approach seize: {} steps in -- S494g", kTag, NameOf(w));
				}
			}
			if (Setting("aggr.crime") >= 0.5f && guard) {   // D-DT134: an assault a guard saw (a setting, off by default)
				if (F->from == kPlayer) {
					if (auto* fac = guard->GetCrimeFaction()) {
						fac->ModCrimeGold(40, true);
						SKSE::log::info("{} approach seize: {} saw it: a bounty of 40 for assault -- S494g", kTag, NameOf(guard));
					}
				} else {
					Say(guard->GetFormID(), F->from, std::format("{}, a guard, saw {} attack {} and confronts {} about it.", NameOf(guard), NameOf(a), NameOf(t), NameOf(a)));
					SKSE::log::info("{} approach seize: {} saw it and confronts {} -- S494g", kTag, NameOf(guard), NameOf(a));
				}
			}
			if (F->to == kPlayer && g_bakaPolicy.load() == 2) {   // D-DT131: Baka's Ask: the player chooses
				if (!Box("seized", std::format("{} grabs for you!", NameOf(a)), { "Struggle", "Submit", "Shove them off" }, 2)) return Clear("no popup");
				return Stage_(Stage::Popup, now);
			}
			F->consent = F->to == kPlayer;   // Baka's policy is on (an off policy never draws the player)
			RunSeize(now);
		}

		void SeizeEscaped(double now)
		{
			F->refused = true;
			AStage(5, now);
			StageEvent(std::format("{} breaks free of {}.", NameOf(F->to), NameOf(F->from)));
			if (Setting("appr.narrate") >= 0.5f)
				TurnsNarrate(std::format("{} tears free of {}'s grip.", NameOf(F->to), NameOf(F->from)));
			if (F->to != kPlayer || PlayerVoiced())
				Say(F->to, F->from, std::format("{} has just broken free of {}, who tried to take them by force.", NameOf(F->to), NameOf(F->from)),
					std::string(" Flee, fight back, scold or call for help, as fits who you are.") +
						(F->aggr && HasKink(F->to, "cnc") ? " Part of you was thrilled, which you may or may not let show." : ""));   // S494k
			SKSE::log::info("{} approach G3 escaped: {} broke free of {} -- S494g", kTag, NameOf(F->to), NameOf(F->from));
			Clear("the target broke free of the seize");
		}

		void SeizeWon(double now)
		{
			StageEvent(std::format("{} overpowers {}.", NameOf(F->from), NameOf(F->to)));
			if (Setting("appr.narrate") >= 0.5f)
				TurnsNarrate(std::format("{} overpowers {}.", NameOf(F->from), NameOf(F->to)));
			SKSE::log::info("{} approach G3 won: {} overpowered {}; Baka's escalate window follows -- S494g", kTag, NameOf(F->from), NameOf(F->to));
			Clear("the seize won (Baka's escalate window)");
		}

		// S489: together: hold the NPCs, face each other, then the opener
		void Arrive(double now)
		{
			auto* t = Get(F->to);
			if (!t || !Free(t) || Menus()) return Clear("the target is busy");
			if (!F->arrived) {
				F->arrived = true;
				Hold(F->from);
				Hold(F->to);
				Face(F->from, F->to);
				Face(F->to, F->from);
				// S494j (the user): a line or narration cued for the pair during the walk finishes before the next stage, up to 2 lines
				std::string who;
				F->settling = true;
				F->settleFrom = now;
				F->settleBase = TurnsLinesStartedFor(F->from, F->to);
				F->settleBusy0 = TurnsBusyFor(now, F->from, F->to, who);
				SKSE::log::info("{} approach walk-over: arrived; {} -- S494j", kTag,
					F->settleBusy0 ? "waiting for the pair's line(s) to finish (up to 2): " + who : std::string("nothing of the pair's is playing"));
			}
			Settle(now);
		}

		// S494j: the next stage once the pair's walk-over line(s) are done: nothing of theirs (or the narrator's) being written
		// or played, or a second line has started (it finishes; what is queued behind it is dropped by the opener), or 30 s
		void Settle(double now)
		{
			if (!F->settling) return;
			std::string who;
			const bool busy = TurnsBusyFor(now, F->from, F->to, who);
			const int n = (F->settleBusy0 ? 1 : 0) + TurnsLinesStartedFor(F->from, F->to) - F->settleBase;
			const double waited = now - F->settleFrom;
			if (busy && n < 2 && waited < kSettleCap) return;
			F->settling = false;
			SKSE::log::info("{} approach walk-over lines done: {} ({} line(s), {:.1f} s) -- S494j", kTag,
				!busy ? "the pair is quiet" : n >= 2 ? "the second line is playing; it finishes, the rest is dropped" : "30 s cap", n, waited);
			if (F->aggr) return Seize(now);   // S494g
			SendOpener(now);
		}

		json DecisionCtx(RE::Actor* a, RE::Actor* t, const std::string& a_why, const std::string& a_ties)
		{
			int arousal = 0;
			ArousalColumn(a->GetFormID(), arousal);
			json ctx{ { "approacherId", F->from }, { "targetId", F->to }, { "targetName", NameOf(t) }, { "targetIsPlayer", t->IsPlayerRef() },
				{ "arousal", arousal }, { "ties", a_ties }, { "kinks", KinkText(F->from) }, { "place", PlaceText(a) }, { "public", PublicHere(a) },
				{ "timeOfDay", TimeText() }, { "nearby", Nearby(a, t) }, { "targetState", "" }, { "reasons", a_why }, { "ordered", F->manual } };
			// S494m (D-DT150): committed elsewhere is context, never a filter (draft text)
			ctx["nature"] = NatureText(F->from, false);   // S543: for the manner question
			ctx["standing"] = CommitStanding(a, t);
			ctx["targetStanding"] = CommitStanding(t, a);
			const auto& f = FactsOf(F->to);
			std::string state;
			if (!f.mark.empty()) state = "a tattoo: " + f.mark;
			if (f.cum) state += (state.empty() ? "" : "; ") + std::string("cum on them") + (f.cumPlaces.empty() ? "" : " (" + f.cumPlaces.front() + ")");
			ctx["targetState"] = state;
			ctx["methods"] = json::array();   // S485 (DT-6b, 8.2): the opener methods allowed for this approacher, Explicit suggestion first
			auto ms = Eligible("opener", a, t);
			const auto fits = [&](const Method& m) -> std::string {   // S494 (the user): the gestures tied to a kink
				if (m.tag == "oral" && HasKink(F->from, "oral")) return "their taste for oral";
				if (m.tag == "anal" && HasKink(F->from, "anal")) return "their taste for anal";
				if ((m.tag == "cowgirl" || m.tag == "vaginal") && HasKink(F->from, "breeding")) return "their wish to breed";
				return {};
			};
			// S518 (the S517c run; user: "Loosen the randomness"): a fresh random order each time, the openers used last at the
			// end; one explicit gesture at most is marked preferred (a random one, not a recent one); a kink stays a "suits"
			// note and no longer sorts anything first
			std::shuffle(ms.begin(), ms.end(), Rng());
			std::stable_partition(ms.begin(), ms.end(), [](const Method& m) { return !RecentOpener(m.id); });
			std::vector<std::size_t> expl;
			for (std::size_t i = 0; i < ms.size(); ++i)
				if (ms[i].flags.find('x') != std::string::npos && !RecentOpener(ms[i].id)) expl.push_back(i);
			const std::size_t pref = expl.empty() ? ms.size() : expl[std::uniform_int_distribution<std::size_t>(0, expl.size() - 1)(Rng())];
			std::string order;
			for (std::size_t i = 0; i < ms.size(); ++i) {
				const auto& m = ms[i];
				ctx["methods"].push_back({ { "key", m.id }, { "text", m.label }, { "preferred", i == pref }, { "fits", RecentOpener(m.id) ? std::string{} : fits(m) } });
				order += (order.empty() ? "" : ",") + m.id + (i == pref ? "*" : "");
			}
			SKSE::log::info("{} approach openers offered: {} (* preferred) -- S518", kTag, order);
			return ctx;
		}

		void Decide(double now, const std::string& a_why, const std::string& a_ties)
		{
			auto* a = Get(F->from);
			auto* t = Get(F->to);
			F->why = a_why;
			F->ties = a_ties;
			if (F->aggr) {   // S542 (AG-2's question): force is asked as force; a no goes on to the ordinary question
				int arousal = 0;
				ArousalColumn(a->GetFormID(), arousal);
				const auto talk = LatelySaid(F->from, F->to);
				const json ctx{ { "approacherId", F->from }, { "targetId", F->to }, { "targetName", NameOf(t) }, { "targetIsPlayer", t->IsPlayerRef() },
					{ "arousal", arousal }, { "ties", a_ties }, { "kinks", KinkText(F->from) }, { "place", PlaceText(a) }, { "public", PublicHere(a) },
					{ "timeOfDay", TimeText() }, { "nearby", Nearby(a, t) }, { "standing", CommitStanding(a, t) }, { "talk", talk } };
				SKSE::log::info("{} approach force question: {} -> {} (ties '{}', {} characters of talk) -- S542", kTag, NameOf(a), NameOf(t), a_ties, talk.size());
				if (!Ask("ded_dirty_talk/approach_force", ctx, "force")) return Clear("the force decision was not sent");
				return Stage_(Stage::Deciding, now);
			}
			if (!Ask("ded_dirty_talk/approach", DecisionCtx(a, t, a_why, a_ties), "approach")) return Clear("the decision was not sent");
			Stage_(Stage::Deciding, now);
		}

		void Popup_(const Reply& r, double now)
		{
			const int b = std::atoi(r.error.c_str());
			const std::string what = r.answer;
			F->popup.clear();
			SKSE::log::info("{} approach popup '{}' -> button {} -- S486", kTag, what, b);
			if (b == 255) return Clear("the popup could not be shown");
			if (what == "ask") {   // "NPCs may approach you": Ask first
				if (b != 0) return Clear("the player said no beforehand");
				return StartWalk(now);
			}
			if (what == "answer") {   // the player's answer by popup (D-DT102)
				if (b == 0) {
					F->reply = "(accepts the attentions)";
					Say(F->to, F->from, std::format("{} accepts {}'s advance.", NameOf(F->to), NameOf(F->from)));   // S490: appr.pcvoiceto
					return Accepted(now);
				}
				if (b == 1) {
					F->reply = "(rejects the imprudent advance)";
					Say(F->to, F->from, std::format("{} turns down {}'s advance.", NameOf(F->to), NameOf(F->from)));   // S490: appr.pcvoiceto
					Say(F->from, F->to, std::format("{} turns down {}'s advance.", NameOf(F->to), NameOf(F->from)));
					return OnRefused(now, false);
				}
				return Clear("rejected silently");   // as if it never happened; the cooldowns still count
			}
			const std::string pick = b >= 0 && b < static_cast<int>(F->options.size()) ? F->options[b] : std::string("-");
			if (what == "p_open" && pick == "+seize") {   // S494g
				F->options.clear();
				std::vector<std::string> buttons;
				for (const auto& m : Seizes(Get(F->from), Get(F->to))) {
					buttons.push_back(m.name);
					F->options.push_back(m.id);
				}
				buttons.push_back("Never mind");
				F->options.push_back("-");
				if (!Box("p_seize", std::format("How do you take {}?", NameOf(F->to)), buttons, static_cast<int>(buttons.size()) - 1)) return Clear("no popup");
				return Stage_(Stage::Popup, now);
			}
			if (what == "p_seize") {
				if (pick == "-" || pick.empty()) return Clear("the player changed their mind");
				F->aggr = true;
				F->seizeId = pick;
				SKSE::log::info("{} approach: the player takes {} by force ({}) -- S494g", kTag, NameOf(F->to), pick);
				return Seize(now);
			}
			if (what == "seized") {   // D-DT131: Baka's Ask
				SKSE::log::info("{} approach seized popup -> {} -- S494g", kTag, b == 0 ? "struggle" : b == 1 ? "submit" : "shove them off");
				if (b == 0) {
					F->consent = true;
					return RunSeize(now);
				}
				if (b == 1) {   // submitting: no struggle; the scene follows
					SayPlayer(F->from, std::format("{} stops resisting {}.", NameOf(F->to), NameOf(F->from)));
					F->forced = true;
					F->yesDone = true;
					F->scenePicked = true;
					return StartScene(now);
				}
				return SeizeEscaped(now);
			}
			if (what == "p_open") {
				if (pick == "-") return Clear("the player changed their mind");
				F->muse = "opener";
				F->method = pick;
				F->tag = pick.empty() ? std::string{} : (Find(pick, "opener") ? MethodTag(*Find(pick, "opener")) : std::string{});   // S518
				F->tagFrom = pick;
				NoteOpener(pick);
				SendOpener(now);
				F->listenFrom = now;
				if (Setting("appr.seduce") >= 0.5f) {   // S494 (D-DT119): the player and the target talk first, then the decision
					Stage_(Stage::Seduce, now);
					AStage(2, now);
					F->pcLines = F->tLines = 0;
					F->lastPc = F->lastT = F->tAnswered = F->pcPrompted = 0.0;
					F->exchange.clear();
					SKSE::log::info("{} approach seduction: {} lines each, then the decision (difficulty {}) -- S494", kTag,
						std::clamp(static_cast<int>(Setting("appr.seducelines")), 1, 10), static_cast<int>(Setting("appr.difficulty")));
					return;
				}
				Stage_(Stage::Reply, now);   // the player's words, if any, come within the answer time
				return;
			}
			if (what == "p_react") {
				if (pick.empty()) {
					Say(F->from, F->to, std::format("{} takes {}'s answer and lets it go.", NameOf(F->from), NameOf(F->to)));   // S490: appr.pcvoice
					return Clear("the player accepted the refusal");
				}
				++F->attempt;
				F->refused = false;
				F->reply.clear();
				if (pick == "+retry") return PlayerPickOpener(now);
				if (pick == "+force") {   // S494e: Baka's struggle with its own ending (the downed state on a win)
					if (auto s = Find("Struggle", "forced")) {
						Method m = *s;
						m.id = "ForceIssue";
						F->forceIssue = true;
						F->forced = false;
						SKSE::log::info("{} approach: the player forces the issue with {} (a Baka struggle, its own ending) -- S494e", kTag, NameOf(F->to));
						Stage_(Stage::Forced, now);
						return RunMethod(m, now);
					}
					return Clear("no struggle method");
				}
				if (auto m = Find(pick, "forced")) {
					F->forced = false;
					Stage_(Stage::Forced, now);
					return RunMethod(*m, now);
				}
				return Clear("no such method");
			}
			if (what == "scene") {   // S494c (F6)
				F->direct = b == 0;
				SKSE::log::info("{} approach scene popup -> {} -- S494c", kTag, F->direct ? "the scene of the type" : "the usual scene popup");
				return StartScene(now);
			}
			if (what == "p_fore") {
				F->yesDone = true;
				if (auto m = pick.empty() ? std::nullopt : Find(pick, "yes")) {
					Stage_(Stage::Scene, now);
					return RunMethod(*m, now);
				}
				return StartScene(now);
			}
		}

		void Answer_(const Reply& r, double now)
		{
			if (!r.ok) {
				if (r.error == "no_decisions_route") {
					if (!g_noRouteLogged) SKSE::log::info("{} approaches: SkyrimNet has no decision model set up; no approaches (D-DT28) -- S484", kTag);
					g_noRouteLogged = true;
				} else {
					SKSE::log::info("{} approach decision {} failed: {} -- S484", kTag, r.kind, r.error);
				}
				return Clear("decision failed");
			}
			const std::string bare = r.kind == "reply" ? Picked(r, "answer", Trim(r.answer)) : r.kind == "refused" ? Picked(r, "next", Trim(r.answer)) : Trim(r.answer);
			const std::string ans = Lower(bare);   // rule 9; S543: two questions, read by id
			if (r.kind == "popup") return Popup_(r, now);
			if (r.kind == "force" && F->stage == Stage::Deciding) {   // S542
				bool yes = ans == "true" || ans == "yes";
				try {
					const auto j = json::parse(r.json.empty() ? "{}" : r.json);
					if (j.is_object() && j.contains("answers") && j["answers"].is_object() && j["answers"].contains("force") && j["answers"]["force"].is_object()) {
						const auto& q = j["answers"]["force"];
						if (q.contains("noul") && q["noul"].is_number()) yes = q["noul"].get<float>() >= 0.5f;
						else if (q.contains("noul") && q["noul"].is_boolean()) yes = q["noul"].get<bool>();
						else if (q.contains("choice") && q["choice"].is_string()) yes = Lower(Trim(q["choice"].get<std::string>())) == "yes";
					}
				} catch (...) {
				}
				auto* a = Get(F->from);
				auto* t = Get(F->to);
				if (!a || !t || !FreeWhy(a).empty()) return Clear("no longer free");
				std::string held = yes ? TieForbids(a, t) : std::string{};   // asked again: things may have changed meanwhile
				if (yes && held.empty() && F->to == kPlayer && TalkingWithPlayer(F->from)) held = "talking with the player";
				const auto ss = yes && held.empty() ? Seizes(a, t) : std::vector<Method>{};
				SKSE::log::info("{} approach force decision {} -> {}: {}{} -- S542", kTag, NameOf(a), NameOf(t), yes ? "yes" : "no",
					!held.empty() ? ", held back (" + held + ")" : yes && ss.empty() ? ", no seize method" : "");
				if (ss.empty()) {
					F->aggr = false;
					return Decide(now, std::string(F->why), std::string(F->ties));
				}
				F->seizeId = ss[std::uniform_int_distribution<std::size_t>(0, ss.size() - 1)(Rng())].id;
				return StartWalk(now);
			}
			if (r.kind == "approach" && F->stage == Stage::Deciding) {
				// S485: read by question id (the method question makes two); the bare answer stays the fallback
				bool yes = ans == "true" || ans == "yes";
				std::string method;
				try {
					const auto j = json::parse(r.json.empty() ? "{}" : r.json);
					if (j.is_object() && j.contains("answers") && j["answers"].is_object()) {
						const auto& an = j["answers"];
						if (an.contains("approach") && an["approach"].is_object()) {
							const auto& q = an["approach"];
							if (q.contains("noul") && q["noul"].is_number()) yes = q["noul"].get<float>() >= 0.5f;
							else if (q.contains("noul") && q["noul"].is_boolean()) yes = q["noul"].get<bool>();
							else if (q.contains("choice") && q["choice"].is_string()) yes = Lower(Trim(q["choice"].get<std::string>())) == "yes";
						}
						if (an.contains("method") && an["method"].is_object()) method = Trim(an["method"].value("choice", std::string{}));   // rule 9
					}
				} catch (...) {
				}
				F->mannerFrom = Lower(Picked(r, "manner"));
				SKSE::log::info("{} approach manner of {}: {}{} -- S543", kTag, NameOf(F->from), F->mannerFrom.empty() ? std::string("no answer") : F->mannerFrom,
					MannerClause(MannerFor::Approach, F->mannerFrom, F->from));
				const auto m = method.empty() || Lower(method) == "words" ? std::nullopt : Find(method, "opener");
				F->method = m ? m->id : std::string{};
				F->muse = "opener";
				F->tag = m ? MethodTag(*m) : std::string{};   // S518
				F->tagFrom = m ? m->id : std::string{};
				if (m) {
					NoteOpener(m->id);
					SKSE::log::info("{} approach opener {} picked (scene type '{}'); last openers kept back -- S518", kTag, m->id, F->tag);
				}
				if (F->manual) yes = true;   // S486 (D-DT96): ordered; the decision picks only the method
				SKSE::log::info("{} approach {} -> {} score={} -> decision {} method={}{} -- S486", kTag, NameOf(F->from), NameOf(F->to), F->score, yes ? "yes" : "no",
					m ? m->id : std::string("words"), F->manual ? " (manual)" : "");
				if (!yes) return Clear("decided not to");
				if (!FreeWhy(Get(F->from), !F->manual).empty() || !Get(F->to)) return Clear("no longer free");
				if (F->to == kPlayer && !F->manual && !F->aggr && static_cast<int>(Setting("appr.pc")) == 1) {   // S486 (D-DT101): Ask first (S494g: Baka's policy for a seize)
					if (!Box("ask", std::format("{} wants to approach you. Let them?", NameOf(F->from)), { "Let them", "Not now" }, 1)) return Clear("no popup");
					return Stage_(Stage::Asking, now);
				}
				return StartWalk(now);
			}
			if (r.kind == "walk" && F->stage == Stage::Walking && !F->arrived) {   // S494j: not once there
				if (r.error != std::to_string(F->walkSeq)) return;   // an older walk call
				auto* a = Get(F->from);
				auto* t = Get(F->to);
				if (!a || !t) return Clear("an actor is gone");
				const float d = a->GetPosition().GetDistance(t->GetPosition());
				SKSE::log::info("{} approach walk {}: {:.0f} units apart -- S489", kTag, r.answer, d);
				if (d <= kArriveAt) return Arrive(now);
				if (r.answer == "teleported") return Clear("not together even after the teleport");
				if (r.answer == "failed" && ++F->walkFails >= 3) return Teleport("the walk failed three times");
				if (now - F->walkStart >= kWalkFor) return Teleport("the walk timed out");
				if (now - F->progressAt >= kStuckFor) return Teleport("no progress");   // S494j
				return Walk();   // the target moved on: follow
			}
			if (r.kind == "reply" && F->stage == Stage::Judging) {
				F->mannerTo = Lower(Picked(r, "manner"));
				SKSE::log::info("{} approach reply {} attempt={} manner={} -- S484 S543", kTag, ans, F->attempt, F->mannerTo.empty() ? std::string("-") : F->mannerTo);
				if (ans == "accepted") {
					if (F->to != kPlayer) Say(F->to, F->from, std::format("{} says yes to {}'s advance{}.", NameOf(F->to), NameOf(F->from), MannerClause(MannerFor::Yes, F->mannerTo, F->to)));
					return Accepted(now);
				}
				if (F->to != kPlayer && ans == "refused") Say(F->to, F->from, std::format("{} turns {}'s advance down{}.", NameOf(F->to), NameOf(F->from), MannerClause(MannerFor::No, F->mannerTo, F->to)));
				return OnRefused(now, ans != "refused");
			}
			if (r.kind == "own") {   // S534: the own start came back: "none" = nothing started, "refused" = a guard
				if (F->stage == Stage::Confirm) Clear(ans == "refused" ? "the own start was refused" : "the own start started nothing");
				return;
			}
			if (r.kind == "method") {   // S485 (DT-6b): an owner's answer
				F->mpending = false;
				F->mresult = ans;
				SKSE::log::info("{} approach method {} ({}) -> {} -- S485", kTag, F->method, F->muse, ans);
				if (ans == "failed" && !F->voice.empty()) {   // S494c (F1)
					F->voice.clear();
					SKSE::log::info("{} approach method {} did not play; its line is not said -- S494c", kTag, F->method);
				}
				if (ans == "scene_started") return Stage_(Stage::Confirm, now);   // S489: Baka started it; wait for it to show
				if (F->stage == Stage::Handoff && ans == "refused") {   // S534 (part C): a guard of Baka's said no: it must not start
					SKSE::log::info("{} approach own start: refused by Baka, nothing started -- S534", kTag);
					return Clear("Baka refused the scene");
				}
				if (F->stage == Stage::Handoff) return OwnScene("Baka failed");   // Baka's hand-off did not start one
				// S486 (D-DT99): the one on the receiving end reacts, in their own voice
				if (Setting("appr.quiet") >= 0.5f && (F->muse == "yes" || F->muse == "forced") && F->to != kPlayer && ans != "failed")
					if (auto m = Find(F->method, F->muse.c_str()))
						Say(F->to, F->from, std::format("{} {}, and {} answers it out loud.", NameOf(F->from), m->label, NameOf(F->to)),
							TargetKinkHint(F->to, F->aggr || F->forced));   // S494k
				if (F->aggr && F->stage == Stage::Forced) {   // S494g (8.9.3 G2..G3)
					if (ans == "won") return SeizeWon(now);
					if (ans == "escaped") return SeizeEscaped(now);
					if (ans == "done") {   // a forced kiss / a grab not escaped: the scene, through Baka's hand-off (forced)
						SKSE::log::info("{} approach G3 won: {} was not escaped; an aggressive scene -- S494g", kTag, F->method);
						F->forced = true;
						F->yesDone = true;
						F->scenePicked = true;
						return StartScene(now);
					}
					return Clear("the seize did not run");
				}
				if (F->forceIssue && (ans == "won" || ans == "escaped" || ans == "failed")) {   // S494e (the user)
					F->refused = true;
					if (ans == "won") {
						SKSE::log::info("{} approach forced issue: the player won; {} is in Baka's downed state, the approach ends -- S494e", kTag, NameOf(F->to));
						return Clear("the player won the forced struggle (Baka's downed state)");
					}
					SKSE::log::info("{} approach forced issue: {} ({}); their response -- S494e", kTag, ans == "escaped" ? "the target shook the player off" : "the struggle did not run", NameOf(F->to));
					if (ans == "escaped")
						Say(F->to, F->from, std::format("{} had already said no to {}, who tried force, and has just shaken them off.", NameOf(F->to), NameOf(F->from)),
							" Be angry, scornful, shaken or threatening, as fits who you are.");
					return Clear(ans == "escaped" ? "the target shook the player off" : "the forced struggle did not run");
				}
				if (ans == "won") {   // a struggle / choke / drug won: only the scene follows (D-DT48)
					F->forced = true;
					F->yesDone = true;
					return Stage_(Stage::Scene, now);
				}
				if (F->stage == Stage::Forced) {
					if (ans == "escaped") {
						Say(F->from, F->to, std::format("{} breaks free of {}.", NameOf(F->to), NameOf(F->from)));
						return Clear("the target got away");
					}
					Stage_(Stage::Reply, now);   // the target answers again (D-DT91)
					F->listenFrom = now;
					F->reprompted = false;
				}
				return;
			}
			if (r.kind == "refused" && F->stage == Stage::Refused) {
				const auto letGo = Lower(Picked(r, "manner"));   // S543
				SKSE::log::info("{} approach refused -> {} (takes it: {}) -- S485 S543", kTag, ans, letGo.empty() ? std::string("-") : letGo);
				if (ans == "retry") {
					++F->attempt;
					F->refused = false;
					F->reply.clear();
					PickRetry();   // S485: another way
					return SendOpener(now);
				}
				if (auto m = ans == "accept" ? std::nullopt : Find(bare, "forced"); m && MethodOn(*m) && Setting("appr.forced") >= 0.5f) {   // S485: a forced method
					++F->attempt;
					F->refused = false;
					F->reply.clear();
					F->forced = false;
					Stage_(Stage::Forced, now);
					return RunMethod(*m, now);
				}
				Say(F->from, F->to, std::format("{} takes the no and lets it go{}.", NameOf(F->from), MannerClause(MannerFor::LetGo, letGo, F->from)));
				return Clear("refusal accepted");
			}
		}

		Flight& NewFlight(std::uint32_t a_from, std::uint32_t a_to)
		{
			auto& f = g_flights.emplace_back();
			f.from = a_from;
			f.to = a_to;
			f.ticket = ++g_ticketSeq;
			return f;
		}

		struct Pair { RE::Actor* a; RE::Actor* t; int score; std::string why, ties; bool aggr = false; std::string held; };

		// S489: the drift check: after arriving, the two stay within 6 m, loaded and in the same cell (no doors)
		bool Apart(RE::Actor* a, RE::Actor* t)
		{
			if (!a->Is3DLoaded() || !t->Is3DLoaded()) return true;
			auto* ca = a->GetParentCell();
			auto* ct = t->GetParentCell();
			if (ca != ct && (!ca || !ct || !ca->IsExteriorCell() || !ct->IsExteriorCell())) return true;
			return a->GetPosition().GetDistance(t->GetPosition()) > kDrift;
		}

		// S517: why no approach may start around the player now ("" = none). The area, not the pair: a defeat on the
		// ground (anyone downed in a fight or on a defeat roster), a fight (anyone in combat, or a living enemy of the
		// player), the player in a quest scene, bleeding out, swimming, sneaking or with a weapon out.
		std::string AreaWhy(RE::PlayerCharacter* pc, float a_radius)
		{
			if (auto d = DeDStateWhy(kPlayer); !d.empty()) return "you are " + d;
			if (InQuestScene(pc)) return "you are in a quest scene";
			if (auto* st = pc->AsActorState()) {
				if (st->IsBleedingOut()) return "you are bleeding out";
				if (st->IsSwimming()) return "you are swimming";
				if (st->IsSneaking()) return "you are sneaking";
				if (st->IsWeaponDrawn()) return "your weapon is out";
			}
			const float reach = std::max(a_radius, 2100.0f);
			if (auto* pl = RE::ProcessLists::GetSingleton())
				for (auto& h : pl->highActorHandles) {
					auto o = h.get();
					if (!o || o->IsDead() || o->GetPosition().GetDistance(pc->GetPosition()) > reach) continue;
					if (auto d = DeDDefeatWhy(o->GetFormID()); !d.empty()) return std::format("{} is {}", NameOf(o->GetFormID()), d);
					if (o->IsInCombat()) return std::format("{} is fighting", NameOf(o->GetFormID()));
					if (o->IsHostileToActor(pc) && !o->IsCommandedActor()) return std::format("{} is hostile to you", NameOf(o->GetFormID()));
				}
			return {};
		}

		void Poll(double now)
		{
			auto* pc = RE::PlayerCharacter::GetSingleton();
			if (!pc || Menus() || pc->IsInCombat() || InScene(kPlayer)) return;
			{   // S517: the area guard, logged when its reason changes
				static std::string last;
				const auto why = AreaWhy(pc, 70.0f * std::clamp(Setting("appr.radius"), 5.0f, 50.0f));
				if (why != last) {
					SKSE::log::info("{} approaches {}{} -- S517", kTag, why.empty() ? "may start again" : "held: ", why);
					last = why;
				}
				if (!why.empty()) return;
			}
			const int active = static_cast<int>(std::count_if(g_flights.begin(), g_flights.end(), [](const Flight& f) { return !f.dead && !f.manual; }));
			if (active >= std::clamp(static_cast<int>(Setting("appr.max")), 1, 3)) return;   // S486 (D-DT100)
			const double gap = 60.0 * std::max(0.0f, Setting("appr.gap"));                   // S486 (D-DT93)
			if (now < std::max(g_lastStart, g_lastEnd) + gap) return;
			const float radius = 70.0f * std::clamp(Setting("appr.radius"), 5.0f, 50.0f);   // metres to units
			std::vector<RE::Actor*> cands;
			if (auto* pl = RE::ProcessLists::GetSingleton())
				for (auto& h : pl->highActorHandles) {
					auto a = h.get();
					if (a && Free(a.get()) && !InFlight(a->GetFormID()) && a->GetPosition().GetDistance(pc->GetPosition()) <= radius) cands.push_back(a.get());
				}
			std::vector<RE::Actor*> targets = cands;
			if (Free(pc) && !InFlight(kPlayer)) targets.push_back(pc);
			std::vector<Pair> pairs;
			for (auto* a : cands) {
				if (!Ticked(a, "from")) continue;
				if (auto it = g_fromUntil.find(a->GetFormID()); it != g_fromUntil.end() && now < it->second) continue;
				for (auto* t : targets) {
					if (t == a || !Ticked(t, "to") || !PairOk(a, t) || a->IsHostileToActor(t)) continue;
					if (!OrientOk(a, t)) continue;   // S494i; S494k: by orientation
					if (auto it = g_pairUntil.find(PairKey(a->GetFormID(), t->GetFormID())); it != g_pairUntil.end() && now < it->second) continue;
					if (a->GetPosition().GetDistance(t->GetPosition()) > radius) continue;
					std::string why, ties;
					if (const auto s = Score(a, t, why, ties)) {
						bool aggr = false;   // S494g (D-DT130, D-DT131, D-DT134): very aroused, stronger, a place it may happen, a seize to hand
						std::string held;   // S542
						if (Setting("aggr.on") >= 0.5f && (!t->IsPlayerRef() || g_bakaPolicy.load() != 0)) {
							int ar = 0;
							ArousalColumn(a->GetFormID(), ar);
							if (ar >= static_cast<int>(Setting("aggr.arousal")) && AggrPlaceOk(a)) {   // S542: the ties, the talk, then the strength
								held = TieForbids(a, t);
								if (held.empty() && t->IsPlayerRef() && TalkingWithPlayer(a->GetFormID())) held = "talking with the player";
								if (held.empty() && !Stronger(a, t)) held = "does not feel stronger";
								aggr = held.empty() && !Seizes(a, t).empty();
							}
						}
						pairs.push_back({ a, t, *s, why, ties, aggr, held });
					}
				}
			}
			if (pairs.empty()) return;
			// S486 (D-DT92): the top 3, drawn lightly weighted by score (the best at most 1.5 times the third's chance)
			std::sort(pairs.begin(), pairs.end(), [](const Pair& x, const Pair& y) { return x.score > y.score; });
			if (pairs.size() > 3) pairs.resize(3);
			const int lo = pairs.back().score, hi = pairs.front().score;
			std::vector<double> w;
			for (const auto& p : pairs) w.push_back(1.0 + 0.5 * (hi > lo ? static_cast<double>(p.score - lo) / (hi - lo) : 0.0));
			const auto& pick = pairs[std::discrete_distribution<std::size_t>(w.begin(), w.end())(Rng())];
			std::string top;
			for (const auto& p : pairs) top += std::format("{}{}->{} {}", top.empty() ? "" : ", ", NameOf(p.a), NameOf(p.t), p.score);
			auto& f = NewFlight(pick.a->GetFormID(), pick.t->GetFormID());
			Use u(f);
			F->score = pick.score;
			F->aggr = pick.aggr;
			if (F->aggr) SKSE::log::info("{} approach candidate {} -> {}: the aggressive flavor (very aroused, stronger, the place allows it) -- S494g", kTag, NameOf(pick.a), NameOf(pick.t));
			if (!pick.held.empty()) SKSE::log::info("{} approach candidate {} -> {}: no force ({}) -- S542", kTag, NameOf(pick.a), NameOf(pick.t), pick.held);
			SKSE::log::info("{} approach candidate {} -> {} score={} drawn from [{}]{} -- S486", kTag, NameOf(pick.a), NameOf(pick.t), pick.score, top,
				pick.why.empty() ? "" : "; " + pick.why);
			if (Setting("appr.pc") < 0.5f && F->to == kPlayer) return Clear("the player may not be approached");
			Decide(now, pick.why, pick.ties);
		}

		void Tick(double now, Flight& fl)
		{
			Use u(fl);
			auto* a = Get(F->from);
			auto* t = Get(F->to);
			if (!a || !t || a->IsDead() || t->IsDead() || a->IsInCombat() || t->IsInCombat() || InScene(F->from) || InScene(F->to)) {
				if ((F->stage == Stage::Scene || F->stage == Stage::Confirm || F->stage == Stage::Handoff) && (InScene(F->from) || InScene(F->to))) {
					// S534: a hug or a dance is someone else's scene, not the one waited for. Its type is read a moment after the start
					const auto lf = LookAt(F->from), lt = LookAt(F->to);
					if (lf.soft || lt.soft) {
						SceneHas(lf.soft ? F->from : F->to, lf.soft ? F->from : F->to);
						return Clear("another scene took them");
					}
					if (lf.unread || lt.unread) {
						if (F->sceneSeen <= 0.0) F->sceneSeen = now;
						if (now - F->sceneSeen < 8.0) return;
					}
					SKSE::log::info("{} approach scene confirmed: {} + {} -- S489", kTag, NameOf(F->from), NameOf(F->to));
					return Clear("scene");
				}
				if (a && t && (InScene(F->from) || InScene(F->to))) {   // S490: someone else's scene got one of them
					SKSE::log::info("{} approach: another scene took {} before the approach's own (at {}) -- S490", kTag,
						InScene(F->from) ? NameOf(F->from) : NameOf(F->to), StageName(F->stage));
					return Clear("another scene took them");
				}
				return Clear("interrupted (gone, dead or in combat)");
			}
			{   // S517: a real defeat (a fight's down or a defeat roster) or a quest scene takes one of the pair: the approach ends.
				// A Baka down from the approach's own won struggle is no defeat here (DeDDefeatWhy), so that scene still follows.
				std::string why;
				for (auto* x : { a, t }) {
					if (why.empty()) why = DeDDefeatWhy(x->GetFormID());
					if (why.empty() && InQuestScene(x, true)) why = "in a quest scene";   // S547: small talk is stopped, the approach goes on
					if (!why.empty()) {
						why = NameOf(x->GetFormID()) + " is " + why;
						break;
					}
				}
				if (!why.empty()) {
					SKSE::log::info("{} approach {} -> {} stopped at {}: {} -- S517", kTag, NameOf(F->from), NameOf(F->to), StageName(F->stage), why);
					return Clear("a defeat or a quest scene took them");
				}
			}
			if (!F->locked.empty() && now - F->lockAt >= 5.0) Lock(now);   // S490
			{   // S494 (8.8.2): the stage's lines: the pair (the player when the LLM voices them) and the onlookers near
				std::vector<Said> got;
				{
					std::lock_guard lk(g_lx);
					for (const auto& x : g_said)
						if (x.t > F->heardTo) got.push_back(x);
				}
				for (const auto& x : got) {
					F->heardTo = std::max(F->heardTo, x.t);
					const bool pair = x.who == F->from || x.who == F->to;
					if (x.who == kPlayer && pair && !PlayerVoiced() && F->stage != Stage::Seduce) continue;
					if (!pair && !NearPair(x.who)) continue;
					++F->lines;
					F->lastHeard = x.t;
					if (F->stage == Stage::Seduce && (x.who == F->from || x.who == F->to)) {   // the exchange
						F->exchange += std::format("{}{}: {}", F->exchange.empty() ? "" : "\n", NameOf(x.who), x.text.substr(0, 300));
						if (x.who == kPlayer) {
							++F->pcLines;
							F->lastPc = x.t;
							if (F->opener.empty()) F->opener = x.text;
						} else {
							++F->tLines;
							F->lastT = x.t;
						}
					}
				}
				if (F->focus && F->astage >= 0 && F->astage != 2 && !F->capped && F->lines >= kStageCap) {   // D-DT115: momentum
					F->capped = true;
					VmCall("SkyrimNetApi", "PurgeDialogue", [](const Answer&) {}, true);
					SKSE::log::info("{} approach stage A{} {}: {} lines, the queued follow-ups are dropped -- S494", kTag, F->astage, kAName[F->astage], F->lines);
				}
			}
			if (F->focus && F->focusSeen > 0.0) {   // S490: others' lines finish; what SkyrimNet queued behind them is dropped
				std::vector<std::uint32_t> others;
				{
					std::lock_guard lk(g_lx);
					for (const auto& [who, ln] : g_lines)
						if (who != F->from && who != F->to && ln.t > F->focusSeen) {
							F->focusSeen = std::max(F->focusSeen, ln.t);
							if (!NearPair(who)) others.push_back(who);   // S494 (8.8.2): only lines off the approach are dropped
						}
				}
				if (!others.empty()) {
					VmCall("SkyrimNetApi", "PurgeDialogue", [](const Answer&) {}, true);
					SKSE::log::info("{} approach focus: {}'s line finishes, SkyrimNet's queued follow-ups are dropped -- S490", kTag, NameOf(others.front()));
				}
			}
			const double in = now - F->since;
			if (!F->voice.empty() && now >= F->voiceAt) {   // S494c (F1): the action did not report a refusal: say its line
				if (F->voiceTicket == F->mticket && F->mresult != "failed") Say(F->from, F->to, F->voice);
				F->voice.clear();
			}
			// S494c (the user, F4): already within reach while the walk call has not answered (Ronja stood in front of Karlac)
			if (F->stage == Stage::Walking && !F->arrived && a->GetPosition().GetDistance(t->GetPosition()) <= kArriveAt) {
				SKSE::log::info("{} approach walk {} -> {}: within reach ({:.0f} units) before the walk call answered -- S494c", kTag, NameOf(a), NameOf(t),
					a->GetPosition().GetDistance(t->GetPosition()));
				return Arrive(now);
			}
			// S494 (8.8.2): silence while an action runs: the target first, then an onlooker with a stake
			if ((F->mpending && (F->stage == Stage::Reply || F->stage == Stage::Scene)) || F->stage == Stage::Forced) {
				const double silence = std::clamp(Setting("turn.silence"), 2.0f, 30.0f) + 4.0;
				if (F->lines < kStageCap && F->nudges < 2 && now - F->lastHeard > silence && !TurnsAudioBusy(now)) {
					RE::Actor* who = nullptr;
					if (F->nudges == 0 && (F->to != kPlayer || PlayerVoiced())) {
						who = t;
						Say(F->to, F->from, std::format("{} is still at it, and {} answers it out loud.", NameOf(a), NameOf(t)),
							TargetKinkHint(F->to, F->aggr || F->forced));   // S494k
					} else if (Setting("appr.onlookers") >= 0.5f) {
						if ((who = StakeOnlooker()))
							Say(who->GetFormID(), F->from, std::format("{} sees what {} is doing with {} and has something to say about it.", NameOf(who), NameOf(a), NameOf(t)));
					}
					++F->nudges;
					F->lastHeard = now;
					if (who) SKSE::log::info("{} approach turn -> {} ({}) after {:.0f} s of silence -- S494", kTag, NameOf(who), who == t ? "target" : "onlooker with a stake", silence);
				}
			}
			// S489: the drift check (not while walking, deciding, or once the scene is starting)
			const bool together = F->stage == Stage::Opener || F->stage == Stage::Reply || F->stage == Stage::Judging || F->stage == Stage::Refused ||
			                      F->stage == Stage::Popup || F->stage == Stage::Forced || F->stage == Stage::Scene || F->stage == Stage::Seduce;
			if (F->arrived && together && Apart(a, t)) {
				if (F->to == kPlayer) {   // the player walked off from an NPC's advance: a no (the user, S489)
					SKSE::log::info("{} approach: the player walked away from {} -> a no -- S489", kTag, NameOf(a));
					Say(F->from, F->to, std::format("{} watches {} walk away and lets it go.", NameOf(F->from), NameOf(F->to)));
					return Clear("the player walked away (a no)");
				}
				SKSE::log::info("{} approach: {} and {} drifted apart ({:.0f} units, or a door) -- S489", kTag, NameOf(a), NameOf(t),
					a->GetPosition().GetDistance(t->GetPosition()));
				return Clear(F->from == kPlayer ? "the player walked away" : "drifted apart");
			}
			switch (F->stage) {
			case Stage::Deciding:
			case Stage::Judging:
			case Stage::Refused:
				if (in > 45.0) Clear("no answer in 45 s");
				break;
			case Stage::Asking:
			case Stage::Popup:
				if (BoxWaiting()) {   // S511: the popup itself has not opened yet - its answer clock starts when it does
					F->since = now;
					break;
				}
				if (in > 120.0) Clear("no popup answer in 120 s");
				break;
			case Stage::Forced:
			case Stage::Handoff:   // S485: the owner did not answer
				if (in > 90.0) {
					F->mpending = false;
					SKSE::log::info("{} approach method {} gave no answer in 90 s -- S485", kTag, F->method);
					if (F->stage == Stage::Handoff) return OwnScene("Baka silent");
					if (F->aggr) return Clear("the seize gave no answer");   // S494g
					Stage_(Stage::Reply, now);
					F->listenFrom = now;
				}
				break;
			case Stage::Walking:   // S489: a walk call that never comes back (S490: the teleport has its own clock)
				if (F->arrived) {   // S494j: there; the walk-over's lines finish first
					Settle(now);
					break;
				}
				if (!F->teleported) {   // S494j (the user): the teleport is for a stuck walker only, not a timer
					if (auto* a1 = Get(F->from), *t1 = Get(F->to); a1 && t1) {
						const float d = a1->GetPosition().GetDistance(t1->GetPosition());
						if (d < F->bestDist - kProgress) {
							F->bestDist = d;
							F->progressAt = now;
						}
					}
					if (now - F->progressAt >= kStuckFor) {
						Teleport("no progress");
						break;
					}
				}
				if (!F->teleported && now - F->walkStart > kWalkFor + 15.0) Teleport("no answer from the walk");
				else if (F->teleported && now - F->walkStart > 30.0) Clear("the walk never ended");
				break;
			case Stage::Confirm:
				if (in > 20.0) {
					SKSE::log::info("{} approach: the scene did not start within 20 s ({} + {}) -- S489", kTag, NameOf(F->from), NameOf(F->to));
					Clear("the scene did not start");
				}
				break;
			case Stage::Opener: {   // wait for the approacher's line
				if (F->openerAt <= 0.0) {
					std::lock_guard lk(g_lx);
					if (auto it = g_lines.find(F->from); it != g_lines.end() && it->second.t >= F->since) {
						F->opener = it->second.text;
						g_lines.erase(F->from);
						F->openerAt = now;   // S506: the words are in; the answer waits until they have been spoken
						F->openerHeard = false;
					} else if (in > 25.0) {
						F->opener.clear();
						F->stage = Stage::Reply;
						F->since = now;
					}
					break;
				}
				// S506 (a tester: "Mikael approached me, and I got dialogue before the first pop-up, but not the second" - the
				// second attempt's line was written 1.5 s before the pop-up and voiced only after it): the reply stage (and its
				// pop-up) starts once the approacher's voice has played - their line seen playing and then quiet, or no voice
				// seen within 6 s (no voice for it), or 20 s at most
				std::string who;
				const bool busy = TurnsBusyFor(now, F->from, F->from, who);
				if (busy) F->openerHeard = true;
				const double since = now - F->openerAt;
				const bool done = (F->openerHeard && !busy) || (!F->openerHeard && since > 6.0) || since > 20.0;
				if (!done) break;
				SKSE::log::info("{} approach opener spoken (attempt {}): {} after {:.1f} s; the answer comes now -- S506", kTag, F->attempt,
					F->openerHeard && !busy ? "the voice finished" : (!F->openerHeard ? "no voice seen" : "20 s cap"), since);
				F->openerAt = 0.0;
				F->stage = Stage::Reply;
				F->since = now;
				break;
			}
			case Stage::Reply: {
				if (F->mpending) {   // S485: the answer comes after the method (a hug, a struggle) is over
					if (now - F->msent < 90.0) {
						F->since = now;
						break;
					}
					F->mpending = false;
				}
				if (F->mresult == "escaped") {   // the target got out of the approacher's opener: a no
					F->mresult.clear();
					F->reply.clear();
					return OnRefused(now, false);
				}
				if (F->from == kPlayer) {   // S486: the player approached: their words (if any) count as the opener
					const double wait = std::max(PlayerVoiced() ? 20.0 : 0.0, static_cast<double>(std::clamp(Setting("appr.reply"), 4.0f, 30.0f)));   // S490
					std::optional<std::string> said;
					{
						std::lock_guard lk(g_lx);
						if (auto it = g_lines.find(kPlayer); it != g_lines.end() && it->second.t >= F->listenFrom - 1.0) said = it->second.text;
					}
					if (said || in > wait) {
						F->opener = said ? *said : std::string{};
						return Judge(now);
					}
					break;
				}
				if (F->to != kPlayer) return Judge(now);   // an NPC target decides at once
				if (Setting("appr.popup") >= 0.5f) {       // S486 (D-DT102): the answer popup
					if (!Box("answer",
							std::format("{} is making a pass at you.\n\nReject silently: *silently stops whole approach process*", NameOf(F->from)),
							{ "Accept the attentions", "Reject the imprudent advance", "Reject silently" }, 2))
						return Clear("no popup");
					return Stage_(Stage::Popup, now);
				}
				if (PlayerVoiced() && !F->pcAsked) {   // S490 (appr.pcvoiceto): the LLM answers for the player
					F->pcAsked = true;
					F->listenFrom = now;
					F->since = now;
					SayPlayer(F->from, std::format("{} has just made a pass at {} and waits for a yes or a no.", NameOf(F->from), NameOf(F->to)));
					break;
				}
				// the player's voice: the opener's audio (about 15 characters a second) plus the pause (D-DT38)
				const double wait = std::max(F->pcAsked ? 20.0 : 0.0, std::clamp(Setting("appr.reply"), 4.0f, 30.0f) +
					(F->reprompted ? 6.0 : std::min(20.0, static_cast<double>(F->opener.size()) / 15.0)));
				std::optional<std::string> said;
				{
					std::lock_guard lk(g_lx);
					if (auto it = g_lines.find(kPlayer); it != g_lines.end() && it->second.t >= F->listenFrom - 1.0) said = it->second.text;
				}
				if (said) {
					F->reply = *said;
					return Judge(now);
				}
				if (in > wait) {
					if (!F->reprompted) {   // S486 (D-DT102): asked once, out loud
						F->reprompted = true;
						F->since = now;
						Say(F->from, F->to, std::format("{} is still waiting for {}'s answer and asks for it.", NameOf(F->from), NameOf(F->to)),
							" Something like: well, what do you say?");
						SKSE::log::info("{} approach reply: no answer in {:.0f} s, asked again -- S486", kTag, wait);
						break;
					}
					F->reply.clear();
					SKSE::log::info("{} approach reply: the player said nothing after the second ask -- S486", kTag);
					return Judge(now);
				}
				break;
			}
			case Stage::Seduce: {   // S494 (D-DT119, D-DT124): the player leads; lines each, then the decision
				if (F->mpending && now - F->msent < 90.0) break;   // the opener's action first
				const int n = std::clamp(static_cast<int>(Setting("appr.seducelines")), 1, 10);
				if ((F->pcLines >= n && F->tLines >= n) || in > std::max(90.0, 40.0 * n)) {
					SKSE::log::info("{} approach seduction over: {} / {} lines{} -> the decision -- S494", kTag, F->pcLines, F->tLines, in > std::max(90.0, 40.0 * n) ? " (timeout)" : "");
					return Judge(now);
				}
				if (TurnsAudioBusy(now)) break;
				if (F->lastPc > F->lastT && F->tAnswered < F->lastPc && now - F->lastPc > 8.0) {   // the target answers the player
					F->tAnswered = F->lastPc;
					Say(F->to, kPlayer, std::format("{} answers {}'s flirting.", NameOf(t), NameOf(a)),
						" Be true to how you feel about it so far.");
				} else if (PlayerVoiced() && F->pcLines < n && F->pcPrompted < std::max(F->lastT, F->since) && now - std::max(F->lastT, F->since) > 6.0) {
					F->pcPrompted = now;
					SayPlayer(F->to, std::format("{} keeps flirting with {}, picking up what they just said.", NameOf(a), NameOf(t)));
				}
				break;
			}
			case Stage::Scene:   // S485: the words first, then the after-a-yes hug / kiss (Baka), then the scene
				if (in < 2.5) break;
				if (!F->mpending && HoldForLine(now)) break;   // S494 (8.8.3): the next action waits for the line playing
				if (F->mpending) {   // S490 (the user): the scene choice only once the foreplay is over or the player ended it
					if (now - F->msent < (F->muse == "yes" ? 120.0 : 90.0)) break;   // S490b (the user): 2 min for the method's own "done", then the scene
					F->mpending = false;
					SKSE::log::info("{} approach: {} gave no end in {} s; the scene goes ahead -- S490", kTag, F->method, F->muse == "yes" ? 120 : 90);
				}
				if (!F->yesDone) {
					if (F->from == kPlayer) return PlayerPickForeplay(now);   // S486: the player picks
					F->yesDone = true;
					const auto ys = Eligible("yes", a, t);
					if (!ys.empty()) return RunMethod(ys[std::uniform_int_distribution<std::size_t>(0, ys.size() - 1)(Rng())], now);
				}
				StartScene(now);
				break;
			default:
				break;
			}
		}

		// ---- S494 (8.8.5): the approach card (draft text, pending-approvals 169). It describes; it never steers. ----
		std::string BuildCard(std::uint32_t a_id)
		{
			auto* me = Get(a_id);
			const bool mine = a_id == F->from;
			auto* other = Get(mine ? F->to : F->from);
			if (!me || !other || me->IsChild() || other->IsChild() || !IsHumanoid(me)) return {};
			const std::string on = NameOf(other);
			std::string out = mine ? std::format("Right now you are making a pass at {}.", on) : std::format("Right now {} is making a pass at you.", on);
			if (F->aggr) {   // S494g (AG-1, draft): the aggressive card's first line; AG-2 brings its own card
				out = mine ? std::format("Right now you are taking {} by force; you did not ask.", on) : std::format("Right now {} is trying to take you by force.", on);
				if (const auto place = PlaceText(me); !place.empty()) out += std::format(" You are {}.", place);
				out += "\nSay it in your own words and voice; never read the card aloud or name its headings.";
				return out;
			}
			static constexpr const char* kWhere[] = { "You are on your way over.", "The opening move.", "You are talking it over.", "The answer is coming.",
				"The answer was yes; it is warming up.", "The answer was no." };
			if (mine) out += std::string(" ") + kWhere[std::clamp(F->astage, 0, 5)];
			else if (F->astage == 4) out += " You said yes; it is warming up.";
			else if (F->astage == 5) out += " You turned them down.";
			if (const auto place = PlaceText(me); !place.empty()) out += std::format(" You are {}{}.", place, PublicHere(me) ? ", where others can see" : "");
			if (const auto watching = Nearby(me, other); !watching.empty()) out += " Around you: " + watching + ".";
			std::string ties = TieText(TiesTo(TiesOf(me), other));
			for (std::size_t p; (p = ties.find("their ")) != std::string::npos;) ties.replace(p, 6, "your ");
			out += ties.empty() ? std::format("\n{} is nobody special to you.", on) : std::format("\nTo you, {} is {}.", on, ties);
			if (const auto k = KinkText(a_id); !k.empty()) out += "\nYour kinks: " + k + ".";
			int arousal = 0;
			const int col = ArousalColumn(a_id, arousal);
			static constexpr const char* kCol[3] = { "barely aroused", "slightly aroused", "fully aroused" };
			out += std::format("\nYour arousal: {} ({} of 100).", kCol[std::clamp(col, 0, 2)], arousal);
			// the reaction pool: light, flirty, never a push toward yes
			struct Pool { const char* what; int weight; std::array<const char*, 3> lines; };
			std::vector<Pool> pools;
			if (mine) {
				pools = { { "playful", 3, { "a playful look that lingers a moment too long", "a teasing compliment with a grin", "a light touch on the arm, testing the water" } },
					{ "bold", HasKink(a_id, "dominant") ? 5 : 2, { "saying plainly what you want", "stepping into their space", "holding their gaze without blinking" } },
					{ "tender", HasKink(a_id, "submissive") ? 4 : 2, { "a soft word about how they look", "a shy smile, then a bolder one", "asking rather than taking" } } };
			} else {
				bool close = false;
				for (const auto* x : TiesTo(TiesOf(me), other)) close = close || IsPartner(x->role) || x->role == Role::Friend;   // S540: not an ex
				pools = { { "welcome", 1 + arousal / 25 + (close ? 3 : 0), { "a warm smile that lets them go on", "leaning in a little", "a flirty answer in kind" } },
					{ "wary", 2 + (PublicHere(me) ? 1 : 0) + (ties.empty() ? 1 : 0), { "a glance around at who might be watching", "a step back to think", "asking what they really want" } },
					{ "cool", 2 + (arousal < 34 ? 2 : 0), { "a polite, flat no", "an unimpressed look", "turning back to what you were doing" } },
					{ "teasing", 2, { "a laugh that neither says yes nor no", "making them work for it", "a tease that turns it aside" } } };
			}
			std::vector<int> w;
			for (const auto& p : pools) w.push_back(std::max(1, p.weight));
			std::discrete_distribution<int> pick(w.begin(), w.end());
			const int i1 = pick(Rng());
			int i2 = pick(Rng());
			for (int n = 0; i2 == i1 && n < 8; ++n) i2 = pick(Rng());
			const auto line = [&](int i) { return pools[i].lines[std::uniform_int_distribution<int>(0, 2)(Rng())]; };
			if (const auto how = mine ? MannerClause(MannerFor::Approach, F->mannerFrom, 0) : std::string{}; !how.empty())   // S543
				out += "\nHow you are going about it: " + how.substr(2) + ".";
			else out += std::format("\nWays you might {} (or none of them): {} ({}); {} ({}).", mine ? "play it" : "react", line(i1), pools[i1].what, line(i2), pools[i2].what);
			if (!mine) out += " A no is as true an answer as a yes; nothing here decides for you.";
			out += "\nKeep it suggestive, not explicit, unless more starts. Say it in your own words and voice; never read the card aloud or name its headings.";
			for (auto& c : out)
				if (c == '{') c = '(';
				else if (c == '}') c = ')';
			return out;
		}

		std::string StartManual(std::uint32_t a_from, std::uint32_t a_to, const char* a_why, double now, int a_ownFw = 0, bool a_ownForced = false)
		{
			auto* a = Get(a_from);
			auto* t = Get(a_to);
			if (!a || !t || a == t) return "Pick two different people.";
			if (a->IsChild() || t->IsChild()) return "Dirty Talk never applies to a child.";   // R0
			SceneHas(a_from, a_to);   // S534: the trace names the scene; FreeWhy below refuses
			for (auto* x : { a, t }) {   // S490: the reason, named
				if (const auto why = FreeWhy(x, false); !why.empty()) return std::format("{} is {} right now.", NameOf(x), why);
				if (const auto busy = FreeWhy(x, true); !busy.empty())
					SKSE::log::info("{} approach ordered although {} is {} (an order goes ahead) -- S490", kTag, NameOf(x), busy);
			}
			for (auto& f : g_flights) {   // S494h (the user: "nobody is"): name the approach in the way
				if (f.dead || (f.from != a_from && f.to != a_from && f.from != a_to && f.to != a_to)) continue;
				if (a_from == kPlayer && f.to == kPlayer && !f.manual) {   // the player's own order takes over an NPC's approach on them
					Use u(f);
					SKSE::log::info("{} approach {} -> {} ({}) cancelled: the player's own order takes over -- S494h", kTag, NameOf(f.from), NameOf(f.to), StageName(f.stage));
					Clear("the player's own order takes over");
					continue;
				}
				SKSE::log::info("{} approach order refused: {} -> {} is still running ({}) -- S494h", kTag, NameOf(f.from), NameOf(f.to), StageName(f.stage));
				return std::format("{} is already approaching {} ({}). Reset all approaches clears it.", NameOf(f.from), NameOf(f.to), StageName(f.stage));
			}
			std::string why, ties;
			if (!Score(a, t, why, ties, false)) return "Not these two: their bond rules it out.";
			if (a_from == kPlayer && a->GetPosition().GetDistance(t->GetPosition()) > kDrift) return "Get closer to them first.";   // S489
			auto& f = NewFlight(a_from, a_to);
			Use u(f);
			F->manual = true;
			F->ownFw = a_ownFw;   // S534: the test order, for this approach only
			F->ownForced = a_ownFw != 0 && a_ownForced;
			if (F->ownFw)
				SKSE::log::info("{} approach test order: own start on {}, forced {} (this approach only) -- S534", kTag, F->ownFw == 1 ? "SexLab" : "OStim", F->ownForced ? 1 : 0);
			Lock(now);   // S490: from the order on
			SKSE::log::info("{} approach ordered ({}): {} -> {} -- S486", kTag, a_why, NameOf(a), NameOf(t));
			if (a_from == kPlayer) {
				StartWalk(now);
				return {};
			}
			Decide(now, why, ties);   // the decision only picks the method; the approach goes ahead
			return {};
		}
	}

	// S494g (D-DT131): the panel's mirror of Baka's player-target setting
	int ApproachBakaPolicy() { return g_bakaPolicy.load(); }
	void ApproachSetBakaPolicy(int a_value)
	{
		g_bakaPolicy = std::clamp(a_value, 0, 2);
		VmCall("StorageUtil", "SetIntValue", [](const Answer&) {}, static_cast<RE::TESForm*>(Get(kPlayer)), RE::BSFixedString("SNBaka.PlayerTargetPolicy"),
			static_cast<std::int32_t>(g_bakaPolicy.load()));
		SKSE::log::info("{} Baka's player-target setting set from Dirty Talk's panel: {} -- S494g", kTag, g_bakaPolicy.load());
	}

	void ApproachOnSpeech(const std::string& a_type, std::uint32_t a_from, std::uint32_t a_to, const std::string& a_data)
	{
		const bool player = a_type == "dialogue_player_text" || a_type == "dialogue_player_stt";
		if (!player && a_type != "dialogue") return;
		std::lock_guard lk(g_lx);
		const double t = ProbeNow();
		const auto text = Trim(LineText(a_data));
		g_lines[player ? kPlayer : a_from] = { t, text };
		g_said.push_back({ t, player ? kPlayer : a_from, text, a_to });   // S494
		while (g_said.size() > 64 || (!g_said.empty() && t - g_said.front().t > 300.0)) g_said.pop_front();
	}

	// queued: the tick (game thread) starts it and tells the player when it cannot
	std::string ApproachStartManual(std::uint32_t a_from, std::uint32_t a_to, const char* a_why)
	{
		if (Setting("dt.on") < 0.5f) return "Dirty Talk is off.";
		auto* a = RE::TESForm::LookupByID<RE::Actor>(a_from);
		auto* t = RE::TESForm::LookupByID<RE::Actor>(a_to);
		if (!a || !t || a == t) return "Pick two different people.";
		if (a->IsChild() || t->IsChild()) return "Dirty Talk never applies to a child.";   // R0
		SKSE::log::info("{} approach ordered ({}): {} -> {} queued -- S486", kTag, a_why, NameOf(a), NameOf(t));
		std::lock_guard lk(g_ax);
		g_starts.push_back({ a_from, a_to });
		return {};
	}

	void ApproachTick(double now)
	{
		if (g_askPending && now >= g_askAt) {   // S485: the owners name their methods again after a load
			g_askPending = false;
			Send("DeD_DT_ApproachMethodsAsk", "", 0.0f, nullptr);
			SKSE::log::info("{} approach methods asked for ({} known) -- S485", kTag, ApproachMethodRows().size());
		}
		// S490: a gap between ticks = the game was paused: the clocks move on with it. S493e (the user's [REV-263] test: the
		// scene's 20 s wait ran out during a 107 s pause): the ticks also run while the game is paused, so each paused tick moves
		// the clocks on too - except a popup's own wait, which is open while the game is paused by design
		{
			auto* ui = RE::UI::GetSingleton();
			const bool paused = ui && ui->GameIsPaused();
			const double gap = g_lastTick > 0.0 ? now - g_lastTick : 0.0;
			if (gap > 0.0 && (gap > 3.0 || paused)) {
				bool moved = false;
				for (auto& f : g_flights) {
					if (f.dead || (gap <= 3.0 && f.stage == Stage::Popup)) continue;
					f.since += gap;
					f.walkStart += gap;
					f.progressAt += gap;   // S494j
					f.settleFrom += gap;
					f.msent += gap;
					f.lockAt += gap;
					f.lastHeard += gap;   // S494
					if (f.holdFrom > 0.0) f.holdFrom += gap;
					if (f.sceneSeen > 0.0) f.sceneSeen += gap;   // S534
					moved = true;
				}
				if (moved && !g_pausedLogged) {
					g_pausedLogged = true;
					SKSE::log::info("{} approach clocks held while the game is paused (the waits count play time only) -- S493e", kTag);
				}
			}
			if (!paused) g_pausedLogged = false;
		}
		g_lastTick = now;
		if (now >= g_nextFilter) {   // S494: GS Poses' and Baka's own filters, read again every 15 s
			g_nextFilter = now + 15.0;
			VmCall("StorageUtil", "GetFloatValue", [](const Answer& r) { if (r.isReal) g_domOn = r.real >= 0.5f; }, static_cast<RE::TESForm*>(nullptr),   // S542
				RE::BSFixedString("DeD.fw.Dom.on"), 1.0f);
			VmCall("StorageUtil", "GetFloatValue", [](const Answer& r) { if (r.isReal) g_domBy = r.real; }, static_cast<RE::TESForm*>(nullptr),
				RE::BSFixedString("DeD.fw.Dom.stronger"), 10.0f);
			VmCall("StorageUtil", "GetIntValue", [](const Answer& r) { g_gsWho = r.number < 0 || r.number > 2 ? 1 : r.number; }, static_cast<RE::TESForm*>(nullptr),   // S544
				RE::BSFixedString("GSAnim.Who"), static_cast<std::int32_t>(1));
			VmCall("StorageUtil", "GetIntValue", [](const Answer& r) { g_gsMen = r.number == 1 ? 1 : 0; }, static_cast<RE::TESForm*>(nullptr),
				RE::BSFixedString("GSAnim.MenPoses"), static_cast<std::int32_t>(0));
			VmCall("StorageUtil", "GetIntValue", [](const Answer& r) { g_bakaPair = r.number < 0 || r.number >= DeDPairing::kCount ? 1 : r.number; }, static_cast<RE::TESForm*>(nullptr),
				RE::BSFixedString("SNBaka.Pair"), static_cast<std::int32_t>(1));
			VmCall("StorageUtil", "GetIntValue", [](const Answer& r) {   // S534: Baka's Scene Framework
				const int fw = r.number == 1 || r.number == 2 ? r.number : 0;
				if (g_bakaFw.exchange(fw) != fw) SKSE::log::info("{} Baka's Scene Framework: {} -- S534", kTag, fw == 1 ? "SexLab" : fw == 2 ? "OStim" : "Auto");
			}, static_cast<RE::TESForm*>(nullptr), RE::BSFixedString("SNBaka.SexBackend"), static_cast<std::int32_t>(0));
			VmCall("StorageUtil", "GetIntValue", [](const Answer& r) { g_bakaPolicy = std::clamp(r.number, 0, 2); }, static_cast<RE::TESForm*>(Get(kPlayer)),   // S494g
				RE::BSFixedString("SNBaka.PlayerTargetPolicy"), static_cast<std::int32_t>(0));
		}
		std::deque<Reply> got;
		std::deque<Order> starts;
		{
			std::lock_guard lk(g_ax);
			got.swap(g_answers);
			if (!Menus()) starts.swap(g_starts);   // S490: an order waits until the panel and menus are closed
		}
		for (const auto& o : starts)
			if (const auto no = Setting("dt.on") < 0.5f ? std::string("Dirty Talk is off.") : StartManual(o.from, o.to, "ordered", now, o.ownFw, o.ownForced); !no.empty()) {
				SKSE::log::info("{} ordered approach refused: {} -- S486", kTag, no);
				RE::SendHUDMessage::ShowHUDMessage(no.c_str());
			}
		for (const auto& r : got) {
			Flight* fl = nullptr;
			for (auto& f : g_flights) {
				if (f.dead) continue;
				if (r.kind == "method" ? (f.mpending && r.error == std::to_string(f.mticket)) : f.ticket == r.ticket) {
					fl = &f;
					break;
				}
			}
			if (!fl) continue;   // an older flight
			Use u(*fl);
			Answer_(r, now);
		}
		const bool on = Setting("appr.on") >= 0.5f && Setting("dt.on") >= 0.5f;
		for (auto& f : g_flights) {
			if (f.dead) continue;
			if (Setting("dt.on") < 0.5f || (!on && !f.manual)) {
				Use u(f);
				Clear("approaches turned off");
				continue;
			}
			Tick(now, f);
		}
		g_flights.remove_if([](const Flight& f) { return f.dead; });
		if (now >= g_nextCards) {   // S494 (8.8.5): the approach cards, every 2 s
			g_nextCards = now + 2.0;
			std::unordered_map<std::uint32_t, std::string> cards;
			for (auto& f : g_flights) {
				if (f.dead || f.astage < 0 || f.astage > 5) continue;
				Use u(f);
				for (const auto id : { f.from, f.to })
					if (auto c = BuildCard(id); !c.empty()) cards[id] = std::move(c);
			}
			std::lock_guard lk(g_cx);
			g_acards.swap(cards);
			std::erase_if(g_began, [&](const auto& x) { return x.second.until < now; });
			std::erase_if(g_cool, [&](const auto& x) { return x.second.until < now; });
		}
		if (on && now >= g_nextPoll) {
			g_nextPoll = now + std::clamp(Setting("appr.poll"), 5.0f, 120.0f);
			Poll(now);
		}
	}

	void ApproachOnLoad();

	// S494h (the user): "Reset all approaches": every approach stops; holds, scene locks, busy marks, popups, poses, notes and
	// cooldowns are cleared; the walkers are told to re-evaluate; the player may approach at once
	std::string ApproachResetAll()
	{
		std::string who;
		int n = 0;
		for (auto& f : g_flights) {
			if (f.dead) continue;
			Use u(f);
			who += std::format("{}{} -> {} ({})", who.empty() ? "" : ", ", NameOf(f.from), NameOf(f.to), StageName(f.stage));
			++n;
			for (const auto id : { f.from, f.to })
				if (id && id != kPlayer) Evaluate(id);
			Clear("reset by the player");
		}
		const double next = ProbeNow() + 60.0;
		ApproachOnLoad();   // the saved holds and locks, the flights, the notes, the cooldowns, the queues
		g_nextPoll = next;   // NPCs wait a minute before a new approach of their own
		SKSE::log::info("{} approaches reset by the player: {} stopped{} -- S494h", kTag, n, who.empty() ? "" : ": " + who);
		return n ? std::format("Reset: {} approach{} stopped ({}).", n, n == 1 ? "" : "es", who) : std::string("Reset: no approach was running; holds, locks and waits cleared.");
	}

	void ApproachOnLoad()
	{
		// S489: a save made mid-approach keeps the hold package on its NPCs: release everyone on the saved list
		VmCall("StorageUtil", "FormListToArray", [](const Answer& r) {
			auto* pkg = HoldPackage();
			int n = 0;
			for (const auto id : r.forms) {
				auto* a = Get(id);
				if (!a || !pkg) continue;
				++n;
				VmCall("ActorUtil", "RemovePackageOverride", [id](const Answer&) { Evaluate(id); }, a, pkg);
			}
			VmCall("StorageUtil", "FormListClear", [](const Answer&) {}, static_cast<RE::TESForm*>(nullptr), RE::BSFixedString(kHeldList));
			if (n) SKSE::log::info("{} approach hold: {} NPC(s) held in the save released -- S489", kTag, n);
		}, static_cast<RE::TESForm*>(nullptr), RE::BSFixedString(kHeldList));
		// S490: and the SexLab scene locks a save made mid-approach kept
		VmCall("StorageUtil", "FormListToArray", [](const Answer& r) {
			int n = 0;
			for (const auto id : r.forms)
				if (Get(id)) {
					++n;
					UnlockOne(id);
				}
			VmCall("StorageUtil", "FormListClear", [](const Answer&) {}, static_cast<RE::TESForm*>(nullptr), RE::BSFixedString(kLockedList));
			if (n) SKSE::log::info("{} approach scene lock: {} actor(s) locked in the save released -- S490", kTag, n);
		}, static_cast<RE::TESForm*>(nullptr), RE::BSFixedString(kLockedList));
		for (auto& f : g_flights) {
			Use u(f);
			Clear("load");
		}
		g_flights.clear();
		g_box = {};
		g_boxWait = {};   // S511
		{
			std::lock_guard lk(g_cx);
			g_acards.clear();
			g_began.clear();
			g_cool.clear();
		}
		g_nextFilter = 0.0;
		g_bakaFw = 0;   // S534: read again from this save
		g_lastTick = 0.0;
		g_pairUntil.clear();
		g_fromUntil.clear();
		g_lastStart = g_lastEnd = -1e9;
		g_nextPoll = ProbeNow() + 30.0;   // let the world settle after a load
		g_askPending = true;              // S485
		g_askAt = ProbeNow() + 10.0;
		{
			std::lock_guard lk(g_ax);
			g_answers.clear();
			g_starts.clear();
		}
		std::lock_guard lk(g_lx);
		g_lines.clear();
		g_said.clear();
	}

	std::string ApproachCard(std::uint32_t a_actor)
	{
		std::lock_guard lk(g_cx);
		auto it = g_acards.find(a_actor);
		return it != g_acards.end() ? it->second : std::string{};
	}

	std::string ApproachBegan(std::uint32_t a_actor)
	{
		std::lock_guard lk(g_cx);
		auto it = g_began.find(a_actor);
		return it != g_began.end() && it->second.until >= ProbeNow() ? it->second.text : std::string{};
	}

	std::string ApproachCool(std::uint32_t a_actor)
	{
		std::lock_guard lk(g_cx);
		auto it = g_cool.find(a_actor);
		if (it == g_cool.end() || it->second.until < ProbeNow()) return {};
		return it->second.text;
	}

	void ApproachInit()
	{
		if (auto* src = SKSE::GetModCallbackEventSource()) src->AddEventSink(&g_methodSink);
		SKSE::log::info("{} approach method events armed -- S485", kTag);
	}

	// ---- S490: the self-test's hooks ----
	bool ApproachTestHold(std::uint32_t a_npc, bool a_on)
	{
		auto* a = Get(a_npc);
		auto* pkg = HoldPackage();
		if (!a || !pkg || a->IsPlayerRef()) return false;
		if (a_on) VmCall("ActorUtil", "AddPackageOverride", [a_npc](const Answer&) { Evaluate(a_npc); }, a, pkg, static_cast<std::int32_t>(100), static_cast<std::int32_t>(1));
		else VmCall("ActorUtil", "RemovePackageOverride", [a_npc](const Answer&) { Evaluate(a_npc); }, a, pkg);
		return true;
	}

	bool ApproachTestHeld(std::uint32_t a_npc)
	{
		auto* a = Get(a_npc);
		auto* pkg = HoldPackage();
		return a && pkg && a->GetCurrentPackage() == pkg;
	}

	void ApproachTestEvent()
	{
		g_testHeard = false;
		Send("DeD_DT_ApproachStart", "selftest", 0.0f, Get(kPlayer));
	}

	bool ApproachTestEventHeard() { return g_testHeard; }

	bool ApproachTestMenus() { return Menus(); }

	bool ApproachTestPopup(const std::string& a_body, const std::vector<std::string>& a_buttons)
	{
		g_testPick = -9;
		return Page(0, "selftest", a_body, a_buttons, -1);
	}

	int ApproachTestPopupAnswer() { return g_testPick; }

	std::vector<ApproachMethodRow> ApproachMethodRows()
	{
		std::vector<ApproachMethodRow> out;
		std::lock_guard lk(g_mx);
		for (const auto& m : g_methods) {
			if (m.use == "scene") continue;   // the hand-off is not a method the user picks
			if (std::none_of(out.begin(), out.end(), [&](const ApproachMethodRow& x) { return x.id == m.id; }))
				out.push_back({ m.id, m.name.empty() ? m.id : m.name, m.owner });
		}
		return out;
	}
}
