// DeD Dirty Talk - the MARAS bridge (spec 6.10; S494m). With TT_MARAS.esp loaded:
// - DT-M0, the probe (log only, every line "MARAS probe:"): MARAS's reads for the people in and watching each scene,
//   MARAS's mod events with what Dirty Talk was doing, the cue card served after a catch (D-DT146), and what MARAS recorded
//   for a victim after a forced scene (O6).
// - DT-M1, the bridge (every line "MARAS:"): MARAS's relationships read live and cached (D-DT141; ties with the badge
//   MARAS, Sources.cpp), MARAS's own cheating test per pair (D-DT142), the catch for the turn manager's hold (D-DT145,
//   Turns.cpp), "Allow it and watch" (D-DT153: the player's popup, the decision of a partner who caught the player), and at
//   a scene's end a Cuckold who enjoyed it allows the affair (D-DT149). Dirty Talk writes to MARAS only these two
//   "allowed" resolutions (SetCheatingDiscovered) and frees MARAS's confrontation after a partner allowed it.
// - S519j, the P+ 2.19 stand-in: MARAS 2.11 asks SexLab P+'s GetInteractionTypes who does what to whom; P+ 2.19.0 dropped
//   that function, so MARAS never learns of an affair in a SexLab scene. When (and only when) the running P+ lacks it,
//   Dirty Talk asks P+ itself and tells MARAS (ReportIntimateInteraction). No file of MARAS or P+ is changed. A scene with a
//   victim is never reported (a forced partner is not a cheat).
// Game thread, except the cache reads (g_cx), MarasOnCardServed and the mod event sink (g_mx). ASCII only.
#include "PCH.h"
#include "Checks.h"
#include "Kinks.h"
#include "Module.h"
#include "Scene.h"
#include "Vm.h"

#include <algorithm>
#include <map>
#include <mutex>
#include <regex>
#include <set>

#include <nlohmann/json.hpp>

#include "PublicAPI.h"

namespace DT
{
	namespace
	{
		constexpr const char* kTagM = "[DeD.DT] MARAS probe:";
		constexpr const char* kTagB = "[DeD.DT] MARAS:";
		constexpr std::uint32_t kPlayer = 0x14;
		constexpr const char* kStatuses[] = { "married", "engaged", "dating", "lover", "divorced", "jilted", "exdating", "exlover" };

		bool g_present = false;

		// ---- the catch (g_mx) ----
		struct Catch
		{
			std::uint64_t           seq = 0;
			double                  at = 0.0;
			std::string             kind;      // "catch" / "open walk-in"
			std::uint32_t           cheater = 0, partner = 0, victim = 0;
			std::set<std::uint32_t> who;
			std::set<std::uint32_t> served;
		};
		std::mutex  g_mx;
		Catch       g_catch;
		std::uint64_t g_seq = 0;
		std::vector<std::string> g_events;   // mod events heard on any thread, logged on the next tick
		bool        g_dirty = false;         // a status / open change: read everyone again
		struct Change { std::uint32_t one = 0, two = 0; std::string status; };
		std::vector<Change> g_changes;       // S540: MARAS's status changes, applied on the next tick

		// ---- the cache (g_cx) ----
		struct Rec
		{
			std::map<std::uint32_t, std::string> status;   // partner -> MARAS status
			std::set<std::uint32_t>              open;
			int                                  answers = 0;   // S540: status lists read so far
			double                               at = -1000.0;
		};
		std::mutex g_cx;
		std::map<std::uint32_t, Rec> g_rec;
		std::map<std::pair<std::uint32_t, std::uint32_t>, int> g_cheat;   // (lo, hi) -> IsRelationshipCheating
		std::set<std::uint32_t> g_want;                                  // reads asked from any thread

		// ---- the scenes (game thread) ----
		struct Seen
		{
			std::set<std::uint32_t> actors, victims;
			double                  last = 0.0;
		};
		std::map<std::string, Seen> g_scenes;
		std::map<std::string, std::string> g_readSig;   // scene key -> the people last read
		std::vector<std::pair<double, Seen>> g_after;    // ended scenes with a victim: read MARAS's record at this time

		struct Betrayed { std::uint32_t cheater = 0; std::set<std::uint32_t> with; int col = 0; };
		std::map<std::string, std::map<std::uint32_t, Betrayed>> g_betrayed;   // scene -> watcher (D-DT149)

		struct Allowed { std::uint32_t victim = 0, cheater = 0, partner = 0; double at = 0.0; };
		std::vector<Allowed> g_allowed;   // D-DT153: the card notes while the scene runs

		std::string Hx(std::uint32_t a) { return std::format("{:08X}", a); }
		RE::Actor* A(std::uint32_t id) { return RE::TESForm::LookupByID<RE::Actor>(id); }
		std::pair<std::uint32_t, std::uint32_t> Key(std::uint32_t a, std::uint32_t b) { return a < b ? std::pair{ a, b } : std::pair{ b, a }; }
		bool Current(const std::string& s) { return s == "married" || s == "engaged" || s == "dating" || s == "lover"; }

