// DeD Dirty Talk - the cue card (leg DT-3; spec 4.1-4.7). Every 2 s in a scene the cards of its participants and adult
// onlookers are rebuilt on the game thread; the native decorator ded_dt_card only copies the finished text. A scene with a
// child in it gets no card, and a child never gets one (R0). Cue text: CardText.inc (generated from the spec) with the
// player's edits on top (Data/SKSE/Plugins/DeD/DirtyTalkReactions.json, never shipped). Other wording here is draft text
// (register Entry 92). ASCII only.
#include "PCH.h"
#include "Checks.h"
#include "Cues.h"
#include "Approach.h"
#include "Kinks.h"
#include "Module.h"
#include "Scene.h"
#include "Custom.h"
#include "Tags.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <random>
#include <set>
#include <unordered_map>

#include <nlohmann/json.hpp>

#include "PublicAPI.h"

namespace DT
{
	namespace
	{
		constexpr float kOnlookerRange = 1050.0f;   // about 15 m (spec 7.3)
		constexpr std::size_t kMaxText = 120;       // D-DT51

		enum El : int { Familial, Animal, Rape, Cheating, Cheated, Submissive, Ovulation, Rough, Bound, Group, Watched, Cum, Anal, Risk, Oral, Toys, Feet, Dunmer, ForceCheat, PartnerForced, ElCount };

		struct ElDef
		{
			const char* key;
			const char* name;
			const char* kink;    // the kink that picks the kink row (Group: threesome / gangbang by headcount)
			int         weight;  // 0..100
			bool        planner; // one of the planner's own elements
			bool        ordinary;// its no-kink row is quiet while a planner element is active (D-DT61)
		};
		constexpr ElDef kEl[ElCount] = {
			{ "familial", "Familial", "incest", 90, true, false },
			{ "animal", "Animal", "bestiality", 95, true, false },
			{ "rape", "Rape", "cnc", 80, true, false },
			{ "cheating", "Cheating", "cuckolding", 70, true, false },
			{ "cheated", "Being cheated on", "cuckold-cuckquean", 80, true, false },
			{ "submissive", "Submissive", "submissive", 65, true, false },
			{ "ovulation", "Ovulation", "breeding", 70, true, false },
			{ "rough", "Rough", "rough", 55, false, false },
			{ "bound", "Bound", "bondage", 55, false, false },
			{ "group", "Group", "threesome", 55, false, false },
			{ "watched", "Watched", "exhibitionism", 55, false, false },
			{ "cum", "Cum", "cum-fetish", 55, false, false },
			{ "anal", "Anal", "anal", 50, false, true },
			{ "risk", "Public risk", "public-risk", 45, false, false },
			{ "oral", "Oral", "oral", 45, false, true },
			{ "toys", "Toys", "using-toys", 40, false, true },
			{ "feet", "Feet", "feet", 40, false, true },
			{ "dunmer", "Dunmer", "sex-with-dunmer", 40, false, true },
			{ "forcecheat", "Cheating by force", "cuckolding", 75, true, false },             // S494m (D-DT152, draft name)
			{ "partnerforced", "Partner forced", "cuckold-cuckquean", 80, true, false },      // S494m (D-DT148, draft name)
		};

		struct ElText { const char* key; std::array<const char*, 6> cells; };
		struct FlText { const char* name; std::array<const char*, 3> cells; };
		constexpr ElText kElText[] = {
#define DT_ELEMENT(key, a, b, c, d, e, f) { key, { a, b, c, d, e, f } },
#define DT_FLAVOR(...)
#include "CardText.inc"
#undef DT_ELEMENT
#undef DT_FLAVOR
		};
		constexpr FlText kFlText[] = {
#define DT_ELEMENT(...)
#define DT_FLAVOR(name, a, b, c) { name, { a, b, c } },
#include "CardText.inc"
#undef DT_ELEMENT
#undef DT_FLAVOR
		};
		static_assert(std::size(kElText) == ElCount);

		constexpr const char* kGuide[2] = {
			"You two are lovers and often together: let your talk lean warm.",
			"Let your arousal color your talk: high arousal can push disbelief toward reluctant enjoyment, or plain duty toward steamy romance.",
		};

		// ---- the player's edits (game thread) ----
		constexpr const char* kEditFile = "Data/SKSE/Plugins/DeD/DirtyTalkReactions.json";
		std::unordered_map<std::string, std::string> g_edits;

		std::string CellKey(const std::string& g, int c) { return std::format("{}|{}", g, c); }

		void LoadEdits()
		{
			g_edits.clear();
			std::ifstream in(kEditFile, std::ios::binary);
			if (!in) return;
			const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
			const auto j = nlohmann::json::parse(text, nullptr, false, true);
			if (j.is_object() && j.contains("cues") && j["cues"].is_object())
				for (auto it = j["cues"].begin(); it != j["cues"].end(); ++it)
					if (it.value().is_string()) g_edits[it.key()] = it.value().get<std::string>();
			SKSE::log::info("{} edited cues: {}", kTag, g_edits.size());
		}

		bool SaveEdits()
		{
			nlohmann::json cues = nlohmann::json::object();
			for (const auto& [k, v] : g_edits) cues[k] = v;
			std::error_code ec;
			std::filesystem::create_directories(std::filesystem::path(kEditFile).parent_path(), ec);
			const std::string text = nlohmann::json{ { "version", 1 }, { "cues", cues } }.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
			std::ofstream out(kEditFile, std::ios::binary | std::ios::trunc);
			if (!out) {
				SKSE::log::error("{} cannot write {}", kTag, kEditFile);
				return false;
			}
			out << text;
			return true;
		}

		std::string DefaultText(const std::string& g, int c)
		{
			if (g == "guide") return c >= 0 && c < 2 ? kGuide[c] : "";
			if (g == "rel") return c >= 0 && c < static_cast<int>(Role::Count) ? RoleDefaultText(static_cast<Role>(c)) : "";   // S479 (6.9)
			for (const auto& t : kElText)
				if (g == t.key) return c >= 0 && c < 6 ? t.cells[c] : "";
			for (const auto& t : kFlText)
				if (g == std::string("fl.") + t.name) return c >= 0 && c < 3 ? t.cells[c] : "";
			return "";
		}

		// ---- the finished cards ----
		std::mutex g_mx;
		std::unordered_map<std::uint32_t, std::string> g_cards;
		std::unordered_map<std::uint32_t, std::string> g_lastLog;   // game thread
		// S441: why a priority onlooker (7.3) should speak, for SkyrimNet's speaker picker (interject_inline). Guarded by g_mx.
		std::unordered_map<std::uint32_t, std::string> g_notes;
		std::uint32_t g_next = 0;      // S452: whom the turn manager would have speak next (guarded by g_mx)
		std::string   g_nextNote;      // its line for SkyrimNet's speaker picker
		std::unordered_map<std::uint32_t, std::string> g_lastNote;   // game thread
		std::vector<Seat> g_seats;                                    // game thread (DT-5)
		std::unordered_map<std::uint32_t, double> g_keep;             // closing turn: keep the card until (g_mx)
		std::set<std::string> g_customOn;                             // S482: "<speaker>|<element>" logged as on (game thread)

		const char* Importance(int w) { return w >= 90 ? "overwhelming" : w >= 80 ? "strong" : w >= 60 ? "notable" : "background"; }
		bool HasKink(const std::vector<KinkEntry>& k, const char* key)
		{
			const int i = KinkFromKey(key);
			return std::any_of(k.begin(), k.end(), [&](const KinkEntry& e) { return e.kink == i; });
		}
		std::string Join(const std::vector<std::string>& v, const char* sep = ", ")
		{
			std::string s;
			for (const auto& x : v) s += (s.empty() ? "" : sep) + x;
			return s;
		}
		bool Partner(Role r) { return IsPartner(r); }   // S540: an ex is no partner
		std::string Lower(std::string v)   // S494m
		{
			for (auto& c : v) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			return v;
		}
		bool Male(RE::Actor* a) { return a && !IsFemale(a); }

		struct Who
		{
			RE::Actor* actor = nullptr;
			std::vector<Tie> ties;
		};

