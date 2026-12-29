// DeD Dirty Talk - settings, actor helpers and the tie resolver: DeD tags + the game's own relationships (spec 6.3,
// 6.5). The game's relationships are read live from the actor's base (TESNPC::relationships); nothing of them is
// stored. ASCII only.
#include "PCH.h"
#include "Checks.h"
#include "Kinks.h"
#include "Module.h"
#include "Scene.h"

#include <map>
#include <mutex>
#include <unordered_set>

namespace DT
{
	// ---- settings ----
	namespace
	{
		std::mutex g_setLock;
		std::map<std::string, float> MakeDefaults()
		{
			std::map<std::string, float> d = {
				{ "rel.game", 1.0f },         // read the game's relationships
				{ "kink.write_sa", 1.0f },    // D-DT12: a kink set here is also applied in SeverActions
				{ "kink.bio", 0.0f },         // 5.4: DeD's own bio section, without SeverActions only
				{ "kink.random", 1.0f },      // 5.6
				{ "kink.max", 2.0f },   // S452 (the user): 0-4, default 2
				{ "kink.random_sa", 1.0f },   // D-DT42
				{ "dt.on", 1.0f },        // S452: the master switch
				{ "card.style", 0.0f },   // S452: 0 guide reactions, 1 facts only
				{ "card.on", 1.0f },
				{ "card.edge1", 34.0f },      // D-DT8
				{ "card.edge2", 67.0f },
				{ "card.facts", 1.0f },       // D-DT60
				{ "card.flavor", 1.0f },
				{ "card.quiet", 1.0f },       // D-DT61 (proposal, switchable)
				{ "turn.on", 1.0f },          // DT-5 (7.2)
				{ "turn.silence", 3.0f },     // D-DT24: 6 s; S482 (the user): 3 s, a fighting chance without the take-over settings
				{ "turn.player_llm", 0.0f },  // 7.5: off = a pause for the player
				{ "turn.closing", 1.0f },     // D-DT56
				{ "turn.steer", 1.0f },   // S452: notes for SkyrimNet's speaker picker + the "speaks next" mark
				{ "turn.onlooker_every", 4.0f },   // S443: every Nth line to an onlooker (0 = never)
				{ "turn.mute_ostimnet", 0.0f },   // S477: the take-over, off by default
				{ "turn.snsl_quiet", 0.0f },      // S477
				{ "turn.events", 1.0f },          // S478 (D-DT73): event turns where Dirty Talk took over
				{ "turn.phases", 1.0f },          // S478 (D-DT75): scene phases
				{ "turn.narrate", 0.0f },         // S478 (D-DT76): 0 off, 1 woven into lines, 2 narrator turns
				{ "turn.narrate_every", 6.0f },   // S478: narrate every Nth turn
				{ "turn.conductor", 0.0f },       // S478 (D-DT69): purge SkyrimNet's queue before each turn
				{ "bio.check", 1.0f },            // S540: the two bio questions (Checks.cpp)
				{ "ledger.read", 1.0f },          // S540: Lovers Ledger's history
				{ "bio.rel", 1.0f },              // S479 (D-DT68): DeD's relationship bio section
				{ "dyn.rapist", 1.0f },           // S480 (DT-4): Rapist written when a scene with a victim ends
				{ "maras.read", 1.0f },          // S494m (D-DT141): read MARAS relationships (MARAS installed)
				{ "maras.grace", 10.0f },         // S494m (D-DT145): a closed MARAS partner watching waits this long for MARAS's catch
				{ "maras.cuckold_allows", 1.0f }, // S494m (D-DT149, the user: on by default)
				{ "maras.ask_catch", 1.0f },      // S494m (D-DT153): the popup when the player catches a partner
				{ "dyn.lovers", 1.0f },           // S480: Lover written after N non-aggressive scenes together
				{ "appr.on", 0.0f },              // S484 (DT-6a, D-DT27): approaches, off by default
				{ "appr.poll", 15.0f },           // 8.1: seconds between polls
				{ "appr.radius", 20.0f },         // metres
				{ "appr.arousal", 60.0f },        // the approacher's arousal at least
				{ "appr.cooldown", 10.0f },       // minutes before the same pair again (S486: 10, approved)
				{ "appr.gap", 5.0f },             // S486 (D-DT93): minutes between any two approaches
				{ "appr.fromcool", 30.0f },       // S486 (D-DT93): minutes before the same approacher again
				{ "appr.max", 1.0f },             // S486 (D-DT100): approaches at once, 3 at most
				{ "appr.popup", 0.0f },           // S486 (D-DT102): answer with a popup, off by default
				{ "appr.focus", 1.0f },           // S490: an approach with the player is the conversation's focus (never NPC-NPC)
				{ "appr.pcvoice", 1.0f },         // S490: the LLM voices the player in their own approaches
				{ "appr.pcvoiceto", 0.0f },       // S490: the LLM voices the player when approached
				{ "appr.lock", 1.0f },            // S490: the pair starts no other SkyrimNet-SexLab scene until the approach's own
				{ "appr.pc", 2.0f },              // S486 (D-DT101): NPCs may approach you: 0 off, 1 ask first, 2 on
				{ "appr.pair", 0.0f },            // S486 (D-DT101); S544: unread, "appr.pairing" now
				{ "appr.pairing", 0.0f },         // S544: who with whom, a pairing number (DeDPairing.h), 0 anyone
				{ "appr.genderver", 0.0f },       // S544: the version of the gender settings in this save (GenderVersion)
				{ "appr.onlookers", 1.0f },       // S486 (D-DT100): onlookers react to NPC-NPC approaches
				{ "appr.quiet", 1.0f },           // S486 (D-DT99): Baka's and GS Poses' own cues held back during approaches
				{ "card.draw", 1.0f },            // S486 (D-DT94): the element draw on each card
				{ "appr.attempts", 2.0f },        // 8.6: tries before the refusal is accepted
				{ "appr.reply", 8.0f },           // D-DT38: the player's pause, seconds
				{ "appr.fw", 0.0f },              // 0 automatic (S534: follows Baka, else SexLab first), 1 SexLab, 2 OStim
				{ "appr.forced", 1.0f },          // S485 (DT-6b, D-DT39): forced methods after a no, on by default
				{ "appr.mengs", 0.0f },           // D-DT70; S494: retired (GS Poses' own gender policy decides)
				{ "appr.narrate", 1.0f },         // S494 (D-DT121 / D-DT123): the walk-over narrator line
				{ "appr.seduce", 1.0f },          // S494 (D-DT119): the seduction when the player approaches
				{ "appr.difficulty", 2.0f },      // S494 (D-DT124): 0 Always yes, 1 Easy, 2 Maybe, 3 Hard to get, 4 Never (suggestions)
				{ "appr.seducelines", 3.0f },     // S494 (D-DT124): lines each before the decision, 1..10
				{ "appr.pcshow", 1.0f },
				// S494g (AG-1, spec 8.9; D-DT130..D-DT140)
				{ "appr.samesex", 1.0f },         // S494k (the user): NPC approaches: 0 anything goes, 1 by orientation (DeD, SeverActions, SexLab)
				{ "behav.random", 1.0f },         // S494k (the user): Sexual Behavior traits at random, like kinks
				{ "behav.max", 2.0f },
				{ "orient.random", 0.0f },        // S494k (the user): off by default
				{ "orient.w.straight", 80.0f }, { "orient.w.bi", 12.0f }, { "orient.w.gay", 6.0f }, { "orient.w.ace", 2.0f },
				{ "card.nature", 1.0f },          // S494k: the backdrop line
				{ "appr.pcall", 0.0f },           // D-DT140: every opener for the player (off: their own sex's, as NPCs)
				{ "aggr.on", 0.0f },              // D-DT130: NPCs may take someone by force
				{ "aggr.arousal", 85.0f },
				{ "aggr.tie.friend", 1.0f }, { "aggr.tie.ally", 1.0f }, { "aggr.tie.partner", 1.0f }, { "aggr.tie.family", 1.0f },   // S542 (the user): never by force
				{ "aggr.cooldown", 60.0f },       // D-DT133: minutes; the pair, and the "wary" card note
				{ "aggr.public", 1.0f },          // D-DT134: 0 never in public, 1 no guard near, 2 anywhere
				{ "aggr.witness", 0.0f },         // D-DT134: witnesses step in
				{ "aggr.crime", 0.0f },           // D-DT134: a guard who sees it: a bounty (the player) or a confrontation          // D-DT47: Flirt / Ogle Body may make the player pose
				{ "appr.from.player", 0.0f }, { "appr.from.companions", 1.0f }, { "appr.from.npcs", 1.0f }, { "appr.from.men", 1.0f }, { "appr.from.women", 1.0f },   // D-DT33
				{ "appr.to.player", 1.0f }, { "appr.to.companions", 0.0f }, { "appr.to.npcs", 0.0f }, { "appr.to.men", 1.0f }, { "appr.to.women", 1.0f },
				{ "dyn.lovers_after", 5.0f },     // S480; S481 (the user): 5, so the 6th scene writes it               // S479: mirror the lines into one SeverActions block per actor
			};
			for (int k = 0; k < KinkCount(); ++k) d[std::string("kw.") + KinkAt(k).key] = KinkAt(k).weight;
			for (const auto& e : ElementList()) d[std::string("elw.") + e.key] = static_cast<float>(e.weight);
			return d;
		}
		const std::map<std::string, float> kDefaults = MakeDefaults();
		std::map<std::string, float> g_settings = kDefaults;
	}