		std::uint32_t JsonActor(const nlohmann::json& j, const char* k)
		{
			if (!j.contains(k)) return 0;
			try {
				if (j[k].is_string()) return static_cast<std::uint32_t>(std::stoul(j[k].get<std::string>(), nullptr, 16));
				if (j[k].is_number()) return j[k].get<std::uint32_t>();
			} catch (...) {
			}
			return 0;
		}

		std::string Lower(std::string s)
		{
			for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			return s;
		}

		std::string KinkNames(std::uint32_t a_actor)
		{
			std::string s;
			for (const auto& e : KinkStore::Of(a_actor)) s += (s.empty() ? "" : ", ") + std::string(KinkAt(e.kink).name);
			return s;
		}
		bool Has(std::uint32_t a_actor, const char* a_key)
		{
			const int k = KinkFromKey(a_key);
			for (const auto& e : KinkStore::Of(a_actor))
				if (e.kink == k) return true;
			return false;
		}

		// ---- reads ----
		void Fetch(std::uint32_t id)
		{
			auto* a = A(id);
			if (!a) return;
			{
				std::lock_guard lk(g_cx);
				g_rec[id].at = ProbeNow();
			}
			for (const char* st : kStatuses) {
				const std::string status = st;
				VmCall("MARAS", "GetRelationshipPartners", [id, status](const Answer& r) {
					std::vector<std::uint32_t> found;
					{
						std::lock_guard lk(g_cx);
						auto& rec = g_rec[id];
						++rec.answers;
						// S540: MARAS hands out actors, and one who is not in memory comes as None: what is known of them stays
						const auto none = std::count(r.forms.begin(), r.forms.end(), 0u);
						std::erase_if(rec.status, [&](const auto& kv) { return kv.second == status && !(none && !A(kv.first)); });
						if (none) SKSE::log::info("{} {}: {} {} partner(s) not in memory -- S540", kTagB, NameOf(id), none, status);
						for (const auto f : r.forms)
							if (f && f != id) {
								rec.status[f] = status;
								found.push_back(f);
							}
					}
					for (const auto f : found) {
						auto *x = A(id), *y = A(f);
						if (!x || !y || !Current(status)) continue;
						VmCall("MARAS", "GetPairIsOpen", [id, f](const Answer& o) {
							std::lock_guard lk(g_cx);
							auto& rec = g_rec[id];
							if (o.truthy) rec.open.insert(f);
							else rec.open.erase(f);
						}, x, y);
					}
				}, a, RE::BSFixedString(st));
			}
		}

		void FetchCheat(std::uint32_t x, std::uint32_t y)
		{
			auto *ax = A(x), *ay = A(y);
			if (!ax || !ay) return;
			VmCall("MARAS", "IsRelationshipCheating", [x, y](const Answer& r) {
				std::lock_guard lk(g_cx);
				g_cheat[Key(x, y)] = r.truthy ? 1 : 0;
			}, ax, ay);
		}

		// DT-M0: the probe's log of a scene's people (kept from S494m's first build)
		void ProbePeople(const std::string& a_key, const std::vector<std::uint32_t>& a_inScene, const std::vector<std::uint32_t>& a_watching)
		{
			std::vector<std::uint32_t> all = a_inScene;
			all.insert(all.end(), a_watching.begin(), a_watching.end());
			for (const auto id : all) {
				auto* a = A(id);
				if (!a) continue;
				for (const char* st : { "married", "engaged", "dating", "lover" }) {
					const std::string status = st;
					VmCall("MARAS", "GetRelationshipPartners", [id, status, a_key](const Answer& r) {
						if (r.forms.empty()) return;
						std::string names;
						for (const auto f : r.forms)
							if (f) names += (names.empty() ? "" : ", ") + NameOf(f);
						if (!names.empty()) SKSE::log::info("{} scene {}: {} is {} with {} -- S494m", kTagM, a_key, NameOf(id), status, names);
					}, a, RE::BSFixedString(st));
				}
				VmCall("MARAS", "IsNPCCheating", [id, a_key](const Answer& r) {
					SKSE::log::info("{} scene {}: {} IsNPCCheating = {} -- S494m", kTagM, a_key, NameOf(id), r.truthy);
				}, a);
			}
			for (const auto x : a_inScene)
				for (const auto y : all) {
					if (x == y || (std::find(a_inScene.begin(), a_inScene.end(), y) != a_inScene.end() && y < x)) continue;
					auto *ax = A(x), *ay = A(y);
					if (!ax || !ay) continue;
					const bool both = std::find(a_inScene.begin(), a_inScene.end(), y) != a_inScene.end();
					VmCall("MARAS", "GetNpcStatusNameWith", [x, y, a_key](const Answer& r) {
						if (!r.text.empty()) SKSE::log::info("{} scene {}: status {} / {} = '{}' -- S494m", kTagM, a_key, NameOf(x), NameOf(y), r.text);
					}, ax, ay);
					VmCall("MARAS", "GetPairIsOpen", [x, y, a_key](const Answer& r) {
						if (r.truthy) SKSE::log::info("{} scene {}: {} / {} is an OPEN pair -- S494m", kTagM, a_key, NameOf(x), NameOf(y));
					}, ax, ay);
					if (both)
						VmCall("MARAS", "IsRelationshipCheating", [x, y, a_key](const Answer& r) {
							SKSE::log::info("{} scene {}: IsRelationshipCheating({}, {}) = {} -- S494m", kTagM, a_key, NameOf(x), NameOf(y), r.truthy);
						}, ax, ay);
				}
		}

