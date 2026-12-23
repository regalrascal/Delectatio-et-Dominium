// Dominance -- see Dominance.h. Spec: docs/specs/ded-dominance-spec.md v0.2 (D-DOM1..D-DOM5). ASCII only.
#include "PCH.h"
#include "Dominance.h"
#include "Downed.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <mutex>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

namespace DeD::Dominance
{
	namespace
	{
		std::mutex g_mx;   // settings, traits, ranks, the last logged scores

		// ---- settings (spec 6; pushed by DeD_MCM through DeDService.DomSetting) ----
		std::map<std::string, float> g_set{
			{ "on", 1.0f },          // "Use the dominance score" (D-DOM1: optional; off = the AI judges from the bios)
			{ "traits", 1.0f },      // "Traits decide"
			{ "rank", 20.0f },       // a ruler's points; the other tiers scale with it (12 / 10 / 5 / -10 of 20)
			{ "level", 25.0f },      // points at level 50, rising past it (D-DOM1)
			{ "combat", 10.0f },     // a warrior's points; ranger 0.6, mage / thief 0.3 of it
			{ "gender", 6.0f },      // male
			{ "stronger", 10.0f },   // "Stronger by"
			{ "temper", 1.0f },      // "Use Confidence and Aggression"
			{ "orc", 8.0f },         // "Orc bonus" (the user, S473)
			{ "creature", 10.0f },   // large creatures
		};
		float S(const char* a_key)
		{
			auto it = g_set.find(a_key);
			return it == g_set.end() ? 0.0f : it->second;
		}

		std::unordered_map<std::uint32_t, int> g_traits;     // 1 dominant, -1 submissive (Dirty Talk pushes them)
		std::unordered_map<std::uint32_t, int> g_logged;     // the last total logged per actor (rounded)

		// ---- rank tiers: faction editor IDs from dominance_ranks.json ----
		struct Tier { std::string name; float share = 0; std::vector<RE::TESFaction*> factions; };
		std::vector<Tier> g_tiers;