		bool IsDunmer(RE::Actor* a)
		{
			auto* r = a ? a->GetRace() : nullptr;
			const char* e = r ? r->GetFormEditorID() : nullptr;
			return e && std::string_view(e).find("DarkElf") != std::string_view::npos;
		}

		bool PublicPlace(RE::Actor* a)
		{
			if (auto* cell = a->GetParentCell(); cell && cell->IsExteriorCell()) return true;
			auto* loc = a->GetCurrentLocation();
			if (!loc) return false;
			for (const char* k : { "LocTypeInn", "LocTypeStore", "LocTypeTemple", "LocTypeCastle", "LocTypeGuild", "LocTypeJail" })
				if (loc->HasKeywordString(k)) return true;
			return false;
		}

		RE::TESFaction* FmrFaction()
		{
			static RE::TESFaction* f = [] {
				auto* d = RE::TESDataHandler::GetSingleton();
				auto* x = d ? d->LookupForm<RE::TESFaction>(0x02666B, "Fertility Mode.esm") : nullptr;
				return x ? x : RE::TESForm::LookupByEditorID<RE::TESFaction>("ImmersiveEffectsFaction");
			}();
			return f;
		}
		bool Fertile(RE::Actor* a)
		{
			auto* f = FmrFaction();
			return f && IsFemale(a) && a->IsInFaction(f) && a->GetFactionRank(f, a->IsPlayerRef()) == 118;
		}

		bool victimHere(const SceneInfo& s, RE::Actor* a) { return s.victims.contains(a->GetFormID()); }

		float Swell(const ActorFacts& f) { return std::max({ f.inflV, f.inflA, f.inflO }); }
		constexpr float kNotice = 0.25f;   // FHU's own "medium" size (register 96: SizeMid 25%)

		// S488 (D-DT94): each character's element draw in the current scene
		struct Draw
		{
			std::string                    scene;
			std::unordered_map<int, double> charge;   // element -> 0.1 .. 1 (absent = full)
			int                            focus = -1;
			int                            lines = 0, used = 0;   // lines spoken in this scene / lines the draw has moved on for
		};
		std::unordered_map<std::uint32_t, Draw> g_draw;
		constexpr double kDrop = 0.10, kRefill = 0.20;

		// S490: one step of the draw's refill (shared with the self-test): the last pick rests one line at 10 percent,
		// every other element refills 20 percent per line the character spoke
		void Refill(Draw& d)
		{
			for (int k = d.used; k < d.lines; ++k)
				for (auto& [el, c] : d.charge)
					if (!(k == d.used && el == d.focus)) c = std::min(1.0, c + kRefill);
			d.used = d.lines;
		}