		void ReadAfter(const Seen& s)
		{
			for (const auto v : s.victims) {
				auto* va = A(v);
				if (!va) continue;
				VmCall("MARAS", "GetCheatedOnPartners", [v](const Answer& r) {
					std::string names;
					for (const auto f : r.forms)
						if (f) names += (names.empty() ? "" : ", ") + NameOf(f);
					SKSE::log::info("{} after a forced scene: victim {} - MARAS has them cheating on [{}] (O6: {}) -- S494m", kTagM, NameOf(v), names,
						names.empty() ? "not recorded" : "RECORDED AS CHEATING");
				}, va);
				VmCall("MARAS", "IsNPCCheating", [v](const Answer& r) {
					SKSE::log::info("{} after a forced scene: victim {} IsNPCCheating = {} -- S494m", kTagM, NameOf(v), r.truthy);
				}, va);
			}
		}

		// ---- D-DT153: allow it and watch ----
		void Allow(std::uint32_t a_victim, std::uint32_t a_cheater, std::uint32_t a_partner, const char* a_how)
		{
			auto *v = A(a_victim), *c = A(a_cheater), *p = A(a_partner);
			if (!v || !c) return;
			std::erase_if(g_allowed, [&](const Allowed& x) { return x.victim == a_victim && x.cheater == a_cheater; });
			g_allowed.push_back({ a_victim, a_cheater, a_partner, ProbeNow() });
			SKSE::log::info("{} catch resolved: {} allows {} + {} and watches ({}) -- S494m", kTagB, NameOf(a_victim), NameOf(a_cheater), NameOf(a_partner), a_how);
			VmCall("MARAS", "SetCheatingDiscovered", [a_cheater](const Answer& r) {
				SKSE::log::info("{} SetCheatingDiscovered({}, allowed) = {} -- S494m", kTagB, NameOf(a_cheater), r.truthy);
			}, c, p, RE::BSFixedString("allowed"), v);
		}

		struct PopupCb : RE::IMessageBoxCallback
		{
			std::uint32_t victim, cheater, partner;
			PopupCb(std::uint32_t v, std::uint32_t c, std::uint32_t p) : victim(v), cheater(c), partner(p) {}
			void Run(std::uint8_t a_button) override
			{
				const auto s = g_vmSession.load();
				if (auto* tasks = SKSE::GetTaskInterface())
					tasks->AddTask([v = victim, c = cheater, p = partner, a_button, s]() {
						if (s != g_vmSession) return;
						if (a_button == 0) Allow(v, c, p, "popup");
						else SKSE::log::info("{} catch popup: the player leaves it to the moment (MARAS's own choices stay) -- S494m", kTagB);
					});
			}
		};

		void AskPlayer(std::uint32_t a_cheater, std::uint32_t a_partner)
		{
			const std::string body = std::format("{} is with {}!", NameOf(a_cheater), NameOf(a_partner));   // draft text (D-DT153)
			auto* tasks = SKSE::GetTaskInterface();
			if (!tasks) return;
			tasks->AddUITask([body, a_cheater, a_partner]() {
				auto* fm = RE::MessageDataFactoryManager::GetSingleton();
				auto* is = RE::InterfaceStrings::GetSingleton();
				const auto* cr = fm && is ? fm->GetCreator<RE::MessageBoxData>(is->messageBoxData) : nullptr;
				auto* mb = cr ? cr->Create() : nullptr;
				if (!mb) return;
				mb->callback = RE::BSTSmartPointer<RE::IMessageBoxCallback>(new PopupCb(kPlayer, a_cheater, a_partner));
				mb->bodyText = body.c_str();
				mb->buttonText.push_back("Allow it and watch");
				mb->buttonText.push_back("Leave it to the moment");
				RE::MessageBoxMenu::QueueMessage(mb);
			});
			SKSE::log::info("{} catch popup shown: '{}' -- S494m", kTagB, body);
		}