		const char* kDefaultRanks = R"({
  "_comment": "DeD dominance rank tiers (spec 4.2). Faction editor IDs; add your own (LoreRim nobles, guild leaders). Needs po3 Tweaks 'Load EditorIDs'.",
  "ruler":  ["JobJarlFaction"],
  "court":  ["JobStewardFaction", "JobHousecarlFaction", "JobCourtWizardFaction"],
  "leader": ["CompanionsCircle", "BanditFactionBoss"],
  "guard":  ["CWImperialFaction", "CWSonsFaction", "PenitusOculatusFaction", "VigilantOfStendarrFaction"],
  "low":    ["FavorJobsBeggarsFaction", "DLC1ThrallFaction", "DunPrisonerFaction"]
}
)";

		void LoadRanks()
		{
			const std::filesystem::path p = "Data/SKSE/Plugins/DeD/dominance_ranks.json";
			std::string text = kDefaultRanks;
			bool fromFile = false;
			if (std::ifstream f(p); f) {
				text.assign(std::istreambuf_iterator<char>(f), {});
				fromFile = true;
			}
			const auto j = nlohmann::json::parse(text, nullptr, false);
			if (j.is_discarded() || !j.is_object()) {
				SKSE::log::warn("[DeD.Dom] {} is not valid JSON - no rank tiers", p.string());
				return;
			}
			const std::pair<const char*, float> shares[] = { { "ruler", 1.0f }, { "court", 0.6f }, { "leader", 0.5f }, { "guard", 0.25f }, { "low", -0.5f } };
			int found = 0, missing = 0;
			std::string miss;
			for (const auto& [name, share] : shares) {
				Tier t{ name, share, {} };
				if (j.contains(name) && j[name].is_array())
					for (const auto& e : j[name]) {
						if (!e.is_string()) continue;
						const auto id = e.get<std::string>();
						if (auto* fac = RE::TESForm::LookupByEditorID<RE::TESFaction>(id)) {
							t.factions.push_back(fac);
							++found;
						} else {
							++missing;
							miss += (miss.empty() ? "" : ", ") + id;
						}
					}
				g_tiers.push_back(std::move(t));
			}
			SKSE::log::info("[DeD.Dom] rank tiers from {}: {} faction(s) found, {} not found{}{} -- S478", fromFile ? p.string() : std::string("the built-in list"),
				found, missing, missing ? ": " : "", miss);
		}

		bool Humanoid(RE::Actor* a)
		{
			static RE::BGSKeyword* npc = RE::TESForm::LookupByID<RE::BGSKeyword>(0x00013794);   // ActorTypeNPC
			return a && npc && a->HasKeyword(npc);
		}

		float Av(RE::Actor* a, RE::ActorValue v)
		{
			auto* o = a ? a->AsActorValueOwner() : nullptr;
			return o ? o->GetBaseActorValue(v) : 0.0f;
		}

		bool IsOrc(RE::Actor* a)
		{
			auto* race = a ? a->GetRace() : nullptr;
			if (!race) return false;
			const std::string ed = race->GetFormEditorID() ? race->GetFormEditorID() : "";
			if (!ed.empty()) return ed.starts_with("OrcRace");
			const std::string n = race->GetFullName() ? race->GetFullName() : "";
			return n == "Orc";
		}

		// the trait, before the score is summed (4.1)
		int TraitOf(RE::Actor* a)
		{
			auto it = g_traits.find(a->GetFormID());
			return it == g_traits.end() ? 0 : it->second;
		}

		Breakdown Compute(RE::Actor* a)
		{
			Breakdown b;
			if (!a) return b;
			const bool human = Humanoid(a);
			// 4.2 rank: the highest tier the actor is in; "low" only when no other applies
			const float rankPts = S("rank");
			float best = 0;
			bool low = false;
			for (const auto& t : g_tiers)
				for (auto* f : t.factions)
					if (a->IsInFaction(f)) {
						if (t.share < 0) low = true;
						else if (t.share * rankPts > best) {
							best = t.share * rankPts;
							b.rankName = t.name;
						}
						break;
					}
			if (best <= 0 && a->IsGuard()) {
				best = 0.25f * rankPts;
				b.rankName = "guard";
			}
			if (best <= 0 && low) {
				best = -0.5f * rankPts;
				b.rankName = "low";
			}
			b.rank = best;
			// 4.3 level: +25 at level 50 and on past it
			b.level = static_cast<float>(a->GetLevel()) * S("level") / 50.0f;
			// 4.4 combat type, from the top skill (the class form is unreliable in LoreRim)
			if (human) {
				using AV = RE::ActorValue;
				const std::pair<AV, float> skills[] = {
					{ AV::kOneHanded, 1.0f }, { AV::kTwoHanded, 1.0f }, { AV::kHeavyArmor, 1.0f }, { AV::kBlock, 1.0f },
					{ AV::kArchery, 0.6f }, { AV::kLightArmor, 0.6f },
					{ AV::kDestruction, 0.3f }, { AV::kConjuration, 0.3f }, { AV::kSneak, 0.3f }, { AV::kLockpicking, 0.3f },
					{ AV::kSpeech, 0.0f }, { AV::kAlchemy, 0.0f }, { AV::kSmithing, 0.0f }, { AV::kEnchanting, 0.0f }, { AV::kPickpocket, 0.0f },
				};
				float top = -1, share = 0;
				for (const auto& [v, s] : skills) {
					const float x = Av(a, v);
					if (x > top) { top = x; share = s; }
				}
				b.combat = share * S("combat");
			} else if (a->GetHeight() > 180.0f) {
				b.combat = S("creature");   // 4.5: a large creature
			}
			// 4.5 gender
			if (human)
				if (auto* base = a->GetActorBase(); base && base->GetSex() == RE::SEX::kMale) b.gender = S("gender");
			// 4.6 additions
			float extra = 0;
			if (S("temper") >= 0.5f) {
				extra += std::clamp(Av(a, RE::ActorValue::kConfidence), 0.0f, 4.0f);              // 0..4
				extra += std::clamp(Av(a, RE::ActorValue::kAggression), 0.0f, 3.0f) * 2.0f / 3.0f;   // 0..2
			}
			if (human && IsOrc(a)) extra += S("orc");
			if (auto* o = a->AsActorValueOwner()) {   // situation (not stored)
				const float hp = o->GetActorValue(RE::ActorValue::kHealth), max = o->GetPermanentActorValue(RE::ActorValue::kHealth);
				if (max > 0 && hp < max / 3.0f) extra -= 5.0f;
			}
			if (auto* st = a->AsActorState(); st && st->IsWeaponDrawn()) extra += 2.0f;
			if (human && !a->GetWornArmor(RE::BGSBipedObjectForm::BipedObjectSlot::kBody)) extra -= 3.0f;
			if (Downed::GetSingleton().GetPhase(a->GetFormID()) != Downed::Phase::None) extra -= 25.0f;   // downed by DeD Defeat
			b.extra = extra;
			// 4.1 the trait: the "cheat code"
			b.traitKind = TraitOf(a);
			float total = b.rank + b.level + b.combat + b.gender + b.extra;
			if (b.traitKind > 0) {
				b.trait = 35.0f;
				total = std::max(total + 35.0f, 70.0f);
			} else if (b.traitKind < 0) {
				b.trait = -35.0f;
				total = std::min(total - 35.0f, 30.0f);
			}
			b.total = total;
			return b;
		}

		void LogIfChanged(RE::Actor* a, const Breakdown& b)
		{
			const int r = static_cast<int>(b.total + (b.total >= 0 ? 0.5f : -0.5f));
			{
				std::lock_guard lk(g_mx);
				auto [it, fresh] = g_logged.try_emplace(a->GetFormID(), r);
				if (!fresh && it->second == r) return;
				it->second = r;
			}
			SKSE::log::info("[DeD.Dom] {}: {} (trait {:.0f} rank {:.0f}{} level {:.1f} combat {:.1f} gender {:.0f} extra {:.1f}) -- S478", a->GetName(), r, b.trait, b.rank,
				b.rankName.empty() ? "" : " " + b.rankName, b.level, b.combat, b.gender, b.extra);
		}

		// the trait mod event from Dirty Talk: eventName DeD_DomTrait, strArg dominant | submissive | none, sender = the actor
		struct TraitSink : RE::BSTEventSink<SKSE::ModCallbackEvent>
		{
			RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent* e, RE::BSTEventSource<SKSE::ModCallbackEvent>*) override
			{
				if (!e || !e->eventName.c_str() || std::string_view(e->eventName.c_str()) != "DeD_DomTrait") return RE::BSEventNotifyControl::kContinue;
				auto* a = e->sender ? e->sender->As<RE::Actor>() : nullptr;
				if (!a) return RE::BSEventNotifyControl::kContinue;
				const std::string_view k = e->strArg.c_str() ? e->strArg.c_str() : "";
				SetTrait(a->GetFormID(), k == "dominant" ? 1 : k == "submissive" ? -1 : 0);
				return RE::BSEventNotifyControl::kContinue;
			}
		} g_traitSink;
	}

	void Init(void* a_skyrimNet, int a_snVersion)
	{
		{
			std::lock_guard lk(g_mx);
			LoadRanks();
		}
		if (auto* src = SKSE::GetModCallbackEventSource()) src->AddEventSink(&g_traitSink);
		bool ok = false;
		if (a_skyrimNet && a_snVersion >= 5) {
			using Fn = bool (*)(const char*, const char*, std::function<std::string(RE::Actor*)>);
			if (const auto reg = reinterpret_cast<Fn>(GetProcAddress(static_cast<HMODULE>(a_skyrimNet), "PublicRegisterDecorator")))
				ok = reg("get_ded_dominance", "DeD Dominance: how the actor feels toward the player (feels far above / stronger than / an equal / below / cowed by); empty when off",
					[](RE::Actor* a) -> std::string {
						auto* pc = RE::PlayerCharacter::GetSingleton();
						if (!a || !pc || a == pc || a->IsChild()) return {};
						return Word(a, pc);
					});
		}
		SKSE::log::info("[DeD.Dom] dominance ready: trait sink on, decorator get_ded_dominance {} -- S478", ok ? "registered" : "not registered");
	}

	void OnPreLoad()
	{
		std::lock_guard lk(g_mx);
		g_traits.clear();
		g_logged.clear();
	}

	bool On()
	{
		std::lock_guard lk(g_mx);
		return S("on") >= 0.5f;
	}

	void SetSetting(const std::string& a_key, float a_value)
	{
		std::lock_guard lk(g_mx);
		std::string key = a_key;   // S547: Papyrus keeps one spelling per word for the whole game ("On", "Combat"), so five settings never arrived
		for (auto& c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		auto it = g_set.find(key);
		if (it == g_set.end()) {
			SKSE::log::warn("[DeD.Dom] unknown setting {}", a_key);
			return;
		}
		if (it->second != a_value) SKSE::log::info("[DeD.Dom] setting {} = {} -- S478, S547", key, a_value);
		it->second = a_value;
		g_logged.clear();
	}

	void SetTrait(std::uint32_t a_actor, int a_kind)
	{
		std::lock_guard lk(g_mx);
		const int was = g_traits.contains(a_actor) ? g_traits[a_actor] : 0;
		if (a_kind == 0) g_traits.erase(a_actor);
		else g_traits[a_actor] = a_kind;
		if (was != a_kind) {
			auto* a = RE::TESForm::LookupByID<RE::Actor>(a_actor);
			SKSE::log::info("[DeD.Dom] trait {} -> {} -- S478", a ? a->GetName() : "?", a_kind > 0 ? "dominant" : a_kind < 0 ? "submissive" : "none");
		}
	}

	Breakdown Score(RE::Actor* a_actor)
	{
		Breakdown b;
		if (!a_actor || a_actor->IsChild()) return b;   // R0
		{
			std::lock_guard lk(g_mx);
			b = Compute(a_actor);
		}
		LogIfChanged(a_actor, b);
		return b;
	}

	float Edge(RE::Actor* a, RE::Actor* b)
	{
		if (!a || !b) return 0.0f;
		float e = Score(a).total - Score(b).total;
		// 4.6 pair-only terms: a defeat's winner over a downed loser
		auto& d = Downed::GetSingleton();
		const auto ra = d.GetEncounterRole(a->GetFormID());
		if (ra == "victor" && d.GetPhase(b->GetFormID()) != Downed::Phase::None) e += 10.0f;
		if (d.GetEncounterRole(b->GetFormID()) == "victor" && d.GetPhase(a->GetFormID()) != Downed::Phase::None) e -= 10.0f;
		return e;
	}

	bool FeelsStronger(RE::Actor* a, RE::Actor* b)
	{
		if (!a || !b || !On()) return false;
		int ta, tb;
		float traits, by;
		{
			std::lock_guard lk(g_mx);
			ta = TraitOf(a);
			tb = TraitOf(b);
			traits = S("traits");
			by = S("stronger");
		}
		if (traits >= 0.5f) {
			if (ta < 0) return false;
			if (ta > 0 && tb <= 0) return true;
		}
		const bool yes = Edge(a, b) >= by;
		return yes;
	}

	std::string Word(RE::Actor* a, RE::Actor* b)
	{
		if (!a || !b || !On() || a->IsChild() || b->IsChild()) return {};
		const float e = Edge(a, b);
		const std::string n = b->GetName();
		std::string w = e >= 25 ? "feels far above " + n : e >= 10 ? "feels stronger than " + n : e > -10 ? "sees " + n + " as an equal" :
		                e > -25 ? "feels " + n + " is above them" : "is cowed by " + n;
		SKSE::log::info("[DeD.Dom] {} vs {}: edge {:.0f} -> {} -- S478", a->GetName(), n, e, w);
		return w;
	}

	std::string Describe(RE::Actor* a)
	{
		if (!a) return {};
		const auto b = Score(a);
		return std::format("{:.0f} (trait {:.0f}, rank {:.0f}{}, level {:.1f}, combat {:.1f}, gender {:.0f}, extra {:.1f})", b.total, b.trait, b.rank,
			b.rankName.empty() ? "" : " " + b.rankName, b.level, b.combat, b.gender, b.extra);
	}
}
