// DeD Dirty Talk - what the bio, Lovers Ledger and the game's own records say about someone (S540; spec 6.11).
// - The game's marriages: every spouse / lover relationship is noted as the plugins have it (kDataLoaded, before any save).
//   In a save where that relationship fell to acquaintance or worse, or lost its marriage, the two are exes. Only a CHANGE
//   counts: a couple the plugins already have on bad terms stays married.
// - The player's own marriage: the game's PlayerMarriedFaction. Someone seen in it who left it is an ex. Not with MARAS,
//   which moves that faction itself and has its own records.
// - Two questions for SkyrimNet's decision model, read from the bio: is a couple the game knows still together, and does
//   someone who is ovulating want a baby. One question at a time, one answer per couple / person for kDays in-game days.
//   Without a decision model nothing is asked and everything is as before.
// - Lovers Ledger: how often two people had sex and when last. Never used for who is a lover, an ex or a victim.
// Game thread, except the store reads (g_ck). ASCII only.
#include "PCH.h"
#include "Checks.h"
#include "Module.h"
#include "Scene.h"
#include "Vm.h"

#include <algorithm>
#include <deque>
#include <map>
#include <mutex>
#include <set>
#include <unordered_map>

#include <nlohmann/json.hpp>

#include "PublicAPI.h"

namespace DT
{
	namespace
	{
		constexpr float  kDays = 3.0f;         // in-game days an answer lasts
		constexpr double kWait = 60.0;         // seconds before a question without an answer is given up
		constexpr double kNoModelRetry = 900.0;
		constexpr std::uint32_t kPlayer = 0x14;

		using Pair = std::pair<std::uint32_t, std::uint32_t>;
		Pair Ordered(std::uint32_t a, std::uint32_t b) { return a < b ? Pair{ a, b } : Pair{ b, a }; }
		RE::Actor* Get(std::uint32_t id) { return id ? RE::TESForm::LookupByID<RE::Actor>(id) : nullptr; }

		struct Said { std::uint8_t says = 0; float day = 0.0f; };
		std::mutex g_ck;
		std::map<Pair, Said>                             g_spouse;    // bases
		std::map<std::uint32_t, Said>                    g_baby;      // references
		std::map<std::uint32_t, std::uint8_t>            g_married;   // the player's spouses (bases): 1 married, 2 former
		std::unordered_map<std::uint32_t, std::uint32_t> g_base;      // reference -> base

		// ---- the plugins' relationships ----
		struct Origin { std::uint8_t level = 0; int kind = 1; };   // kind: 1 lovers, 2 spouses
		std::unordered_map<std::uint32_t, Origin> g_origin;   // spouse / lover relationships only
		std::set<std::uint32_t> g_endedLogged;

		int PluginRomance(const RE::BGSRelationship* r)   // 0 none, 1 lovers, 2 spouses
		{
			if (auto* t = r->assocType) {
				const char* ed = t->GetFormEditorID();
				if (ed && _stricmp(ed, "Spouse") == 0) return 2;
				if (ed && _stricmp(ed, "Courting") == 0) return 1;
				for (const auto& side : t->associationLabels)
					for (const auto& label : side) {
						const char* l = label.c_str();
						if (!l) continue;
						for (const char* w : { "Spouse", "Husband", "Wife" })
							if (_stricmp(l, w) == 0) return 2;
						for (const char* w : { "Courting", "Lover" })
							if (_stricmp(l, w) == 0) return 1;
					}
				return 0;
			}
			return r->level.underlying() == 0 ? 1 : 0;
		}

		RE::TESFaction* MarriedFaction()
		{
			static auto* f = RE::TESForm::LookupByID<RE::TESFaction>(0x000C6472);   // Skyrim.esm PlayerMarriedFaction
			return f;
		}

		// ---- the questions ----
		struct Question
		{
			bool          spouse = false;
			std::uint32_t one = 0, other = 0;     // references (other 0 = not loaded)
			std::uint32_t oneBase = 0, otherBase = 0;
			std::string   otherName;
		};
		std::deque<Question> g_open;
		bool          g_flight = false;
		double        g_sentAt = 0.0;
		std::uint32_t g_ticket = 0;
		double        g_noModelUntil = 0.0;
		std::map<std::uint64_t, double> g_retry;   // a failed question is not asked again before