	float Setting(const std::string& a_key)
	{
		std::lock_guard lk(g_setLock);
		if (auto it = g_settings.find(a_key); it != g_settings.end()) return it->second;
		if (auto it = kDefaults.find(a_key); it != kDefaults.end()) return it->second;
		return 0.0f;
	}

	void SetSetting(const std::string& a_key, float a_value)
	{
		std::lock_guard lk(g_setLock);
		g_settings[a_key] = a_value;
	}

	void ResetSettings()
	{
		std::lock_guard lk(g_setLock);
		g_settings = kDefaults;
	}

	std::vector<std::pair<std::string, float>> AllSettings()
	{
		std::lock_guard lk(g_setLock);
		std::vector<std::pair<std::string, float>> out;
		for (const auto& [k, v] : g_settings) {
			auto it = kDefaults.find(k);
			if (it == kDefaults.end() || it->second != v) out.emplace_back(k, v);
		}
		return out;
	}

	// ---- actors ----
	std::string NameOf(RE::Actor* a)
	{
		if (!a) return "?";
		const char* n = a->GetDisplayFullName();
		return n && *n ? n : "?";
	}

	std::string NameOf(std::uint32_t a_id)
	{
		if (auto* a = RE::TESForm::LookupByID<RE::Actor>(a_id)) return NameOf(a);
		if (auto* npc = RE::TESForm::LookupByID<RE::TESNPC>(a_id)) {
			const char* n = npc->GetName();
			return n && *n ? n : "?";
		}
		return "?";
	}