		// a_sample (S452): build the text only, for the panel's sample card: no seat, note, log or stored card
		void Build(const SceneInfo& s, RE::Actor* me, bool onlooker, const std::vector<Who>& inScene, int watchers, const std::vector<Tie>& ties, double now,
			std::string* a_sample = nullptr)
		{
			const auto id = me->GetFormID();
			const auto& f = FactsOf(id);
			const auto kinks = KinkStore::Of(id);
			const bool factsOnly = Setting("card.style") >= 0.5f;   // S452 (the user): what is true, no reaction cues
			const bool victim = s.victims.contains(id);
			const bool forced = !s.victims.empty();
			int arousal = 0;
			const int col = ArousalColumn(id, arousal);

			std::array<bool, ElCount> on{};
			std::array<const char*, ElCount> via{};
			const auto set = [&](El e, bool yes, const char* why) {
				if (yes && !on[e]) {
					on[e] = true;
					via[e] = why;
				}
			};
			const Tie* loversWith = nullptr;
			bool partnerHere = false, partnerAway = false;
			bool fertileNow = false, eager = false, kinkOnly = false;   // S540: she ovulates / wants a baby by her bio / the Breeding kink without a fertile day
			std::vector<const Tie*> awayTies;                          // S494m: closed partners not in the scene
			std::vector<std::pair<const Tie*, RE::Actor*>> hereTies;   // S494m: partners in the scene

			for (const auto& t : ties) {
				if (t.hidden) continue;
				const bool here = std::any_of(inScene.begin(), inScene.end(), [&](const Who& w) {
					return w.actor != me && (w.actor->GetFormID() == t.otherRef || (!t.otherRef && w.actor->GetActorBase() && w.actor->GetActorBase()->GetFormID() == t.otherBase));
				});
				if (!onlooker) set(Familial, here && CategoryOf(t.role) == Category::Family, "tie");
				if (here && Partner(t.role)) {
					partnerHere = true;
					loversWith = &t;
					for (const auto& w : inScene)
						if (w.actor != me && (w.actor->GetFormID() == t.otherRef || (!t.otherRef && w.actor->GetActorBase() && w.actor->GetActorBase()->GetFormID() == t.otherBase)))
							hereTies.emplace_back(&t, w.actor);
				}
				if (!here && Partner(t.role) && !t.open) {   // S494m (D-DT142): an open pair is no cheating
					partnerAway = true;
					awayTies.push_back(&t);
				}
			}

			std::vector<RE::Actor*> others;
			for (const auto& w : inScene)
				if (w.actor != me) others.push_back(w.actor);

			int seatRank = 0;
			std::vector<std::string> notes;   // S494m: the card's lines about partners (D-DT142 / D-DT148 / D-DT152; draft text)
			std::string seatCue;               // S494m (D-DT152): the forced catch's event turn for this onlooker
			const std::string sceneKey = std::format("{}{}", s.sexlab ? "s" : "o", s.tid);
			const auto othersOf = [&](RE::Actor* x, bool a_victims) {
				std::vector<std::string> v;
				for (const auto& w : inScene)
					if (w.actor != x && w.actor != me && s.victims.contains(w.actor->GetFormID()) == a_victims) v.push_back(NameOf(w.actor));
				return v.empty() ? std::string("someone") : Join(v, " and ");
			};
			std::uint32_t seatTarget = 0;
			std::string roleNote, roleCls;   // S452: the line for SkyrimNet's speaker picker
			if (onlooker) {
				// S494m (D-DT148 / D-DT142 / D-DT152): a partner forced is not cheating; an open pair is allowed; a partner forcing someone cheats by force
				for (const auto& [t, pa] : hereTies) {
					if (inScene.size() < 2) break;
					const auto pid = pa->GetFormID();
					if (s.victims.contains(pid)) {
						set(PartnerForced, true, "partner forced");
						notes.push_back(std::format("{} is being forced by {}.", NameOf(pa), othersOf(pa, false)));
						seatCue = std::format("{} sees {} forced by {}.", NameOf(me), NameOf(pa), othersOf(pa, false));
					} else if (t->open) {
						notes.push_back(std::format("{} and you have an open relationship: this is allowed between you.", NameOf(pa)));
					} else {
						set(Cheated, true, t->source == Source::Maras ? "MARAS partner" : "onlooker tie");
						if (forced) {
							notes.push_back(std::format("{} is forcing {}, in front of you.", NameOf(pa), othersOf(pa, true)));
							seatCue = std::format("{} sees {} forcing {}.", NameOf(me), NameOf(pa), othersOf(pa, true));
						} else if (!a_sample) {
							std::vector<std::uint32_t> with;
							for (const auto& w : inScene)
								if (w.actor != pa && w.actor != me) with.push_back(w.actor->GetFormID());
							MarasNoteBetrayed(sceneKey, id, pid, with, col);   // D-DT149
						}
					}
				}
				// S441 (the user's test: Ronja spoke, not Alvor): the priority onlooker classes of 7.3, order cuckolded > enemies > family
				int rank = 0;
				std::string note, cls;
				const char* his = IsFemale(me) ? "her" : "his";
				const auto partnersOf = [&](RE::Actor* x) {
					std::vector<std::string> v;
					for (const auto& w : inScene)
						if (w.actor != x && w.actor != me) v.push_back(NameOf(w.actor));
					return v.empty() ? std::string("themselves") : Join(v, " and ");
				};
				for (const auto& t : ties) {
					if (t.hidden) continue;
					for (const auto& w : inScene) {
						if (w.actor == me || !(w.actor->GetFormID() == t.otherRef || (!t.otherRef && w.actor->GetActorBase() && w.actor->GetActorBase()->GetFormID() == t.otherBase))) continue;
						std::string rel = RoleName(Counterpart(t.role, IsFemale(w.actor)));
						for (auto& c : rel) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
						const int r = Partner(t.role) && inScene.size() >= 2 ? 3 : CategoryOf(t.role) == Category::Family ? 1 : 0;
						if (r > rank) {
							rank = r;
							seatTarget = w.actor->GetFormID();
							const bool pf = r == 3 && s.victims.contains(w.actor->GetFormID());   // S494m (D-DT148)
							cls = r == 3 ? (pf ? "partner forced" : t.open ? "open partner" : "cuckolded") : "family";
							if (!t.label.empty()) rel = Lower(t.label);
							note = pf ? std::format("Right now {} is watching {} {} {} being forced by {}: a personal stake and a strong reason to speak up.",
											NameOf(me), his, rel, NameOf(w.actor), partnersOf(w.actor)) :
							            std::format("Right now {} is watching {} {} {} have sex with {}: a personal stake and a strong reason to speak up.",
											NameOf(me), his, rel, NameOf(w.actor), partnersOf(w.actor));
						}
					}
				}
				for (const auto& w : inScene) {
					const auto& o = FactsOf(w.actor->GetFormID());
					if (rank < 2 && o.realDefeat && o.beatenBy == id) {
						rank = 2;
						seatTarget = w.actor->GetFormID();
						cls = "enemy";
						note = std::format("Right now {} is watching {}, whom {} beat in a fight, have sex with {}: a strong reason to speak up.",
							NameOf(me), NameOf(w.actor), IsFemale(me) ? "she" : "he", partnersOf(w.actor));
					}
				}
				seatRank = victimHere(s, me) ? 0 : rank;
				if (!victimHere(s, me) && rank > 0) {
					roleNote = note;
					roleCls = "priority onlooker (" + cls + ")";
				} else {   // S452: a regular onlooker leaves the talk to the scene
					roleNote = std::format("{} is only watching the scene from nearby: {} leaves the talking to those in it unless spoken to, or something truly calls for a word.",
						NameOf(me), IsFemale(me) ? "she" : "he");
					roleCls = "onlooker";
				}
			} else {
				// S452 (the user: the people in the scene are the main speakers): counter SkyrimNet's "[IN SCENE] speaks only if addressed"
				if (!me->IsPlayerRef()) {
					std::vector<std::string> with;
					for (auto* a : others) with.push_back(NameOf(a));
					roleNote = std::format("{} is in the middle of the scene{}: one of its main voices. {} may speak up unaddressed whenever the moment calls for it.",
						NameOf(me), with.empty() ? std::string{} : " with " + Join(with, " and "), IsFemale(me) ? "She" : "He");
					roleCls = "participant";
				}
				set(Animal, std::any_of(others.begin(), others.end(), [](RE::Actor* a) { return !IsHumanoid(a); }), "race");
				set(Rape, victim, s.sexlab ? "SexLab victim" : "OStimNet / DeD victim");
				// S494m (D-DT142): MARAS decides who cheats with MARAS's own partners; Dirty Talk's own and the game's ties keep the old rule.
				// (D-DT152): in a forced scene the aggressor cheats by force; the victim never cheats.
				bool dtAway = false, mAway = false;
				for (const auto* t : awayTies) (t->source == Source::Maras ? mAway : dtAway) = true;
				int mc = -1;
				for (auto* a : others)
					if (const int v = MarasCheating(id, a->GetFormID()); v >= 0) mc = std::max(mc, v);
				// S540: the player's tag overrides a MARAS partner of someone here: MARAS's own test no longer fits, the ties decide
				const auto overridden = [](const std::vector<Tie>& v) {
					return std::any_of(v.begin(), v.end(), [](const Tie& t) { return t.source == Source::Maras && t.hidden && Partner(t.role); });
				};
				if (mc >= 0 && (overridden(ties) || std::any_of(inScene.begin(), inScene.end(), [&](const Who& w) { return w.actor != me && overridden(w.ties); }))) mc = -1;
				const bool cheat = !partnerHere && !others.empty() && (dtAway || (mc < 0 ? mAway : mc == 1));
				set(Cheating, !victim && !forced && cheat, mc == 1 ? "MARAS" : "tie");
				set(ForceCheat, !victim && forced && !partnerHere && !others.empty() && (dtAway || mAway), "forced, partner away");
				if (on[ForceCheat] && !a_sample) {
					static std::set<std::string> logged;
					if (logged.insert(std::format("{}|{:08X}", sceneKey, id)).second)
						SKSE::log::info("[DeD.DT] forced cheating: {} betrays {} by forcing {} -- S494m", NameOf(me), awayTies.front()->otherName, othersOf(me, true));
				}
				if (victim && (dtAway || mAway))   // D-DT152: the victim is not cheating
					notes.push_back(std::format("This is not your doing: {} would see it as an attack on you, not a betrayal.", awayTies.front()->otherName));
				set(Submissive, !victim && (s.subs.contains(id) || f.downed || f.restrained || f.tied), s.subs.contains(id) ? "scene role" : "DeD state");
				set(Submissive, victim && HasKink(kinks, "submissive"), "kink");   // S494k (the user): a submissive victim's kink shows
				const bool maleHere = std::any_of(others.begin(), others.end(), [](RE::Actor* a) { return Male(a) && IsHumanoid(a); });
				const bool fertileHere = std::any_of(others.begin(), others.end(), [](RE::Actor* a) { return Fertile(a); });
				// S540 (the user): only when she is really ovulating, or with the Breeding kink alone. Without the kink her bio decides
				// between wanting a baby, fearing one and no word about it; what is forced keeps the worry
				const bool breeding = HasKink(kinks, "breeding");
				fertileNow = Fertile(me) && maleHere;
				if (fertileNow && !breeding && !victim && !forced && !s.nonConsent && Setting("bio.check") >= 0.5f) {
					if (!a_sample) BabyAsk(me);
					const auto b = BabySays(id);
					eager = b == Baby::Wants;
					if (b == Baby::Wants || b == Baby::Fears || (b == Baby::Unknown && !BioChecksOn())) set(Ovulation, true, eager ? "cycle, wants a baby" : "cycle");
				} else {
					set(Ovulation, fertileNow, "cycle");
				}
				set(Ovulation, Male(me) && fertileHere && breeding, "partner's cycle");
				if (!on[Ovulation] && breeding && !victim && (IsFemale(me) ? maleHere : std::any_of(others.begin(), others.end(), [](RE::Actor* a) { return IsFemale(a) && IsHumanoid(a); }))) {
					set(Ovulation, true, "Breeding kink");
					kinkOnly = true;
				}

				if (!victim) {   // D-DT62: the victim of a forced scene keeps to the planner's rows
					const bool winner = f.role == "victor" || std::any_of(others.begin(), others.end(), [&](RE::Actor* a) {
						const auto& o = FactsOf(a->GetFormID());
						return (o.realDefeat && o.beatenBy == id) || o.groundAggressor == id;
					});
					const bool otherSpanked = std::any_of(others.begin(), others.end(), [](RE::Actor* a) { return FactsOf(a->GetFormID()).spank > 0; });
					set(Rough, winner, "DeD defeat");
					set(Rough, f.spank > 0 || otherSpanked, "DeD spanking");
					set(Rough, s.Tag({ "rough", "aggressive", "forced" }) || s.Act(0, { "pullinghair", "holdingneck" }) || forced || s.nonConsent, "scene tags");
					set(Bound, f.tied || f.restrained, "DeD restraint");
					set(Bound, f.bonds, "worn restraint");
					set(Bound, std::any_of(others.begin(), others.end(), [](RE::Actor* a) {
						const auto& o = FactsOf(a->GetFormID());
						return o.tied || o.restrained || o.bonds;
					}), "partner bound");
					set(Bound, s.Tag({ "bound", "yoke", "cuffs", "armbinder" }), "scene tags");
					set(Group, inScene.size() >= 3, "headcount");
					set(Watched, watchers > 0, "onlookers");
					set(Risk, watchers == 0 && PublicPlace(me), "place");
					set(Cum, f.cum, "Cum v2");
					set(Cum, Swell(f) >= kNotice, "FHU");
					set(Cum, std::any_of(others.begin(), others.end(), [](RE::Actor* a) {
						const auto& o = FactsOf(a->GetFormID());
						return o.cum || Swell(o) >= kNotice;
					}), "partner's cum state");
					set(Cum, s.Act(id, { "facial", "cumonchest", "cumonbutt", "cumonvulva" }) || s.Tag({ "facial", "chestcum", "cumonbody" }), "scene tags");
					set(Anal, s.Act(id, { "analsex", "analfingering", "analtoying", "analfisting" }) || (s.sexlab && s.Tag({ "anal" })), "scene tags");
					set(Oral, s.Act(id, { "blowjob", "deepthroat", "cunnilingus", "lickingvagina", "lickingpenis", "oralsex" }) ||
							  (s.sexlab && s.Tag({ "oral", "blowjob", "cunnilingus", "69" })), "scene tags");
					set(Toys, s.Act(id, { "vaginaltoying", "analtoying" }) || (s.sexlab && s.Tag({ "dildo", "toys" })), "scene tags");
					set(Feet, s.Act(id, { "footjob", "kissingfoot", "kissingfeet" }) || (s.sexlab && s.Tag({ "footjob", "feet" })), "scene tags");
					set(Dunmer, std::any_of(others.begin(), others.end(), [](RE::Actor* a) { return IsDunmer(a); }), "race");
				}
			}

			// which row, which weight
			struct Row { int el; int weight; bool kink; const char* kkey = ""; };   // S494k: kkey = the kink it fulfils
			std::vector<Row> rows;
			const bool planner = std::any_of(std::begin(kEl), std::end(kEl), [&](const ElDef& d) { return d.planner && on[&d - kEl] && Setting(std::string("elw.") + d.key) > 0.0f; });
			for (int e = 0; e < ElCount; ++e) {
				const int w = static_cast<int>(Setting(std::string("elw.") + kEl[e].key));
				if (!on[e] || w <= 0) continue;
				const char* kinkKey = e == Group && inScene.size() >= 4 ? "gangbang" : kEl[e].kink;
				bool kink = HasKink(kinks, kinkKey);
				if (e == Rape && kink && f.realDefeat && col == 0) kink = false;   // D-DT63: a real defeat starts on the no-kink row
				if (!kink && kEl[e].ordinary && planner && Setting("card.quiet") >= 0.5f) continue;   // D-DT61
				rows.push_back({ e, w, kink, kinkKey });
			}
			// S482 (DT-3b, 4.9 B-C): the player's custom elements; victims and onlookers get none (D-DT62)
			std::vector<CustomElement> cust;
			if (!onlooker && !victim) cust = CustomElements();
			const auto lc = [](std::string v) {
				for (auto& c : v) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
				return v;
			};
			const auto stateOf = [](const ActorFacts& x, const std::string& v) {
				if (v == "cum") return x.cum;
				if (v == "inflation") return Swell(x) >= kNotice;
				if (v == "bound") return x.tied || x.restrained || x.bonds;
				if (v == "downed") return x.downed || x.onGround || x.realDefeat;
				if (v == "spanked") return x.spank > 0;
				if (v == "tattooed") return !x.mark.empty();
				if (v == "tears") return x.tears;
				return false;
			};
			const auto holds = [&](const CustomCond& c) {
				const std::string v = lc(c.value);
				bool r = false;
				if (c.kind == "words") {
					std::string_view rest(v);
					while (!r) {
						const auto p = rest.find(',');
						std::string w(rest.substr(0, p));
						const auto a = w.find_first_not_of(' ');
						w = a == std::string::npos ? std::string{} : w.substr(a, w.find_last_not_of(' ') - a + 1);
						if (!w.empty())
							r = s.tags.contains(w) || std::any_of(s.acts.begin(), s.acts.end(), [&](const SceneAct& x) { return lc(x.type) == w; });
						if (p == std::string_view::npos) break;
						rest.remove_prefix(p + 1);
					}
				} else if (c.kind == "kind") {
					r = std::any_of(others.begin(), others.end(), [&](RE::Actor* a) {
						return v == "creature" ? !IsHumanoid(a) : v == "humanoid" ? IsHumanoid(a) : v == "male" ? Male(a) : v == "female" ? IsFemale(a) : false;
					});
				} else if (c.kind == "race") {
					r = !v.empty() && std::any_of(others.begin(), others.end(), [&](RE::Actor* a) {
						auto* race = a->GetRace();
						if (!race) return false;
						const char* e = race->GetFormEditorID();
						const char* n = race->GetName();
						return (e && lc(e).find(v) != std::string::npos) || (n && lc(n).find(v) != std::string::npos);
					});
				} else if (c.kind == "rel") {
					for (const auto& t : ties) {
						if (t.hidden || (lc(RoleName(t.role)) != v && lc(RoleKey(t.role)) != v)) continue;
						r = r || std::any_of(inScene.begin(), inScene.end(), [&](const Who& w) {
							return w.actor != me && (w.actor->GetFormID() == t.otherRef ||
														(!t.otherRef && w.actor->GetActorBase() && w.actor->GetActorBase()->GetFormID() == t.otherBase));
						});
					}
				} else if (c.kind == "state") {
					r = c.partner ? std::any_of(others.begin(), others.end(), [&](RE::Actor* a) { return stateOf(FactsOf(a->GetFormID()), v); }) : stateOf(f, v);
				} else if (c.kind == "count") {
					int n = 0;
					try {
						n = std::stoi(v);
					} catch (...) {
					}
					r = n >= 2 && static_cast<int>(inScene.size()) >= n;
				} else if (c.kind == "watched") {
					r = watchers > 0;
				} else if (c.kind == "place") {
					auto* cell = me->GetParentCell();
					r = v == "public" ? PublicPlace(me) : v == "exterior" ? (cell && cell->IsExteriorCell()) : v == "interior" ? (cell && !cell->IsExteriorCell()) : false;
				} else if (c.kind == "scene") {
					const bool hard = forced || s.nonConsent;
					r = v == "forced" ? hard : v == "consensual" ? !hard : false;
				} else if (c.kind == "speaker") {
					r = v == "male" ? Male(me) : v == "female" ? IsFemale(me) : false;
				}
				return c.neg ? !r : r;
			};
			for (std::size_t i = 0; i < cust.size(); ++i) {
				const auto& e = cust[i];
				const std::string logKey = std::format("{:08X}|{}", id, e.id);
				const bool yes = e.weight > 0 && !e.conds.empty() && std::all_of(e.conds.begin(), e.conds.end(), holds);
				if (!a_sample) {
					if (yes && g_customOn.insert(logKey).second) {
						std::string why;
						for (const auto& c : e.conds) why += (why.empty() ? "" : " and ") + CondText(c);
						SKSE::log::info("[DT] element {} ON for {} via custom {} -- S482", e.name, NameOf(me), why);
					} else if (!yes) {
						g_customOn.erase(logKey);
					}
				}
				if (!yes) continue;
				const bool kink = !e.kink.empty() && HasKink(kinks, e.kink.c_str());
				if (!kink && e.everyday && planner && Setting("card.quiet") >= 0.5f) continue;   // D-DT61
				rows.push_back({ ElCount + static_cast<int>(i), e.weight, kink, e.kink.c_str() });
			}
			const auto rowName = [&](const Row& r) -> std::string { return r.el == Ovulation && kinkOnly ? "Breeding" : r.el < ElCount ? kEl[r.el].name : cust[r.el - ElCount].name; };
			const auto rowCell = [&](const Row& r, int c) -> std::string {
				if (r.el < ElCount) return CueText(kEl[r.el].key, (r.kink || (r.el == Ovulation && eager) ? 3 : 0) + c);   // S540: eager = the kink's lines, not the kink
				const auto& cells = cust[r.el - ElCount].cells;
				for (const int k : { (r.kink ? 3 : 0) + c, c, (r.kink ? 3 : 0) + 1, 1 })   // an empty cell borrows its neighbor
					if (!cells[k].empty()) return cells[k];
				return "...";
			};
			std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.weight > b.weight; });
			// S488 (D-DT94, the user's ruling): the element draw. Chance by natural weight times the element's charge for this
			// scene. The drawn element drops to 10 percent; at each line the character speaks every element refills 20 percent
			// (the last pick rests one line first: full again after six of their lines) and a new one is drawn. The focus holds between their lines.
			int focus = -1;
			if (Setting("card.draw") >= 0.5f && rows.size() >= 2) {
				const std::string sk = std::format("{}{}", s.sexlab ? "s" : "o", s.tid);
				Draw scratch;
				Draw& d = a_sample ? scratch : g_draw[id];
				if (d.scene != sk) d = Draw{ sk };
				const auto charge = [&](int el) { const auto it = d.charge.find(el); return it == d.charge.end() ? 1.0 : it->second; };
				const bool live = d.focus >= 0 && std::any_of(rows.begin(), rows.end(), [&](const Row& r) { return r.el == d.focus; });
				if (!live || d.lines > d.used) {
					Refill(d);   // the last pick rests one line at 10 percent (S490: shared with the self-test)
					std::vector<double> p;
					for (const auto& r : rows) p.push_back(std::max(0.01, r.weight * charge(r.el) * (r.kink ? 2.0 : 1.0)));   // S494k (the user): a fulfilled kink counts double
					static std::mt19937 rng{ std::random_device{}() };
					const auto pick = std::discrete_distribution<std::size_t>(p.begin(), p.end())(rng);
					double sum = 0.0;
					for (const auto x : p) sum += x;
					d.focus = rows[pick].el;
					d.charge[d.focus] = kDrop;
					if (!a_sample) {
						std::string pool;
						for (std::size_t i = 0; i < rows.size(); ++i) pool += std::format("{}{} {:.0f}", i ? ", " : "", rowName(rows[i]), p[i]);
						SKSE::log::info("[DT] card {}: focus element {} drawn ({:.0f} percent; weight x charge: {}) -- S488", NameOf(me), rowName(rows[pick]),
							100.0 * p[pick] / sum, pool);
					}
				}
				focus = d.focus;
				const auto it = std::find_if(rows.begin(), rows.end(), [&](const Row& r) { return r.el == focus; });
				std::rotate(rows.begin(), it, it + 1);
			}
			// S494k (the user): fulfilled kinks follow the focus and are always written out in full; only the first billing changes
			std::stable_partition(rows.begin() + (focus >= 0 && !rows.empty() ? 1 : 0), rows.end(), [](const Row& r) { return r.kink; });