		std::uint64_t KeyOf(const Question& q)
		{
			const auto p = q.spouse ? Ordered(q.oneBase, q.otherBase) : Pair{ 0, q.one };
			return (static_cast<std::uint64_t>(p.first) << 32) | p.second;
		}

		bool Fresh(const Said& s) { return s.says != 0 && DaysPassed() - s.day < kDays && DaysPassed() >= s.day; }

		void Queue(Question q)
		{
			const auto key = KeyOf(q);
			if (std::any_of(g_open.begin(), g_open.end(), [&](const Question& x) { return KeyOf(x) == key; })) return;
			if (auto it = g_retry.find(key); it != g_retry.end() && ProbeNow() < it->second) return;
			if (g_open.size() < 24) g_open.push_back(std::move(q));
		}

		std::string Clean(std::string s)   // rule 9
		{
			const auto b = s.find_first_not_of(" \t\r\n\"'");
			if (b == std::string::npos) return {};
			s = s.substr(b, s.find_last_not_of(" \t\r\n\"'.") - b + 1);
			for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			return s;
		}

		void Answered(const Question& q, const std::string& a_answer, bool a_ok, const std::string& a_error)
		{
			const std::string who = q.spouse ? NameOf(q.one) + " and " + q.otherName : NameOf(q.one);
			std::uint8_t says = 0;
			if (a_ok) {
				if (q.spouse)
					says = static_cast<std::uint8_t>(a_answer == "together" ? Spouse::Together : a_answer == "ended" ? Spouse::Ended : a_answer == "unclear" ? Spouse::Unclear : Spouse::Unknown);
				else
					says = static_cast<std::uint8_t>(a_answer == "wants" ? Baby::Wants : a_answer == "fears" ? Baby::Fears : a_answer == "neither" ? Baby::Neither : Baby::Unknown);
			}
			SKSE::log::info("[DeD.DT] bio check {} ({}): '{}'{} -- S540", q.spouse ? "still together" : "wants a baby", who, a_answer,
				says ? std::string{} : std::format(" no answer ({})", a_error.empty() ? "not one of the choices" : a_error));
			if (!says) {
				if (a_error == "no_decisions_route" || a_error == "ai_disabled") {
					g_noModelUntil = ProbeNow() + kNoModelRetry;
					g_open.clear();
					SKSE::log::info("[DeD.DT] bio checks: no decision model ({}); everything as without them for {:.0f} min -- S540", a_error, kNoModelRetry / 60.0);
				}
				g_retry[KeyOf(q)] = ProbeNow() + 300.0;
				return;
			}
			std::lock_guard lk(g_ck);
			if (q.spouse) g_spouse[Ordered(q.oneBase, q.otherBase)] = { says, DaysPassed() };
			else g_baby[q.one] = { says, DaysPassed() };
		}

		void Send(const Question& q)
		{
			const nlohmann::json ctx = q.spouse ?
				nlohmann::json{ { "actorId", q.one }, { "actorName", NameOf(q.one) }, { "spouseId", q.other }, { "spouseName", q.otherName } } :
				nlohmann::json{ { "actorId", q.one }, { "actorName", NameOf(q.one) } };
			const std::string c = ctx.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
			const auto ticket = ++g_ticket;
			const auto session = g_vmSession.load();
			g_flight = true;
			g_sentAt = ProbeNow();
			const bool sent = PublicSendCustomDecisionToLLM(q.spouse ? "ded_dirty_talk/spouse" : "ded_dirty_talk/baby", c.c_str(), 0,
				[q, ticket, session](const char* answer, const char* json, int ok) {
					std::string a = answer ? answer : "", err;
					if (ok != 1) {
						const auto j = nlohmann::json::parse(json ? json : "{}", nullptr, false);
						err = j.is_object() && j.contains("error") && j["error"].is_string() ? j["error"].get<std::string>() : "?";
					}
					if (auto* tasks = SKSE::GetTaskInterface())
						tasks->AddTask([q, ticket, session, a = Clean(std::move(a)), err, ok]() {
							if (session != g_vmSession) return;
							if (ticket == g_ticket) g_flight = false;
							Answered(q, a, ok == 1, err);
						});
				});
			SKSE::log::info("[DeD.DT] bio check {} ({}{}) {} -- S540", q.spouse ? "still together" : "wants a baby", NameOf(q.one),
				q.spouse ? " and " + q.otherName : std::string{}, sent ? "asked" : "NOT sent");
			if (!sent) {
				g_flight = false;
				g_retry[KeyOf(q)] = ProbeNow() + 300.0;
			}
		}