		// the partner who caught the player: their decision (decisions/ded_dirty_talk/caught.prompt)
		void AskPartner(std::uint32_t a_victim, std::uint32_t a_partner)
		{
			if (!PublicSendCustomDecisionToLLM) {
				SKSE::log::info("{} {} caught the player: no decision model; MARAS's confrontation stands -- S494m", kTagB, NameOf(a_victim));
				return;
			}
			int arousal = 0;
			ArousalColumn(a_victim, arousal);
			std::string rel;
			{
				std::lock_guard lk(g_cx);
				if (auto it = g_rec.find(a_victim); it != g_rec.end())
					if (auto s = it->second.status.find(kPlayer); s != it->second.status.end()) rel = s->second;
			}
			auto* pc = RE::PlayerCharacter::GetSingleton();
			const nlohmann::json ctx{ { "victimId", a_victim }, { "victimName", NameOf(a_victim) }, { "cheaterName", pc ? NameOf(pc) : std::string("the player") },
				{ "partnerName", NameOf(a_partner) }, { "status", rel }, { "kinks", KinkNames(a_victim) }, { "arousal", arousal } };
			const auto s = g_vmSession.load();
			const std::string c = ctx.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
			const bool sent = PublicSendCustomDecisionToLLM("ded_dirty_talk/caught", c.c_str(), 0, [a_victim, a_partner, s](const char* answer, const char*, int ok) {
				std::string ans = answer ? answer : "";
				const auto b = ans.find_first_not_of(" \t\r\n\"'");
				const auto e = ans.find_last_not_of(" \t\r\n\"'.");
				ans = b == std::string::npos ? std::string{} : Lower(ans.substr(b, e - b + 1));   // rule 9
				if (auto* tasks = SKSE::GetTaskInterface())
					tasks->AddTask([a_victim, a_partner, ans, ok, s]() {
						if (s != g_vmSession) return;
						SKSE::log::info("{} {} caught the player: decision '{}' (ok {}) -- S494m", kTagB, NameOf(a_victim), ans, ok);
						if (ok != 1 || ans != "allow") return;
						Allow(a_victim, kPlayer, a_partner, "decision");
						// MARAS set them to confront the player; an allowed affair needs no confrontation
						auto* d = RE::TESDataHandler::GetSingleton();
						auto* q = d ? d->LookupForm<RE::TESQuest>(0x378, "TT_MARAS.esp") : nullptr;
						auto* v = A(a_victim);
						if (q && v)
							VmCallForm(q, "TTM_NpcsScenes", "FreePartnerNoticeCheatingPlayer", [a_victim](const Answer&) {
								SKSE::log::info("{} {}'s confrontation freed (FreePartnerNoticeCheatingPlayer) -- S494m", kTagB, NameOf(a_victim));
							}, v);
						else
							SKSE::log::info("{} MARAS's scenes quest not found; its confrontation may still follow -- S494m", kTagB);
					});
			});
			SKSE::log::info("{} {} caught the player: decision {} -- S494m", kTagB, NameOf(a_victim), sent ? "asked" : "NOT sent");
		}

		// D-DT149: at a scene's end a betrayed Cuckold who reached full arousal allows the affair
		void EndOfDay(const std::string& a_key)
		{
			const auto it = g_betrayed.find(a_key);
			if (it == g_betrayed.end()) return;
			for (const auto& [w, b] : it->second) {
				const bool settled = std::any_of(g_allowed.begin(), g_allowed.end(), [&](const Allowed& x) { return x.victim == w && x.cheater == b.cheater; });
				const bool cuck = Has(w, "cuckold-cuckquean");
				SKSE::log::info("{} scene {} ended: {} watched {} cheat (Cuckold {}, arousal column {}, settled at the catch {}) -- S494m", kTagB, a_key, NameOf(w),
					NameOf(b.cheater), cuck, b.col, settled);
				if (settled || !cuck || b.col < 2 || Setting("maras.cuckold_allows") < 0.5f) continue;
				for (const auto p : b.with) {
					auto *ac = A(b.cheater), *av = A(w), *ap = A(p);
					if (!ac || !av || !ap) continue;
					const auto watcher = w, cheater = b.cheater;
					VmCall("MARAS", "GetCheatingAffairStatus", [watcher, cheater, p](const Answer& r) {
						SKSE::log::info("{} affair {} / {} with {}: status {} -- S494m", kTagB, NameOf(cheater), NameOf(watcher), NameOf(p), r.number);
						if (r.number != 0) return;   // 0 = ongoing; anything else was settled by MARAS
						Allow(watcher, cheater, p, "cuckold at end");
					}, ac, av, ap);
				}
			}
			g_betrayed.erase(it);
		}

		// ---- S519j: the P+ 2.19 stand-in (see the top) ----
		constexpr const char* kTagF = "[DeD.DT] MARAS P+ bridge:";
		struct Feed
		{
			std::string   stage;
			double        since = 0.0, asked = -100.0;
			bool          done = false, forced = false, late = false;
			std::uint32_t serial = 0;
			std::set<std::pair<std::uint32_t, std::uint32_t>> told;   // pairs reported in this stage
		};
		std::map<int, Feed> g_feed;       // SexLab thread id
		std::uint32_t g_feedSerial = 0;   // tells a stage's late answers from the next one's
		int g_feedMode = -1;              // -1 not looked at, 0 off (P+ has the function, or the classic SexLab), 1 on

		bool HasMember(const RE::BSScript::ObjectTypeInfo* a_type, const char* a_fn)
		{
			for (auto* ti = a_type; ti; ti = ti->GetParent()) {
				if (!ti->IsLinkedValid()) continue;
				const auto* f = ti->GetMemberFuncIter();
				for (std::uint32_t i = 0; f && i < ti->GetNumMemberFuncs(); ++i)
					if (f[i].func && _stricmp(f[i].func->GetName().c_str(), a_fn) == 0) return true;
			}
			return false;
		}