	bool IsFemale(RE::Actor* a)
	{
		auto* base = a ? a->GetActorBase() : nullptr;
		return base && base->GetSex() == RE::SEX::kFemale;
	}

	bool IsHumanoid(RE::Actor* a) { return a && a->HasKeywordString("ActorTypeNPC"); }

	// S481 (the user): relationships with an animal only when it has a name of its own. A unique actor (Shadowmere, Meeko,
	// a follower's named pet) or one whose shown name differs from its base's (a horse the player named) counts;
	// "Sabre Cat" or a bought "Horse" does not.
	bool IsRelatable(RE::Actor* a)
	{
		if (!a) return false;
		if (IsHumanoid(a)) return true;
		auto* base = a->GetActorBase();
		if (!base) return false;
		if (base->IsUnique()) return true;
		const char* shown = a->GetDisplayFullName();
		const char* own = base->GetName();
		return shown && *shown && own && std::string_view(shown) != std::string_view(own);
	}

	float DaysPassed()
	{
		auto* cal = RE::Calendar::GetSingleton();
		return cal ? cal->GetDaysPassed() : 0.0f;
	}

	std::uint32_t BaseOf(std::uint32_t a_ref)
	{
		auto* a = RE::TESForm::LookupByID<RE::Actor>(a_ref);
		auto* b = a ? a->GetActorBase() : nullptr;
		return b ? b->GetFormID() : 0;
	}