		// ---- Lovers Ledger ----
		bool g_ledger = false;
		struct Numbers
		{
			std::string   scene;
			double        asked = 0.0;
			std::uint32_t serial = 0;
			int           got = 0;       // answers in, 3 = complete
			int           together = 0, group = 0;
			float         last = 0.0f;
			bool          ready = false;
			int           times = 0;     // the finished numbers
			float         lastDay = 0.0f;
		};
		std::map<Pair, Numbers> g_numbers;   // (one, two) as asked; the ledger keeps both sides
		std::uint32_t g_serial = 0;

		// Lovers Ledger keeps unique people only: for anyone else "0 times" says nothing
		bool Kept(std::uint32_t id)
		{
			auto* a = Get(id);
			auto* b = a ? a->GetActorBase() : nullptr;
			return b && !a->IsChild() && (a->IsPlayerRef() || b->IsUnique());
		}
	}

	void ChecksInit()
	{
		g_origin.clear();
		auto* d = RE::TESDataHandler::GetSingleton();
		if (!d) return;
		int all = 0;
		for (auto* r : d->GetFormArray<RE::BGSRelationship>()) {
			if (!r) continue;
			++all;
			if (const int k = PluginRomance(r)) g_origin[r->GetFormID()] = { static_cast<std::uint8_t>(r->level.underlying()), k };
		}
		g_ledger = d->LookupLoadedModByName("TT_LoversLedger.esp") || d->LookupLoadedLightModByName("TT_LoversLedger.esp");
		SKSE::log::info("[DeD.DT] checks: {} relationships in the plugins, {} of them spouses or lovers; marriage faction {}; Lovers Ledger {}; decision model call {} -- S540", all,
			g_origin.size(), MarriedFaction() ? "found" : "NOT found", g_ledger ? "present" : "absent", PublicSendCustomDecisionToLLM ? "there" : "missing");
	}

	void ChecksOnLoad()
	{
		g_open.clear();
		g_flight = false;
		++g_ticket;
		g_noModelUntil = 0.0;
		g_retry.clear();
		g_endedLogged.clear();
		std::lock_guard lk(g_ck);
		g_numbers.clear();
	}

	void ChecksTick(double a_now)
	{
		if (g_flight && a_now - g_sentAt > kWait) {
			SKSE::log::info("[DeD.DT] bio check: no answer after {:.0f} s, given up -- S540", kWait);
			g_flight = false;
			++g_ticket;
		}
		if (g_flight || g_open.empty()) return;
		if (!BioChecksOn()) {
			g_open.clear();
			return;
		}
		const auto q = std::move(g_open.front());
		g_open.pop_front();
		if (Get(q.one)) Send(q);
	}

	int RelationshipEnded(RE::BGSRelationship* a_rel, bool a_romanceNow)
	{
		if (!a_rel) return 0;
		const auto it = g_origin.find(a_rel->GetFormID());
		if (it == g_origin.end()) return 0;
		const int was = it->second.level, now = a_rel->level.underlying();
		const bool ended = !a_romanceNow || (was < 4 && now >= 4);   // 4 = acquaintance
		if (ended && g_endedLogged.insert(a_rel->GetFormID()).second)
			SKSE::log::info("[DeD.DT] game relationship {:08X}: {} and {} were a couple (level {}), now level {}{} -> exes -- S540", a_rel->GetFormID(),
				a_rel->npc1 ? a_rel->npc1->GetName() : "?", a_rel->npc2 ? a_rel->npc2->GetName() : "?", was, now, a_romanceNow ? "" : ", no longer a couple in the record");
		return ended ? it->second.kind : 0;
	}

	int PlayerMarriage(RE::Actor* a_npc)
	{
		auto* b = a_npc ? a_npc->GetActorBase() : nullptr;
		auto* f = MarriedFaction();
		if (MarasPresent() || !b || !f || a_npc->IsPlayerRef() || a_npc->IsChild()) return 0;
		const bool in = a_npc->IsInFaction(f) && a_npc->GetFactionRank(f, false) >= 0;
		const auto id = b->GetFormID();
		std::lock_guard lk(g_ck);
		auto it = g_married.find(id);
		if (in) {
			if (it == g_married.end() || it->second != 1) SKSE::log::info("[DeD.DT] the player and {} are married (the game's marriage faction) -- S540", NameOf(a_npc));
			g_married[id] = 1;
			return 1;
		}
		if (it == g_married.end()) return 0;
		if (it->second == 1) SKSE::log::info("[DeD.DT] {} left the game's marriage faction: the player's ex -- S540", NameOf(a_npc));
		it->second = 2;
		return 2;
	}