		Feed* FeedOf(int a_tid, std::uint32_t a_serial)
		{
			const auto it = g_feed.find(a_tid);
			return it == g_feed.end() || it->second.serial != a_serial || it->second.done ? nullptr : &it->second;
		}

		void Tell(int a_tid, std::uint32_t a_serial, std::uint32_t x, std::uint32_t y, const std::string& a_how)
		{
			auto* f = FeedOf(a_tid, a_serial);
			auto *ax = A(x), *ay = A(y);
			if (!f || !ax || !ay || !f->told.insert(Key(x, y)).second) return;
			SKSE::log::info("{} SexLab #{} stage {}: told MARAS of {} with {} ({}) -- S519j", kTagF, a_tid, f->stage, NameOf(x), NameOf(y), a_how);
			VmCall("MARAS", "ReportIntimateInteraction", [](const Answer&) {}, RE::BSFixedString("SexLab"), std::int32_t(a_tid), ax, ay);
		}

		void FeedMaras(const SceneInfo& s, double a_now)
		{
			if (!s.sexlab || s.actors.size() < 2 || s.sceneId.empty() || g_feedMode == 0 || !MarasOn()) return;
			const int tid = s.tid;
			auto& f = g_feed[tid];
			if (f.stage != s.sceneId) {
				f.stage = s.sceneId;
				f.since = a_now;
				f.asked = -100.0;
				f.done = f.late = false;
				f.serial = ++g_feedSerial;
				f.told.clear();
			}
			// 3 s: the scene's roles (victims, consent) have been read, MARAS has registered the thread
			if (f.done || a_now - f.since < 3.0 || a_now - f.asked < 2.0) return;
			f.asked = a_now;
			if (s.nonConsent || !s.victims.empty()) {
				if (!f.forced) SKSE::log::info("{} SexLab #{}: a forced scene - not told to MARAS as an affair -- S519j", kTagF, tid);
				f.forced = f.done = true;
				return;
			}
			if (a_now - f.since > 20.0) {
				SKSE::log::info("{} SexLab #{} stage {}: {} pair(s) told, no more asked for this stage -- S519j", kTagF, tid, f.stage, f.told.size());
				f.done = true;
				return;
			}
			const bool late = a_now - f.since >= 9.0;   // P+ still has no contact data: a couple is a couple
			const auto serial = f.serial;
			const auto who = s.actors;
			auto* d = RE::TESDataHandler::GetSingleton();
			auto* q = d ? d->LookupForm<RE::TESQuest>(0xD62, "SexLab.esm") : nullptr;
			auto* first = A(who.front());
			if (!q || !first) return;
			VmCallForm(q, "SexLabFramework", "GetActorController", [tid, serial, who, late](const Answer& r) {
				if (!r.object || !FeedOf(tid, serial)) return;
				auto thread = r.object;
				if (g_feedMode < 0) {
					const auto* ti = thread->GetTypeInfo();
					const bool has = HasMember(ti, "GetInteractionTypes"), can = HasMember(ti, "GetActiveInterTypesImpl");
					g_feedMode = !has && can ? 1 : 0;
					SKSE::log::info("{} this SexLab: GetInteractionTypes {}, GetActiveInterTypesImpl {} -> {} -- S519j", kTagF, has ? "there" : "MISSING",
						can ? "there" : "missing", g_feedMode == 1 ? "ON, Dirty Talk tells MARAS who is with whom" : "off, MARAS reads SexLab itself");
				}
				if (g_feedMode != 1) return;
				VmCall("MARAS", "IsIntimateThreadTracked", [tid, serial, who, late, thread](const Answer& t) {
					auto* f1 = FeedOf(tid, serial);
					if (!f1) return;
					if (!t.truthy) {
						if (late && !f1->late) SKSE::log::info("{} SexLab #{}: MARAS does not follow this scene (nobody in it is tied to someone else) -- S519j", kTagF, tid);
						f1->late = late;
						return;
					}
					// MARAS's own test: only a stage of a sexual scene
					for (const char* fn : { "IsSceneVaginal", "IsSceneAnal", "IsSceneOral" })
						VmCallOn(thread, fn, [tid, serial, who, late, thread, fn](const Answer& sx) {
							if (!sx.truthy || !FeedOf(tid, serial)) return;
							for (const auto x : who)
								for (const auto y : who) {
									auto *ax = A(x), *ay = A(y);
									if (x == y || !ax || !ay) continue;
									VmCallOn(thread, "GetActiveInterTypesImpl", [tid, serial, x, y](const Answer& n) {
										if (!n.numbers.empty()) Tell(tid, serial, x, y, std::format("P+ sees {} act(s)", n.numbers.size()));
									}, ax, ay);
								}
							if (late && who.size() == 2) Tell(tid, serial, who[0], who[1], std::format("no contact data from P+; {}", fn));
						});
				}, RE::BSFixedString("SexLab"), std::int32_t(tid));
			}, first);
		}