	// ---- the game's relationships ----
	namespace
	{
		std::unordered_set<std::string> g_unknownLabels;   // logged once each

		// A reference for a base: the player, else a loaded actor with that base (unique NPCs are found when near).
		std::uint32_t RefOfBase(RE::TESNPC* a_base)
		{
			if (!a_base) return 0;
			auto* pc = RE::PlayerCharacter::GetSingleton();
			if (pc && pc->GetActorBase() == a_base) return pc->GetFormID();
			if (auto* pl = RE::ProcessLists::GetSingleton()) {
				for (auto& h : pl->highActorHandles) {
					auto ap = h.get();
					if (ap && ap->GetActorBase() == a_base) return ap->GetFormID();
				}
			}
			return 0;
		}

		// S575: the bases someone in the world has, in any place and state (a child sent home by its mod is disabled, but
		// there). Read once per load and per opened panel, and only when the player has family in the plugins.
		std::mutex                        g_worldLock;
		bool                              g_worldRead = false;
		std::unordered_set<std::uint32_t> g_world;

		bool InWorld(std::uint32_t a_base)
		{
			std::lock_guard lk(g_worldLock);
			if (!g_worldRead) {
				g_worldRead = true;
				g_world.clear();
				const auto t0 = std::chrono::steady_clock::now();
				std::size_t people = 0;
				{
					const auto& [map, lock] = RE::TESForm::GetAllForms();
					[[maybe_unused]] const RE::BSReadLockGuard guard{ lock };
					if (map) {
						for (auto& [id, form] : *map) {
							if (!form || form->GetFormType() != RE::FormType::ActorCharacter || form->IsDeleted()) continue;
							auto* a = static_cast<RE::Actor*>(form);
							auto* b = a->GetActorBase();
							if (!b) continue;
							++people;
							g_world.insert(b->GetFormID());
							if ((b->GetFormID() >> 24) == 0xFF)   // made from a template: the base it was placed from
								if (auto* x = a->extraList.GetByType<RE::ExtraLeveledCreature>(); x && x->originalBase) g_world.insert(x->originalBase->GetFormID());
						}
					}
				}
				SKSE::log::info("{} who is in the world: {} people read in {} ms -- S575", kTag, people,
					std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
			}
			return g_world.contains(a_base);
		}

		std::mutex              g_hiddenLock;
		std::vector<HiddenPair> g_hidden;

		bool IsHiddenPair(std::uint32_t a_base, std::uint32_t a_other)
		{
			std::lock_guard lk(g_hiddenLock);
			return std::any_of(g_hidden.begin(), g_hidden.end(),
				[&](const HiddenPair& p) { return (p.a == a_base && p.b == a_other) || (p.a == a_other && p.b == a_base); });
		}

		std::optional<Role> GameRole(RE::BGSRelationship* a_rel, RE::TESNPC* a_holderBase)
		{
			const bool holderIsFirst = a_rel->npc1 == a_holderBase;   // npc1 is the association's "parent" member
			const bool female = a_holderBase->GetSex() == RE::SEX::kFemale;
			if (auto* t = a_rel->assocType) {
				const auto& label = t->associationLabels[holderIsFirst ? 0 : 1][female ? 1 : 0];
				const std::string text = label.c_str() ? label.c_str() : "";
				if (auto r = RoleFromLabel(text)) return r;
				const char* ed = t->GetFormEditorID();
				const std::string edid = ed ? ed : "";
				if (_stricmp(edid.c_str(), "Spouse") == 0 || _stricmp(text.c_str(), "Spouse") == 0) return female ? Role::Wife : Role::Husband;
				if (_stricmp(edid.c_str(), "Courting") == 0 || _stricmp(text.c_str(), "Courting") == 0) return Role::Lover;
				const std::string key = std::format("{:08X}|{}", t->GetFormID(), text);
				if (g_unknownLabels.insert(key).second)
					SKSE::log::info("{} game association not mapped: {} '{}' label '{}' (family={})", kTag, std::format("{:08X}", t->GetFormID()),
						edid, text, t->flags.any(RE::BGSAssociationType::FLAGS::kFamily) ? 1 : 0);
				return std::nullopt;
			}
			switch (static_cast<int>(a_rel->level.underlying())) {   // 0 lover .. 8 archnemesis (spec 6.5 draft mapping)
			case 0: return Role::Lover;
			case 1: return Role::Ally;
			case 2: case 3: return Role::Friend;
			case 6: case 7: return Role::Enemy;
			case 8: return Role::ArchNemesis;
			default: return std::nullopt;   // acquaintance, rival
			}
		}
	}