	std::vector<std::uint32_t> PlayerExes()
	{
		std::vector<std::uint32_t> out;
		if (MarasPresent()) return out;
		std::lock_guard lk(g_ck);
		for (const auto& [b, s] : g_married)
			if (s == 2) out.push_back(b);
		return out;
	}

	std::uint32_t PairBase(std::uint32_t a_ref)
	{
		const auto b = BaseOf(a_ref);
		std::lock_guard lk(g_ck);
		if (b) {
			if ((a_ref >> 24) != 0xFF && (b >> 24) != 0xFF) g_base[a_ref] = b;
			return b;
		}
		const auto it = g_base.find(a_ref);
		return it == g_base.end() ? 0 : it->second;
	}

	bool BioChecksOn()
	{
		return Setting("dt.on") >= 0.5f && Setting("bio.check") >= 0.5f && PublicSendCustomDecisionToLLM && ProbeNow() >= g_noModelUntil;
	}

	Spouse SpouseSays(std::uint32_t a_one, std::uint32_t a_two)
	{
		if (Setting("bio.check") < 0.5f) return Spouse::Unknown;
		std::lock_guard lk(g_ck);
		const auto it = g_spouse.find(Ordered(a_one, a_two));
		return it == g_spouse.end() ? Spouse::Unknown : static_cast<Spouse>(it->second.says);
	}

	void SpouseAsk(RE::Actor* a_one, std::uint32_t a_otherRef, std::uint32_t a_otherBase, const std::string& a_otherName)
	{
		if (!a_one || !a_otherBase || a_one->IsPlayerRef() || a_otherRef == kPlayer || !BioChecksOn()) return;
		if (!MarasRead(a_one->GetFormID())) return;   // MARAS first: it may have the pair
		auto* o = Get(a_otherRef);
		if (a_one->IsChild() || (o && o->IsChild()) || !IsHumanoid(a_one)) return;   // R0
		const auto base = a_one->GetActorBase() ? a_one->GetActorBase()->GetFormID() : 0;
		if (!base) return;
		{
			std::lock_guard lk(g_ck);
			if (const auto it = g_spouse.find(Ordered(base, a_otherBase)); it != g_spouse.end() && Fresh(it->second)) return;
		}
		Queue({ true, a_one->GetFormID(), a_otherRef, base, a_otherBase, a_otherName });
	}

	Baby BabySays(std::uint32_t a_actor)
	{
		std::lock_guard lk(g_ck);
		const auto it = g_baby.find(a_actor);
		return it == g_baby.end() ? Baby::Unknown : static_cast<Baby>(it->second.says);
	}

	void BabyAsk(RE::Actor* a_actor)
	{
		if (!a_actor || a_actor->IsChild() || !IsHumanoid(a_actor) || !BioChecksOn()) return;   // R0
		{
			std::lock_guard lk(g_ck);
			if (const auto it = g_baby.find(a_actor->GetFormID()); it != g_baby.end() && Fresh(it->second)) return;
		}
		Queue({ false, a_actor->GetFormID(), 0, 0, 0, {} });
	}

	bool LedgerPresent() { return g_ledger; }