		struct Sink : RE::BSTEventSink<SKSE::ModCallbackEvent>
		{
			RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent* a_event, RE::BSTEventSource<SKSE::ModCallbackEvent>*) override
			{
				if (!a_event || !a_event->eventName.c_str()) return RE::BSEventNotifyControl::kContinue;
				const std::string name = a_event->eventName.c_str();
				if (!name.starts_with("maras_") || name == "maras_verify_intimate_thread" || name == "maras_day_changed")
					return RE::BSEventNotifyControl::kContinue;
				const std::string str = a_event->strArg.c_str() ? a_event->strArg.c_str() : "";
				const std::uint32_t sender = a_event->sender ? a_event->sender->GetFormID() : 0;
				const double now = ProbeNow();
				std::lock_guard lk(g_mx);
				g_events.push_back(std::format("event {} (num {:.0f}, sender {}): {}", name, a_event->numArg, Hx(sender), str.substr(0, 400)));
				if (name == "maras_status_changed_full" || name == "maras_open_relationship_changed") g_dirty = true;
				if (name == "maras_status_changed_full") {   // S540: known at once, also for people who are not loaded
					const auto j = nlohmann::json::parse(str, nullptr, false);
					if (j.is_object() && j.contains("status") && j["status"].is_string()) {
						Change c{ JsonActor(j, "initiator"), JsonActor(j, "acceptor"), Lower(j["status"].get<std::string>()) };
						std::erase_if(c.status, [](char x) { return x == ' ' || x == '-' || x == '_' || x == '\t' || x == '\r' || x == '\n'; });
						if (c.one && c.two && c.one != c.two) g_changes.push_back(std::move(c));
					}
				}
				if (name == "maras_cheating_caught" || name == "maras_open_relationship_walkin") {
					const bool open = name != "maras_cheating_caught";
					const auto j = nlohmann::json::parse(str, nullptr, false);
					g_catch = {};
					g_catch.seq = ++g_seq;
					g_catch.at = now;
					g_catch.kind = open ? "open walk-in" : "catch";
					if (j.is_object()) {
						g_catch.victim = JsonActor(j, open ? "witness" : "victim");
						g_catch.cheater = JsonActor(j, open ? "partner" : "cheater");
						g_catch.partner = JsonActor(j, open ? "sexPartner" : "affairPartner");
					}
					if (!g_catch.victim) g_catch.victim = sender;
					for (const auto id : { g_catch.victim, g_catch.cheater, g_catch.partner })
						if (id) g_catch.who.insert(id);
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		} g_sink;
	}

	bool MarasPresent() { return g_present; }
	bool MarasOn() { return g_present && Setting("maras.read") >= 0.5f; }

	std::vector<MarasTie> MarasTiesOf(std::uint32_t a_actor)
	{
		std::vector<MarasTie> out;
		if (!MarasOn() || !a_actor) return out;
		std::lock_guard lk(g_cx);
		const auto it = g_rec.find(a_actor);
		if (it == g_rec.end() || ProbeNow() - it->second.at > 120.0) g_want.insert(a_actor);
		if (it == g_rec.end()) return out;
		for (const auto& [o, s] : it->second.status) out.push_back({ o, s, it->second.open.contains(o) });
		return out;
	}

	bool MarasHasPair(std::uint32_t a, std::uint32_t b)
	{
		if (!MarasOn()) return false;
		std::lock_guard lk(g_cx);
		for (const auto& [x, y] : { std::pair{ a, b }, std::pair{ b, a } })
			if (auto it = g_rec.find(x); it != g_rec.end() && it->second.status.contains(y)) return true;
		return false;
	}

	bool MarasRead(std::uint32_t a_actor)
	{
		if (!MarasOn()) return true;
		std::lock_guard lk(g_cx);
		const auto it = g_rec.find(a_actor);
		if (it == g_rec.end()) g_want.insert(a_actor);
		return it != g_rec.end() && it->second.answers >= static_cast<int>(std::size(kStatuses));
	}

	int MarasCheating(std::uint32_t a, std::uint32_t b)
	{
		if (!MarasOn()) return -1;
		std::lock_guard lk(g_cx);
		const auto it = g_cheat.find(Key(a, b));
		return it == g_cheat.end() ? -1 : it->second;
	}

	bool MarasPartnerIn(std::uint32_t a_watcher, const std::vector<std::uint32_t>& a_actors)
	{
		for (const auto& t : MarasTiesOf(a_watcher))
			if (Current(t.status) && !t.open && std::find(a_actors.begin(), a_actors.end(), t.other) != a_actors.end()) return true;
		return false;
	}

	MarasCatchInfo MarasLastCatch()
	{
		std::lock_guard lk(g_mx);
		return { g_catch.seq, g_catch.at, g_catch.kind != "catch", g_catch.cheater, g_catch.partner, g_catch.victim };
	}