			// ---- the text ----
			std::vector<std::string> names;
			for (auto* a : others) names.push_back(NameOf(a));
			std::string out = onlooker ? std::format("You are watching {} having sex.", Join(names, " and ")) :
			                  others.empty() ? std::string("You are pleasuring yourself.") :
			                  std::format("You are having sex with {}.", Join(names, " and "));
			if (forced) {
				std::vector<std::string> v;
				for (const auto vid : s.victims) v.push_back(vid == id ? "you" : NameOf(vid));
				out += std::format(" It is forced on {}.", Join(v, " and "));
			}
			for (const auto& n : notes) out += "\n" + n;   // S494m
			if (!a_sample)
				if (const auto m = MarasCardNote(id); !m.empty()) out += "\n" + m;   // S494m (D-DT153)
			if (!rows.empty() && factsOnly) {   // S452: the elements by name only
				std::vector<std::string> what;
				for (const auto& r : rows) what.push_back(std::format("{}{}", rowName(r), r.kink ? " (your kink)" : ""));
				out += "\nWhat is going on: " + Join(what) + ".";
			} else if (!rows.empty()) {
				out += "\nHow you react (the one in [brackets] fits you now; further right as you grow more aroused):";
				std::vector<std::string> rest;
				for (std::size_t i = 0; i < rows.size(); ++i) {
					const auto& r = rows[i];
					if (i >= 3 && !r.kink) {   // D-DT2 (S494k: a fulfilled kink is never cut)
						rest.push_back(rowName(r));
						continue;
					}
					out += std::format("\n- {} ({}{}{}): ", rowName(r), Importance(r.weight), r.kink ? ", your kink" : "", r.el == focus ? ", on your mind right now" : "");
					for (int c = 0; c < 3; ++c) {
						const auto t = rowCell(r, c);
						out += std::format("{}{}", c ? " -> " : "", c == col ? "[" + t + "]" : t);
					}
				}
				if (!rest.empty()) out += "\n- Also in play: " + Join(rest) + ".";
			}