	namespace
	{
		std::string KnownName(std::uint32_t a_ref, std::uint32_t a_base)
		{
			auto n = NameOf(a_ref);
			return n == "?" && a_base ? NameOf(a_base) : n;
		}

		bool SamePair(const Tie& a, std::uint32_t a_ref, std::uint32_t a_base)
		{
			return (a_ref && a.otherRef == a_ref) || (a_base && a.otherBase == a_base);
		}
	}

	void HidePair(std::uint32_t a_base, std::uint32_t a_other, bool a_hide)
	{
		if (!a_base || !a_other) return;
		const bool was = IsHiddenPair(a_base, a_other);
		std::lock_guard lk(g_hiddenLock);
		if (a_hide && !was) g_hidden.push_back({ a_base, a_other });
		else if (!a_hide) std::erase_if(g_hidden, [&](const HiddenPair& p) { return (p.a == a_base && p.b == a_other) || (p.a == a_other && p.b == a_base); });
	}

	std::vector<HiddenPair> HiddenPairs()
	{
		std::lock_guard lk(g_hiddenLock);
		return g_hidden;
	}

	void HiddenLoad(std::vector<HiddenPair> a_pairs)
	{
		{
			std::lock_guard lk(g_hiddenLock);
			g_hidden = std::move(a_pairs);
		}
		WorldForget();
	}

	void WorldForget()
	{
		std::lock_guard lk(g_worldLock);
		g_worldRead = false;
	}