	void MarasNoteBetrayed(const std::string& a_scene, std::uint32_t a_watcher, std::uint32_t a_cheater, const std::vector<std::uint32_t>& a_with, int a_col)
	{
		if (!MarasOn()) return;
		auto& b = g_betrayed[a_scene][a_watcher];
		b.cheater = a_cheater;
		b.with.insert(a_with.begin(), a_with.end());
		b.col = std::max(b.col, a_col);
	}

	std::string MarasCardNote(std::uint32_t a_actor)
	{
		for (const auto& x : g_allowed) {   // draft text (D-DT153)
			if (x.victim == a_actor) return std::format("You caught {} with {}, and chose to let it go on and watch.", NameOf(x.cheater), NameOf(x.partner));
			if (x.cheater == a_actor || x.partner == a_actor) return std::format("{} caught you, allowed it, and is watching.", NameOf(x.victim));
		}
		return {};
	}

	// D-DT150: the approach's context; any install (Dirty Talk's own romance tags count too)
	std::string CommitStanding(RE::Actor* a_who, RE::Actor* a_other)
	{
		if (!a_who || !a_other) return {};
		std::vector<std::string> closed, open;
		for (const auto& t : TiesOf(a_who)) {
			if (t.hidden || (t.role != Role::Lover && t.role != Role::Husband && t.role != Role::Wife)) continue;
			if (t.otherRef == a_other->GetFormID()) return {};   // their own partner: no standing to weigh
			if (t.source == Source::Game && t.role != Role::Lover) SpouseAsk(a_who, t.otherRef, t.otherBase, t.otherName);   // S540: known by the next approach
			const std::string rel = Lower(t.label.empty() ? RoleName(t.role) : t.label);
			(t.open ? open : closed).push_back(std::format("{} ({})", t.otherName, rel));
		}
		std::string s;   // draft text (D-DT150)
		const auto join = [](const std::vector<std::string>& v) {
			std::string r;
			for (std::size_t i = 0; i < v.size(); ++i) r += (i ? (i + 1 == v.size() ? " and " : ", ") : "") + v[i];
			return r;
		};
		if (!closed.empty()) s = std::format("{} is committed to {}; this would be cheating. That may weigh on them, or make it more exciting.", NameOf(a_who), join(closed));
		if (!open.empty()) s += std::format("{}{} has an open relationship with {}; that part is allowed.", s.empty() ? "" : " ", NameOf(a_who), join(open));
		return s;
	}

	void MarasInit()
	{
		auto* d = RE::TESDataHandler::GetSingleton();
		g_present = d && (d->LookupLoadedModByName("TT_MARAS.esp") || d->LookupLoadedLightModByName("TT_MARAS.esp"));
		SKSE::log::info("{} MARAS {} (TT_MARAS.esp); the probe {} -- S494m", kTagM, g_present ? "present" : "absent", g_present ? "logs" : "stays off");
		SKSE::log::info("{} the bridge is {} -- S494m", kTagB, g_present ? "built in (Read MARAS relationships decides)" : "off (no MARAS)");
		if (!g_present) return;
		if (auto* src = SKSE::GetModCallbackEventSource()) src->AddEventSink(&g_sink);
	}

	void MarasOnLoad()
	{
		{
			std::lock_guard lk(g_cx);
			g_rec.clear();
			g_cheat.clear();
			g_want.clear();
		}
		{
			std::lock_guard lk(g_mx);
			g_catch = {};
			g_changes.clear();   // S540
		}
		g_scenes.clear();
		g_readSig.clear();
		g_after.clear();
		g_betrayed.clear();
		g_allowed.clear();
		g_feed.clear();
		g_feedMode = -1;
	}

	void MarasOnCardServed(std::uint32_t a_actor)
	{
		if (!g_present) return;
		const double now = ProbeNow();
		std::lock_guard lk(g_mx);
		if (g_catch.at <= 0.0 || now - g_catch.at > 30.0 || !g_catch.who.contains(a_actor) || g_catch.served.contains(a_actor)) return;
		g_catch.served.insert(a_actor);
		SKSE::log::info("{} the cue card was served to {} {:.1f} s after MARAS's {} (D-DT146) -- S494m", kTagM, NameOf(a_actor), now - g_catch.at, g_catch.kind);
	}