			// DeD facts (4.7 C): what is, never how to feel
			std::vector<std::string> facts, factLog;
			if (Setting("card.facts") >= 0.5f && !onlooker) {
				const auto fact = [&](std::string t, const char* log) {
					if (t.size() > kMaxText) t.resize(kMaxText);
					facts.push_back(std::move(t));
					factLog.push_back(log);
				};
				if (f.realDefeat) fact(f.beatenBy && f.beatenBy != id ? std::format("{} beat you in a fight and you are at their mercy.", NameOf(f.beatenBy)) :
				                                  std::string("You were beaten in a fight and are at their mercy."), "defeat");
				else if (f.onGround && f.groundAggressor) fact(std::format("{} has just forced you to the ground.", NameOf(f.groundAggressor)), "ground");
				for (auto* a : others) {
					const auto& o = FactsOf(a->GetFormID());
					if (o.realDefeat && o.beatenBy == id) fact(std::format("You beat {} in a fight.", NameOf(a)), "victor");
				}
				if (f.tied || f.restrained || f.bonds) fact("Your hands are bound.", "bound");
				if (Swell(f) >= kNotice) fact(f.inflV >= kNotice && fertileNow ? std::string("Your belly is swollen with cum, on a fertile day.") :
				                              f.plug ? std::string("Your belly is swollen with cum and a plug holds it in.") : std::string("Your belly is visibly swollen with cum."), "inflation");
				if (f.cum) fact(f.cumPlaces.empty() ? std::string("There is cum on you.") : std::format("There is cum on your {}.", Join(f.cumPlaces)), "cum");
				for (auto* a : others) {
					const auto& o = FactsOf(a->GetFormID());
					if (Swell(o) >= kNotice) fact(std::format("{}'s belly is visibly swollen with cum.", NameOf(a)), "partner inflation");
					else if (o.cum) fact(std::format("There is cum on {}.", NameOf(a)), "partner cum");
				}
				if (f.spank > 0) fact("Your ass is sore and red from spanking.", "spanking");
				if (!f.mark.empty()) fact(std::format("A tattoo shows on you{}: {}.", f.markForced ? ", put there by force" : "", f.mark), "tattoo");
				if (f.tears) fact("There are tears on your face.", "tears");
				if (facts.size() > 2) facts.resize(2);   // D-DT60
				if (!facts.empty()) out += "\nFacts: " + Join(facts, " ");
			}