	// S540 (the user: "the users manual settings should always win"): for the romance of a pair, in this order: the player's
	// own tag, MARAS, Dirty Talk's automatic tag, the bio's answer (Checks.cpp), the game. The losers stay in the list, struck through.
	std::vector<Tie> TiesOf(RE::Actor* a_holder)
	{
		std::vector<Tie> out;
		if (!a_holder) return out;
		const auto holderId = a_holder->GetFormID();

		// DeD's own tags first (manual, auto)
		for (const auto& t : Store::Get().Held(holderId)) {
			Tie tie;
			tie.otherRef = t.target;
			tie.otherBase = PairBase(t.target);   // S540: known while the other is not loaded too
			tie.otherName = KnownName(t.target, tie.otherBase);
			tie.role = t.role;
			tie.source = t.source;
			out.push_back(std::move(tie));
		}

		const auto manual = [&](std::uint32_t a_ref, std::uint32_t a_base) -> Tie* {
			for (auto& d : out)
				if (d.source == Source::Manual && CategoryOf(d.role) == Category::Romance && SamePair(d, a_ref, a_base)) return &d;
			return nullptr;
		};
		for (auto& d : out)   // S540: an automatic romance tag gives way to the player's own
			if (d.source == Source::Auto && CategoryOf(d.role) == Category::Romance)
				if (const auto* m = manual(d.otherRef, d.otherBase)) {
					d.hidden = true;
					d.hiddenBy = RoleName(m->role);
				}

		// S494m (D-DT141 / D-DT143): MARAS's records, read live. A current partner is a tie with the badge MARAS (married:
		// Husband / Wife; engaged, dating and lover: Lover with MARAS's word). S540: MARAS's exes are ties too (Ex-husband /
		// Ex-wife / Ex-lover), wherever the ex is. Dirty Talk's automatic romance tags for a pair MARAS knows are struck through.
		if (MarasOn()) {
			const bool female = IsFemale(a_holder);
			for (const auto& m : MarasTiesOf(holderId)) {
				const auto otherBase = PairBase(m.other);
				Tie tie;
				if (m.status == "married") tie.role = female ? Role::Wife : Role::Husband;
				else if (m.status == "divorced") tie.role = female ? Role::ExWife : Role::ExHusband;
				else if (m.status == "engaged" || m.status == "dating" || m.status == "lover") tie.role = Role::Lover;
				else if (m.status == "jilted" || m.status == "exdating" || m.status == "exlover") tie.role = Role::ExLover;
				else continue;
				tie.otherRef = m.other;
				tie.otherBase = otherBase;
				tie.otherName = KnownName(m.other, otherBase);
				tie.label = m.status == "engaged" ? (female ? "Fiancee" : "Fiance") : m.status == "dating" ? "Dating partner" :
				            m.status == "jilted" ? (female ? "Ex-fiancee" : "Ex-fiance") : m.status == "exdating" ? "Ex-partner" : "";   // draft text
				tie.source = Source::Maras;
				tie.open = m.open && IsPartner(tie.role);
				if (auto* own = manual(m.other, otherBase)) {   // S540: the player's tag wins; MARAS's "open" still counts for a partner
					if (tie.open && IsPartner(own->role)) own->open = true;
					tie.hidden = true;
					tie.hiddenBy = RoleName(own->role);
				} else {
					for (auto& d : out)
						if (d.source == Source::Auto && SamePair(d, m.other, otherBase) && CategoryOf(d.role) == Category::Romance && !d.hidden) {
							d.hidden = true;
							d.hiddenBy = "MARAS";
							d.hiddenNote = std::format("MARAS has this pair as {}.", m.status);   // draft text
						}
				}
				out.push_back(std::move(tie));
			}
		}

		// the game's relationships, live
		auto* base = a_holder->GetActorBase();
		if (Setting("rel.game") >= 0.5f && base && base->relationships) {
			int notThere = 0;   // S575
			for (auto* rel : *base->relationships) {
				if (!rel || (rel->npc1 != base && rel->npc2 != base)) continue;
				auto* other = rel->npc1 == base ? rel->npc2 : rel->npc1;
				if (!other || other == base) continue;
				auto role = GameRole(rel, base);
				// S540: a couple of the plugins that is none any more in this save
				if (const int was = RelationshipEnded(rel, role && CategoryOf(*role) == Category::Romance))
					role = was == 1 ? Role::ExLover : base->GetSex() == RE::SEX::kFemale ? Role::ExWife : Role::ExHusband;
				if (!role) continue;
				// S482 (the user: "overkill and mostly irrelevant"): from the game only family and romance; the friend / ally /
				// enemy ranks that quests and mods hand out (the player gets dozens, many with people never met) are left out
				if (CategoryOf(*role) != Category::Family && CategoryOf(*role) != Category::Romance) continue;
				const auto otherRef = RefOfBase(other);
				// S482: an animal only with a name of its own (D-DT82): loaded, the shown name decides; not loaded, a unique base
				if (auto* oa = otherRef ? RE::TESForm::LookupByID<RE::Actor>(otherRef) : nullptr) {
					if (!IsRelatable(oa)) continue;
				} else if (!(other->race && other->race->HasKeywordString("ActorTypeNPC")) && !other->IsUnique()) {
					continue;
				}
				// S575: a pregnancy mod's grown-up children are the player's family in the plugin from the start, one for each
				// race and sex; only who has been born into the world counts
				if (!otherRef && a_holder->IsPlayerRef() && CategoryOf(*role) == Category::Family && !InWorld(other->GetFormID())) {
					++notThere;
					continue;
				}
				Tie tie;
				tie.otherBase = other->GetFormID();
				tie.otherRef = otherRef;
				tie.otherName = tie.otherRef ? NameOf(tie.otherRef) : NameOf(other->GetFormID());
				tie.role = *role;
				tie.source = Source::Game;
				// S540: the player's marriage: the game's marriage faction (vanilla has no "spouse" record for it)
				if (CategoryOf(tie.role) == Category::Romance && (a_holder->IsPlayerRef() || tie.otherRef == 0x14)) {
					auto* npc = a_holder->IsPlayerRef() ? RE::TESForm::LookupByID<RE::Actor>(tie.otherRef) : a_holder;
					const bool fem = base->GetSex() == RE::SEX::kFemale;
					if (const int pm = PlayerMarriage(npc); pm) tie.role = pm == 1 ? (fem ? Role::Wife : Role::Husband) : (fem ? Role::ExWife : Role::ExHusband);
				}
				// D-DT18: a DeD tag of the same category for this pair hides the game's tie
				for (const auto& d : out) {
					if (d.source == Source::Game || d.source == Source::Bio || d.hidden || !SamePair(d, tie.otherRef, tie.otherBase)) continue;
					if (CategoryOf(d.role) == CategoryOf(tie.role)) {
						tie.hidden = true;
						tie.hiddenBy = RoleName(d.role);
						if (d.source == Source::Maras) tie.hiddenNote = "MARAS has a record for this pair.";   // S494m (draft text)
						break;
					}
				}
				if (!tie.hidden && CategoryOf(tie.role) == Category::Romance && tie.otherRef && MarasHasPair(holderId, tie.otherRef)) {   // S494m
					tie.hidden = true;
					tie.hiddenBy = "MARAS";
					tie.hiddenNote = "MARAS has a record for this pair.";   // draft text
				}
				// S540: the bio says the marriage ended (asked by the cards, Checks.cpp)
				if (!tie.hidden && (tie.role == Role::Husband || tie.role == Role::Wife) && SpouseSays(base->GetFormID(), tie.otherBase) == Spouse::Ended) {
					tie.role = tie.role == Role::Wife ? Role::ExWife : Role::ExHusband;
					tie.source = Source::Bio;
				}
				if (IsHiddenPair(base->GetFormID(), tie.otherBase)) {   // S575: the player hid it
					tie.hidden = true;
					tie.byUser = true;
				}
				out.push_back(std::move(tie));
			}
			if (static int s_said = 0; a_holder->IsPlayerRef() && notThere != s_said) {
				s_said = notThere;
				SKSE::log::info("{} the player's family in the plugins: {} not in the world, left out -- S575", kTag, notThere);
			}
			// S540: a former spouse of the player whom the game no longer ties to the player at all
			const auto playerEx = [&](std::uint32_t a_ref, std::uint32_t a_base) {
				for (const auto& d : out)
					if (CategoryOf(d.role) == Category::Romance && SamePair(d, a_ref, a_base)) return;
				Tie tie;
				tie.otherRef = a_ref;
				tie.otherBase = a_base;
				tie.otherName = KnownName(a_ref, a_base);
				tie.role = base->GetSex() == RE::SEX::kFemale ? Role::ExWife : Role::ExHusband;
				tie.source = Source::Game;
				tie.hidden = tie.byUser = IsHiddenPair(base->GetFormID(), a_base);   // S575
				out.push_back(std::move(tie));
			};
			if (a_holder->IsPlayerRef()) {
				for (const auto b : PlayerExes()) playerEx(RefOfBase(RE::TESForm::LookupByID<RE::TESNPC>(b)), b);
			} else if (PlayerMarriage(a_holder) == 2) {
				if (auto* pc = RE::PlayerCharacter::GetSingleton()) playerEx(pc->GetFormID(), BaseOf(pc->GetFormID()));
			}
		}
		return out;
	}
}