	void LedgerAsk(std::uint32_t a_one, std::uint32_t a_two, const std::string& a_scene)
	{
		if (!g_ledger || Setting("ledger.read") < 0.5f || !Kept(a_one) || !Kept(a_two)) return;
		const Pair key{ a_one, a_two };
		std::uint32_t serial = 0;
		{
			std::lock_guard lk(g_ck);
			auto& n = g_numbers[key];
			// in a scene the numbers are read once, at its start: the running scene must not count itself
			const bool same = a_scene.empty() ? n.asked > 0.0 && ProbeNow() - n.asked < 300.0 : n.scene == a_scene;
			if (same) return;
			if (!a_scene.empty()) n.ready = false;
			n.scene = a_scene;
			n.asked = ProbeNow();
			n.got = 0;
			serial = n.serial = ++g_serial;
		}
		const auto done = [key, serial](auto a_set) {
			return [key, serial, a_set](const Answer& r) {
				std::lock_guard lk(g_ck);
				auto it = g_numbers.find(key);
				if (it == g_numbers.end() || it->second.serial != serial) return;
				auto& n = it->second;
				a_set(n, r);
				if (++n.got < 3) return;
				n.times = std::max(0, n.together) + std::max(0, n.group);
				n.lastDay = n.last;
				n.ready = true;
				SKSE::log::info("[DeD.DT] Lovers Ledger: {} with {}: {} time(s) alone, {} in a group, last on day {:.2f} -- S540", NameOf(key.first), NameOf(key.second),
					n.together, n.group, n.last);
			};
		};
		auto *x = Get(a_one), *y = Get(a_two);
		VmCall("TTLL_Store", "GetLoverInt", done([](Numbers& n, const Answer& r) { n.together = r.number; }), x, y, RE::BSFixedString("exclusiveSex"));
		VmCall("TTLL_Store", "GetLoverInt", done([](Numbers& n, const Answer& r) { n.group = r.number; }), x, y, RE::BSFixedString("partOfSameGroupSex"));
		VmCall("TTLL_Store", "GetLoverFlt", done([](Numbers& n, const Answer& r) { n.last = r.real; }), x, y, RE::BSFixedString("lastTime"));
	}

	History LedgerSays(std::uint32_t a_one, std::uint32_t a_two)
	{
		History h;
		if (!g_ledger || Setting("ledger.read") < 0.5f) return h;
		std::lock_guard lk(g_ck);
		const auto it = g_numbers.find({ a_one, a_two });
		if (it == g_numbers.end() || !it->second.ready) return h;
		h.known = true;
		h.times = it->second.times;
		// days passed; history from before the game began has a negative or zero day and no known time
		if (h.times > 0 && it->second.lastDay > 0.0f && it->second.lastDay <= DaysPassed() + 0.01f) h.days = std::max(0.0f, DaysPassed() - it->second.lastDay);
		return h;
	}

	std::string HistoryLine(std::uint32_t a_one, std::uint32_t a_two, bool a_knownPair)
	{
		const auto h = LedgerSays(a_one, a_two);
		if (!h.known) return {};
		const std::string n = NameOf(a_two);
		if (h.times == 0) return a_knownPair ? std::string{} : std::format("This is your first time with {}.", n);   // a couple without records is no first time
		std::string s = std::format("You have had sex with {} {}", n, h.times == 1 ? "once before" : h.times <= 5 ? "a few times before" : "many times before");   // draft text
		if (h.days >= 0.0f) s += h.days < 1.0f ? ", the last time within the past day" : h.days < 7.0f ? ", the last time some days ago" : h.days < 30.0f ? ", the last time weeks ago" : ", the last time long ago";
		return s + ".";
	}

	CheckState ChecksSave()
	{
		std::lock_guard lk(g_ck);
		CheckState s;
		for (const auto& [k, v] : g_spouse) s.spouses.push_back({ k.first, k.second, v.says, v.day });
		for (const auto& [k, v] : g_baby) s.babies.push_back({ k, v.says, v.day });
		for (const auto& [k, v] : g_married) s.married.push_back({ k, v, 0.0f });
		for (const auto& [k, v] : g_base) s.bases.push_back({ k, v, 0, 0.0f });
		return s;
	}

	void ChecksLoad(CheckState a_state)
	{
		std::lock_guard lk(g_ck);
		g_spouse.clear();
		g_baby.clear();
		g_married.clear();
		g_base.clear();
		for (const auto& x : a_state.spouses)
			if (x.says <= static_cast<std::uint8_t>(Spouse::Unclear)) g_spouse[Ordered(x.a, x.b)] = { x.says, x.day };
		for (const auto& x : a_state.babies)
			if (x.says <= static_cast<std::uint8_t>(Baby::Neither)) g_baby[x.id] = { x.says, x.day };
		for (const auto& x : a_state.married) g_married[x.id] = x.says;
		for (const auto& x : a_state.bases) g_base[x.a] = x.b;
		SKSE::log::info("[DeD.DT] checks loaded: {} couple answer(s), {} baby answer(s), {} marriage(s) of the player, {} known people -- S540", g_spouse.size(), g_baby.size(),
			g_married.size(), g_base.size());
	}

	void ChecksClear()
	{
		std::lock_guard lk(g_ck);
		g_spouse.clear();
		g_baby.clear();
		g_married.clear();
		g_base.clear();
		g_numbers.clear();
	}
}