			// flavor cues (4.7 B): two at a time, the favored ones first, the others in turn
			std::vector<std::string> flavors;
			if (factsOnly && !victim) {   // S452: every own kink, named and described, no cues
				std::vector<std::string> own;
				for (const auto& e : kinks) own.push_back(std::format("{} ({})", KinkAt(e.kink).name, KinkAt(e.kink).desc));
				if (!own.empty()) out += "\nYour kinks: " + Join(own, "; ") + ".";
			} else if (Setting("card.flavor") >= 0.5f && !victim) {
				const bool rough = on[Rough];
				const auto favored = [&](std::string_view k) {
					if (k == "dominant") return f.role == "victor" || (!s.subs.empty() && !s.subs.contains(id)) || (forced && !victim);
					if (k == "bdsm") return on[Bound] || f.spank > 0;
					if (k == "degradation") return f.cum || f.tears || f.markForced;
					if (k == "poligamy") return inScene.size() >= 3;
					if (k == "master-slave") return on[Bound] || f.markForced;
					if (k == "chastity") return f.chastity;
					if (k == "orgasm-control") return std::any_of(others.begin(), others.end(), [](RE::Actor* a) { int v = 0; return ArousalColumn(a->GetFormID(), v) == 2; });
					if (k == "sensory-deprivation") return f.blind;
					if (k == "teasing") return now - s.start < 45.0;
					if (k == "slow-and-sensual") return !rough && s.intent == "romantic";
					if (k == "pussy-worship") return s.Act(id, { "cunnilingus", "lickingvagina" }) || (s.sexlab && s.Tag({ "cunnilingus" }));
					if (k == "boob-worship") return s.Act(id, { "gropingbreast", "boobjob" });
					if (k == "ass-worship") return s.Act(id, { "gropingbutt" }) || std::any_of(others.begin(), others.end(), [](RE::Actor* a) { return FactsOf(a->GetFormID()).spank > 0; });
					if (k == "penis-worship") return s.Act(id, { "blowjob", "handjob" }) || (s.sexlab && s.Tag({ "blowjob", "handjob" }));
					if (k == "voyeurism") return onlooker;
					return false;
				};
				const bool womanHere = std::any_of(others.begin(), others.end(), [](RE::Actor* a) { return IsFemale(a) && IsHumanoid(a); });
				const bool manHere = std::any_of(others.begin(), others.end(), [](RE::Actor* a) { return Male(a) && IsHumanoid(a); });
				std::vector<const FlText*> first, turn;
				for (const auto& t : kFlText) {
					int k = -1;
					for (const auto& e : kinks)
						if (std::string_view(KinkAt(e.kink).name) == t.name) k = e.kink;
					if (k < 0) continue;
					const std::string_view key = KinkAt(k).key;
					if ((key == "pussy-worship" || key == "boob-worship") && !womanHere) continue;
					if (key == "penis-worship" && !manHere) continue;
					if (key == "ass-worship" && others.empty()) continue;
					if ((key == "voyeurism") != onlooker) continue;   // S452: an onlooker gets Voyeurism only; a participant never
					if (key == "slow-and-sensual" && rough) continue;
					(favored(key) ? first : turn).push_back(&t);
				}
				// S482 (DT-3b): custom kinks with cues take their turn as flavor cues (4.9 A)
				std::vector<CustomKink> ck;
				for (const auto& e : kinks)
					if (KinkAt(e.kink).custom && !KinkAt(e.kink).gone)
						if (auto c = CustomKinkOf(KinkAt(e.kink).key); c && (!c->cues[0].empty() || !c->cues[1].empty() || !c->cues[2].empty())) ck.push_back(std::move(*c));
				std::vector<FlText> cfl;
				cfl.reserve(ck.size());
				for (const auto& c : ck) cfl.push_back({ c.name.c_str(), { c.cues[0].c_str(), c.cues[1].c_str(), c.cues[2].c_str() } });
				for (const auto& t : cfl) turn.push_back(&t);
				const auto shift = static_cast<std::size_t>(now / 20.0);
				if (first.size() > 2) std::rotate(first.begin(), first.begin() + static_cast<std::ptrdiff_t>(shift % first.size()), first.end());
				if (turn.size() > 1) std::rotate(turn.begin(), turn.begin() + static_cast<std::ptrdiff_t>(shift % turn.size()), turn.end());
				first.insert(first.end(), turn.begin(), turn.end());
				if (first.size() > 2) first.resize(2);
				if (!first.empty()) out += "\nYour own kinks (the one in [brackets] fits you now):";
				for (const auto* t : first) {
					const std::string group = std::string("fl.") + t->name;
					std::string line;
					const bool mine = t >= cfl.data() && t < cfl.data() + cfl.size();
					for (int c = 0; c < 3; ++c) {
						std::string x = mine ? std::string(t->cells[c]) : CueText(group, c);
						if (mine && x.empty()) x = *t->cells[1] ? t->cells[1] : *t->cells[0] ? t->cells[0] : t->cells[2];
						line += std::format("{}{}", c ? " -> " : "", c == col ? "[" + x + "]" : x);
					}
					out += std::format("\n- {}: {}", t->name, line);
					flavors.push_back(t->name);
				}
			}
			// kinks with no row of their own
			if (!onlooker && !victim && !factsOnly) {
				std::vector<std::string> plain;
				for (const auto& e : kinks) {
					const std::string_view k = KinkAt(e.kink).key;
					if (k == "bloody-sex" || k == "necrophilia") plain.push_back(KinkAt(e.kink).name);
				}
				if (!plain.empty()) out += "\nYou also like: " + Join(plain) + ".";
			}
			// S494k (the user: all kinks are always shown to the LLM): every own kink not already on the card, by name
			if (!(factsOnly && !victim)) {
				std::set<std::string> shown;
				for (const auto& r : rows)
					if (r.kink && r.kkey && *r.kkey) shown.insert(r.kkey);
				std::vector<std::string> other;
				for (const auto& e : kinks) {
					const auto& d = KinkAt(e.kink);
					if (d.group != 0 || d.gone || shown.contains(d.key)) continue;
					if (std::find(flavors.begin(), flavors.end(), std::string(d.name)) != flavors.end()) continue;
					const std::string_view k = d.key;
					if (!onlooker && !victim && (k == "bloody-sex" || k == "necrophilia")) continue;
					other.push_back(d.name);
				}
				if (!other.empty()) out += "\n" + std::string(onlooker ? "Your kinks" : rows.empty() && flavors.empty() ? "Your kinks" : "Your other kinks") +
				                           " (part of you, whether or not they come up now): " + Join(other) + ".";
			}