	void MarasTick(double a_now)
	{
		if (!g_present) return;
		std::vector<std::string> evs;
		Catch c;
		std::vector<Change> changes;
		bool dirty = false;
		{
			std::lock_guard lk(g_mx);
			evs.swap(g_events);
			changes.swap(g_changes);
			c = g_catch;
			dirty = g_dirty;
			g_dirty = false;
		}
		if (dirty) {   // a status or open change: everyone read again, as they come up
			std::lock_guard lk(g_cx);
			for (auto& [id, r] : g_rec) r.at = -1000.0;
			g_cheat.clear();
			g_readSig.clear();
		}
		for (const auto& x : changes) {   // S540 (the user): a divorce or a breakup makes exes, a wedding ends that
			PairBase(x.one);
			PairBase(x.two);
			const bool kept = std::any_of(std::begin(kStatuses), std::end(kStatuses), [&](const char* s) { return x.status == s; });
			{
				std::lock_guard lk(g_cx);
				for (const auto& [h, o] : { std::pair{ x.one, x.two }, std::pair{ x.two, x.one } }) {
					if (kept) g_rec[h].status[o] = x.status;
					else if (auto it = g_rec.find(h); it != g_rec.end()) it->second.status.erase(o);
				}
			}
			SKSE::log::info("{} {} and {} are now '{}'{} -- S540", kTagB, NameOf(x.one), NameOf(x.two), x.status, !kept ? " (no tie)" : Current(x.status) ? " -> together" : " -> exes");
		}
		for (const auto& e : evs) {
			SKSE::log::info("{} {} -- S494m", kTagM, e);
			if (!e.starts_with("event maras_cheating_caught") && !e.starts_with("event maras_open_relationship_walkin")) continue;
			for (const auto& s : Seats())
				if (c.who.contains(s.id))
					SKSE::log::info("{} at the {}: {} seat {} (onlooker {}, rank {}) -- S494m", kTagM, c.kind, NameOf(s.id), s.scene, s.onlooker, s.rank);
			SKSE::log::info("{} at the {}: a line {} -- S494m", kTagM, c.kind, TurnsAudioBusy(a_now) ? "was being written or played" : "was not running");
			if (!MarasOn() || c.kind != "catch" || !e.starts_with("event maras_cheating_caught")) continue;
			// D-DT153: who decides
			if (c.victim == kPlayer) {
				if (Setting("maras.ask_catch") >= 0.5f) AskPlayer(c.cheater, c.partner);
				else SKSE::log::info("{} the player caught {}: no popup (Ask me when I catch my partner is off) -- S494m", kTagB, NameOf(c.cheater));
			} else if (c.cheater == kPlayer) {
				AskPartner(c.victim, c.partner);
			} else {
				SKSE::log::info("{} {} caught {} with {}: MARAS's own scene decides (D-DT153) -- S494m", kTagB, NameOf(c.victim), NameOf(c.cheater), NameOf(c.partner));
			}
		}

		// the people of each scene: read MARAS when the set changes (the probe logs, the bridge caches)
		std::map<std::string, std::pair<std::vector<std::uint32_t>, std::vector<std::uint32_t>>> people;
		for (const auto& s : Seats()) (s.onlooker ? people[s.scene].second : people[s.scene].first).push_back(s.id);
		for (auto& [key, pw] : people) {
			std::sort(pw.first.begin(), pw.first.end());
			std::sort(pw.second.begin(), pw.second.end());
			std::string sig;
			for (const auto id : pw.first) sig += Hx(id) + ",";
			sig += "|";
			for (const auto id : pw.second) sig += Hx(id) + ",";
			if (g_readSig[key] == sig) continue;
			g_readSig[key] = sig;
			SKSE::log::info("{} scene {}: reading MARAS for {} in it, {} watching -- S494m", kTagM, key, pw.first.size(), pw.second.size());
			ProbePeople(key, pw.first, pw.second);
			if (Setting("maras.read") < 0.5f) continue;
			for (const auto id : pw.first) Fetch(id);
			for (const auto id : pw.second) Fetch(id);
			for (std::size_t i = 0; i < pw.first.size(); ++i)
				for (std::size_t k = i + 1; k < pw.first.size(); ++k) FetchCheat(pw.first[i], pw.first[k]);
		}
		// reads asked by the panel, the approach and the cards
		std::set<std::uint32_t> want;
		{
			std::lock_guard lk(g_cx);
			want.swap(g_want);
		}
		for (const auto id : want) Fetch(id);

		// scenes: at the end, the victim's record (probe) and the end of the day (D-DT149)
		std::set<std::string> live;
		for (const auto& s : Scenes()) {
			if (!s.sex) continue;   // S534: a hug or a dance
			const std::string key = std::format("{}{}", s.sexlab ? "s" : "o", s.tid);
			live.insert(key);
			FeedMaras(s, a_now);   // S519j
			auto& n = g_scenes[key];
			n.actors.insert(s.actors.begin(), s.actors.end());
			n.victims.insert(s.victims.begin(), s.victims.end());
			n.last = a_now;
		}
		for (auto it = g_scenes.begin(); it != g_scenes.end();) {
			if (live.contains(it->first) || a_now - it->second.last < 3.0) {
				++it;
				continue;
			}
			if (!it->second.victims.empty()) g_after.emplace_back(a_now + 3.0, it->second);
			EndOfDay(it->first);
			if (it->first.starts_with('s')) g_feed.erase(std::atoi(it->first.c_str() + 1));   // S519j
			std::erase_if(g_allowed, [&](const Allowed& x) { return it->second.actors.contains(x.cheater); });
			g_readSig.erase(it->first);
			it = g_scenes.erase(it);
		}
		for (auto it = g_after.begin(); it != g_after.end();) {
			if (a_now < it->first) {
				++it;
				continue;
			}
			ReadAfter(it->second);
			it = g_after.erase(it);
		}
	}
}