			// who is here to you (6.7)
			std::vector<std::string> rel;
			for (const auto& w : inScene) {
				if (w.actor == me) continue;
				std::vector<std::string> roles;
				const auto oid = w.actor->GetFormID();
				const auto obase = w.actor->GetActorBase() ? w.actor->GetActorBase()->GetFormID() : 0;
				// the other's ties to the speaker say what the other is to the speaker
				for (const auto& t : w.ties) {
					if (t.hidden || (t.otherRef != id && !(t.otherRef == 0 && me->GetActorBase() && t.otherBase == me->GetActorBase()->GetFormID()))) continue;
					std::string r = t.label.empty() ? std::string(RoleName(t.role)) : t.label;   // S494m: MARAS's word
					if (!r.empty()) r[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(r[0])));
					roles.push_back("your " + r);
				}
				// S540: MARAS's exes are ties now (Sources.cpp), named by the loop above
				(void)obase;
				if (!roles.empty()) rel.push_back(std::format("{} is {}.", NameOf(w.actor), Join(roles)));
			}
			if (!rel.empty()) out += "\nWho is here to you: " + Join(rel, " ");
			// S540: Lovers Ledger's history with the people in the scene; nothing about it where something is forced
			if (!onlooker && !forced && !s.nonConsent) {
				std::vector<std::string> hist;
				for (auto* a : others) {
					if (hist.size() >= 2 || !IsHumanoid(a)) continue;
					const auto oid = a->GetFormID();
					if (!a_sample) LedgerAsk(id, oid, std::format("{}@{:.0f}", sceneKey, s.start));   // scene numbers are used again: the start tells them apart
					const bool couple = DynCount(id, oid) > 0 || std::any_of(ties.begin(), ties.end(), [&](const Tie& t) { return CategoryOf(t.role) == Category::Romance && t.otherRef == oid; });
					if (auto h = HistoryLine(id, oid, couple); !h.empty()) hist.push_back(std::move(h));
				}
				if (!hist.empty()) out += "\n" + Join(hist, " ");
			}

			// S494k (the user): orientation and Sexual Behavior traits as a quiet base, never the focus (draft wording)
			if (Setting("card.nature") >= 0.5f)
				if (const auto n = NatureText(id, true); !n.empty()) out += "\nIn the background (who you are, not what this moment is about): " + n + ".";
			static constexpr const char* kCol[3] = { "barely aroused", "slightly aroused", "fully aroused" };
			if (!a_sample)   // S478 (D-DT75): the scene's phase
				if (const auto ph = ScenePhaseLine(std::format("{}{}", s.sexlab ? "s" : "o", s.tid)); !ph.empty()) out += "\n" + ph;
			out += std::format("\nYour arousal: {} ({} of 100).", kCol[col], arousal);
			if (!factsOnly) {
				if (loversWith && !onlooker && !victim && Setting("elw.lovers") > 0.0f) out += " " + CueText("guide", 0);
				if (rows.empty()) out += " " + CueText("guide", 1);
				out += "\nUse the card for how you feel and what you bring up. Say it in your own words and voice; never read the card aloud or name its headings.";
			} else {
				out += "\nThis card is what is true for you right now. How you feel about it and what you say is yours to decide; never read the card aloud or name its headings.";
			}

			for (auto& c : out)
				if (c == '{') c = '(';
				else if (c == '}') c = ')';

			if (a_sample) {
				*a_sample = std::move(out);
				return;
			}
			// S452: the speaker-picker note (setting turn.steer; the priority onlooker's line of S441 is one of them)
			if (Setting("turn.steer") < 0.5f) roleNote.clear();
			if (!roleNote.empty()) {
				if (g_lastNote[id] != roleNote) {
					g_lastNote[id] = roleNote;
					SKSE::log::info("{} interject {}: {}", kTag, NameOf(me), roleCls);
				}
				std::lock_guard lk(g_mx);
				g_notes[id] = roleNote;
			}

			// sentinels (spec 11), only when something changed
			std::string log;
			for (const auto& r : rows) log += std::format("{}{}/{} via {}", log.empty() ? "" : "; ", r.el < ElCount ? std::string(kEl[r.el].key) : rowName(r), r.kink ? "kink" : "plain", r.el < ElCount ? via[r.el] : "custom");   // S540: a custom element is not in kEl
			log = std::format("style={} elements=[{}] facts=[{}] flavor=[{}] kinks={} cell={} cls={}", factsOnly ? "facts" : "guide", log, Join(factLog), Join(flavors), kinks.size(),
				col == 0 ? "low" : col == 1 ? "mid" : "high", onlooker ? "onlooker" : victim ? "victim" : "participant");
			if (g_lastLog[id] != log) {
				g_lastLog[id] = log;
				SKSE::log::info("{} card {}: {} arousal={} len={}", kTag, NameOf(me), log, arousal, out.size());
			}
			// DT-5: the seat of this card (whom a turn addresses: a priority onlooker's relative, else the player, else the first other)
			if (!seatTarget) {
				for (auto* a : others)
					if (a->IsPlayerRef()) seatTarget = a->GetFormID();
				if (!seatTarget && !others.empty()) seatTarget = others.front()->GetFormID();
			}
			g_seats.push_back({ id, std::format("{}{}", s.sexlab ? "s" : "o", s.tid), onlooker, me->IsPlayerRef(), s.sexlab, onlooker ? seatRank : 0, seatTarget, onlooker ? seatCue : std::string{} });
			std::lock_guard lk(g_mx);
			g_cards[id] = std::move(out);
		}
	}

	void CardsRebuild(const std::vector<RE::Actor*>& a_loaded, double a_now)
	{
		std::set<std::uint32_t> made;
		g_seats.clear();
		if (Setting("card.on") >= 0.5f && Setting("dt.on") >= 0.5f) {   // S452: the master switch
			for (const auto& s : Scenes()) {
				if (!s.sex) continue;   // S534: no cards in a hug or a dance
				std::vector<Who> in;
				bool child = false;
				for (const auto id : s.actors) {
					auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
					if (!a) continue;
					child = child || a->IsChild();
					in.push_back({ a, {} });
				}
				if (child || in.empty()) {   // R0: nothing at all about this scene
					if (child) SKSE::log::warn("{} card: a scene with a child in it gets no card", kTag);
					continue;
				}
				// S540: a marriage only the game knows of: does the bio still have it?
				const auto askSpouses = [](RE::Actor* a, const std::vector<Tie>& v) {
					for (const auto& t : v)
						if (!t.hidden && (t.source == Source::Bio || (t.source == Source::Game && (t.role == Role::Husband || t.role == Role::Wife)))) SpouseAsk(a, t.otherRef, t.otherBase, t.otherName);
				};
				for (auto& w : in) {
					w.ties = TiesOf(w.actor);
					askSpouses(w.actor, w.ties);
				}
				std::vector<RE::Actor*> watchers;
				for (auto* o : a_loaded) {
					if (o->IsChild() || o->IsDead() || !IsHumanoid(o)) continue;
					if (std::any_of(Scenes().begin(), Scenes().end(), [&](const SceneInfo& x) { return x.Has(o->GetFormID()); })) continue;
					if (std::any_of(in.begin(), in.end(), [&](const Who& w) { return o->GetPosition().GetDistance(w.actor->GetPosition()) <= kOnlookerRange; }))
						watchers.push_back(o);
				}
				for (const auto& w : in) {
					if (!IsHumanoid(w.actor)) continue;
					Build(s, w.actor, false, in, static_cast<int>(watchers.size()), w.ties, a_now);
					made.insert(w.actor->GetFormID());
				}
				for (auto* o : watchers) {
					if (made.contains(o->GetFormID())) continue;
					const auto oTies = TiesOf(o);
					askSpouses(o, oTies);   // S540
					Build(s, o, true, in, 0, oTies, a_now);
					made.insert(o->GetFormID());
				}
			}
		}
		std::erase_if(g_lastNote, [&](const auto& c) { return !made.contains(c.first); });
		std::lock_guard lk(g_mx);
		std::erase_if(g_keep, [&](const auto& k) { return k.second < a_now; });
		std::erase_if(g_cards, [&](const auto& c) { return !made.contains(c.first) && !g_keep.contains(c.first); });
		std::erase_if(g_notes, [&](const auto& c) { return !made.contains(c.first); });
	}

	void CardOnSpoke(std::uint32_t a_actor)
	{
		if (auto it = g_draw.find(a_actor); it != g_draw.end()) ++it->second.lines;
	}

	void CardsClear()
	{
		g_lastLog.clear();
		g_lastNote.clear();
		g_seats.clear();
		std::lock_guard lk(g_mx);
		const double now = ProbeNow();
		std::erase_if(g_keep, [&](const auto& k) { return k.second < now; });
		std::erase_if(g_cards, [&](const auto& c) { return !g_keep.contains(c.first); });
		g_notes.clear();
		g_next = 0;
	}

	std::string CardOf(std::uint32_t a_actor)
	{
		std::lock_guard lk(g_mx);
		if (auto k = g_keep.find(a_actor); k != g_keep.end() && k->second < ProbeNow()) {
			g_keep.erase(k);
			if (std::none_of(g_seats.begin(), g_seats.end(), [&](const Seat& s) { return s.id == a_actor; })) g_cards.erase(a_actor);
		}
		auto it = g_cards.find(a_actor);
		if (it == g_cards.end()) return ApproachCard(a_actor);   // S494 (8.8.5): the approach card, from the walk-over to the foreplay
		const auto began = ApproachBegan(a_actor);                // S494: the first scene card names how it began
		return began.empty() ? it->second : it->second + "\n" + began;
	}

	void CardKeep(std::uint32_t a_actor, double a_until)
	{
		std::lock_guard lk(g_mx);
		if (g_cards.contains(a_actor)) g_keep[a_actor] = a_until;
	}

	std::vector<Seat> Seats() { return g_seats; }

	void CardSetNext(std::uint32_t a_actor)
	{
		std::string line;
		if (auto* a = a_actor ? RE::TESForm::LookupByID<RE::Actor>(a_actor) : nullptr)
			line = std::format("{} should be the next to speak.", NameOf(a));
		std::lock_guard lk(g_mx);
		g_next = a_actor;
		g_nextNote = std::move(line);
	}

	std::string CardSample(RE::Actor* a_me, RE::Actor* a_other, bool a_watching)
	{
		if (!a_me || !a_other || a_me == a_other || a_me->IsChild() || a_other->IsChild()) return {};   // R0
		auto* pc = RE::PlayerCharacter::GetSingleton();
		std::vector<Who> in;
		in.push_back({ a_watching ? a_other : a_me, {} });
		in.push_back({ a_watching ? static_cast<RE::Actor*>(pc) : a_other, {} });
		if (a_watching && (a_other == pc || a_me == pc)) return {};
		SceneInfo s;
		const double now = ProbeNow();
		s.start = now - 60.0;
		for (auto& w : in) {
			w.ties = TiesOf(w.actor);
			s.actors.push_back(w.actor->GetFormID());
		}
		int watchers = 0;   // the people near a_me now, for Watched
		if (!a_watching)
			if (auto* pl = RE::ProcessLists::GetSingleton())
				for (auto& h : pl->highActorHandles) {
					auto ap = h.get();
					auto* o = ap.get();
					if (!o || o == a_me || o == a_other || o->IsChild() || o->IsDead() || !o->Is3DLoaded() || !IsHumanoid(o)) continue;
					if (o->GetPosition().GetDistance(a_me->GetPosition()) <= kOnlookerRange) ++watchers;
				}
		std::string out;
		Build(s, a_me, a_watching, in, watchers, a_watching ? TiesOf(a_me) : in[0].ties, now, &out);
		return out;
	}

	void CardInit()
	{
		LoadEdits();
		for (const auto& t : kFlText) {
			bool ok = false;
			for (int k = 0; k < KinkCount(); ++k) ok = ok || std::string_view(KinkAt(k).name) == t.name;
			if (!ok) SKSE::log::error("{} flavor cue '{}' matches no kink", kTag, t.name);
		}
		bool ok = false;
		if (FindFunctions() && PublicRegisterDecorator)
			ok = PublicRegisterDecorator("ded_dt_card", "DeD Dirty Talk: the cue card of an actor in or watching a scene (empty otherwise)",
				[](RE::Actor* a) {
					if (!a || a->IsChild()) return std::string{};
					auto c = CardOf(a->GetFormID());
					if (!c.empty()) MarasOnCardServed(a->GetFormID());   // S494m (DT-M0): the card in MARAS's catch lines
					if (c.empty()) c = ApproachCool(a->GetFormID());   // S494 (D-DT122): the cool-off note, outside scenes and approaches
					if (const auto n = CueNoteOf(a->GetFormID()); !n.empty()) c += (c.empty() ? "" : "\n") + n;   // S543: for the next line only
					return c;
				});
		bool ok2 = false;
		if (PublicRegisterDecorator)
			ok2 = PublicRegisterDecorator("ded_dt_interject", "DeD Dirty Talk: why a priority onlooker of a scene should speak (empty otherwise)", [](RE::Actor* a) {
				if (!a || a->IsChild()) return std::string{};
				std::lock_guard lk(g_mx);
				auto it = g_notes.find(a->GetFormID());
				if (it == g_notes.end()) return std::string{};
				return a->GetFormID() == g_next && !g_nextNote.empty() ? it->second + " " + g_nextNote : it->second;
			});
		SKSE::log::info("{} interject decorator {}", kTag, ok2 ? "registered" : "NOT registered");
		SKSE::log::info("{} cue card: {} elements, {} flavor kinks; decorator {}", kTag, static_cast<int>(ElCount), std::size(kFlText), ok ? "registered" : "NOT registered");
	}

	std::vector<ElementInfo> ElementList()
	{
		std::vector<ElementInfo> out;
		for (const auto& d : kEl) out.push_back({ d.key, d.name, d.weight });
		out.push_back({ "lovers", "Lovers (guideline)", 60 });
		return out;
	}

	// ---- the Reactions tab ----
	std::vector<CueGroup> CueGroups()
	{
		std::vector<CueGroup> out;
		for (const auto& d : kEl) out.push_back({ d.key, d.name, 6 });
		for (const auto& t : kFlText) out.push_back({ std::string("fl.") + t.name, t.name, 3 });
		out.push_back({ "guide", "Guidelines", 2 });
		out.push_back({ "rel", "Relationship texts (bio)", static_cast<int>(Role::Count) });   // S479 (6.9), draft text
		return out;
	}

	std::string CueLabel(const CueGroup& g, int c)
	{
		static constexpr const char* six[6] = { "No kink: low", "No kink: slightly aroused", "No kink: fully aroused", "Kink: low", "Kink: slightly aroused", "Kink: fully aroused" };
		static constexpr const char* three[3] = { "Low", "Slightly aroused", "Fully aroused" };
		if (g.key == "guide") return c == 0 ? "Lovers" : "Arousal";
		if (g.key == "rel") return std::string(RoleName(static_cast<Role>(c)));
		return g.cells == 6 ? six[c] : three[c];
	}

	bool CueEdited(const std::string& g, int c) { return g_edits.contains(CellKey(g, c)); }

	std::string CueText(const std::string& g, int c)
	{
		auto it = g_edits.find(CellKey(g, c));
		return it != g_edits.end() ? it->second : DefaultText(g, c);
	}

	std::string CueSet(const std::string& g, int c, std::string t)
	{
		const std::size_t most = g == "guide" || g == "rel" ? 200 : kMaxText;
		bool replaced = false;
		std::string s;
		for (std::size_t i = 0; i < t.size(); ++i) {
			const auto u = static_cast<unsigned char>(t[i]);
			if (u == 0xE2 && i + 2 < t.size() && static_cast<unsigned char>(t[i + 1]) == 0x80) {   // curly quotes, dashes, ellipsis
				const auto k = static_cast<unsigned char>(t[i + 2]);
				s += k == 0x98 || k == 0x99 ? "'" : k == 0x9C || k == 0x9D ? "\"" : k == 0x93 || k == 0x94 ? "-" : k == 0xA6 ? "..." : "?";
				i += 2;
				replaced = true;
			} else if (u < 32 || u == 127) {
				s += ' ';
			} else if (u > 127) {
				if ((u & 0xC0) != 0x80) s += '?';
				replaced = true;
			} else {
				s += t[i] == '{' ? '(' : t[i] == '}' ? ')' : t[i];
			}
		}
		const auto a = s.find_first_not_of(' ');
		s = a == std::string::npos ? std::string{} : s.substr(a, s.find_last_not_of(' ') - a + 1);
		const bool cut = s.size() > most;
		if (cut) s.resize(most);
		if (AgeWord(s)) {   // S482 (D-DT67)
			SKSE::log::info("{} custom refused cue {} cell {}: age word -- S482", kTag, g, c);
			return kAdultsOnly;
		}
		if (s.empty() || s == DefaultText(g, c)) g_edits.erase(CellKey(g, c));
		else g_edits[CellKey(g, c)] = s;
		const bool ok = SaveEdits();
		SKSE::log::info("{} cue {} cell {}: {}", kTag, g, c, g_edits.contains(CellKey(g, c)) ? s : std::string("default"));
		if (!ok) return "Not saved: the file could not be written.";
		if (cut) return std::format("Saved, cut to {} characters.", most);
		if (replaced) return "Saved; special characters were replaced.";
		return g_edits.contains(CellKey(g, c)) ? "Saved." : "Back to the default.";
	}

	void CueReset(const std::string& g)
	{
		std::erase_if(g_edits, [&](const auto& e) { return e.first.starts_with(g + "|"); });
		SaveEdits();
		SKSE::log::info("{} cues of {} back to default", kTag, g);
	}

	// S490: the self-test of the draw: an element drawn at 10 percent rests one line, then refills 20 percent a line,
	// full again after six of the character's lines; an element never drawn stays full
	std::string CardDrawCheck()
	{
		Draw d{ "selftest" };
		d.charge[1] = kDrop;   // element 1 was just drawn
		d.charge[9] = 1.0;     // element 9 is never drawn
		d.focus = 1;
		const double want[] = { 0.10, 0.30, 0.50, 0.70, 0.90, 1.00 };
		std::string got;
		bool ok = true;
		for (int line = 1; line <= 6; ++line) {
			d.lines = line;
			Refill(d);
			const double c = d.charge[1];
			got += std::format("{}{:.2f}", line > 1 ? " " : "", c);
			if (std::abs(c - want[line - 1]) > 1e-6) ok = false;
			d.focus = 100 + line;   // a new element is drawn at each line
			d.charge[d.focus] = kDrop;
		}
		if (std::abs(d.charge[9] - 1.0) > 1e-6) ok = false;
		return std::format("{}: element charge over 6 lines {} (want 0.10 0.30 0.50 0.70 0.90 1.00)", ok ? "ok" : "WRONG", got);
	}
}
