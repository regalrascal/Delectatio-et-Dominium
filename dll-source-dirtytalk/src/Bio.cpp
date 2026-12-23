// DeD Dirty Talk - the relationship bio block (spec 6.9, D-DT68; S479). Each DeD tag (manual now, dynamic from DT-4)
// gives its holder one bio line, the counterpart tag gives the target one: both sides from the same write. The lines are
// built on the game thread whenever a tag or a text changes and on each load; the decorator ded_dt_bio_relations only
// copies the finished text (SkyrimNet calls it from its own threads). Text: a per-role default (the Reactions tab,
// "Relationship texts" group, kept with the other edited cues in DirtyTalkReactions.json) or a per-pair text stored with
// the tag in the cosave. <holder> / <target> are filled with names. S481 (the user): the section shows only for someone in
// or watching a scene (they have a cue card), so regular bio reads stay clean; the SkyrimNet nudge and the SeverActions
// mirror of S479 are gone (lasting notes belong in the player's own SkyrimNet bio). Children: no line, ever (R0).
// Default lines are draft text (register entry 157). ASCII only.
#include "PCH.h"
#include "Custom.h"
#include "Kinks.h"
#include "Module.h"
#include "Scene.h"
#include "Tags.h"

#include <algorithm>
#include <map>
#include <mutex>
#include <set>
#include <tuple>
#include <unordered_map>

#include "PublicAPI.h"

namespace DT
{
	namespace
	{
		constexpr std::size_t kMaxLine = 200;

		// draft text (register entry 157); index = Role
		constexpr const char* kDefault[] = {
			"<holder> and <target> are friends.",                                   // Friend
			"<holder> is <target>'s ally.",                                         // Ally
			"<holder> and <target> are lovers.",                                    // Lover
			"<holder> counts <target> as an enemy.",                                // Enemy
			"<holder> sees <target> as a nemesis.",                                 // Nemesis
			"<holder> sees <target> as an arch-nemesis, the enemy above all others.",   // ArchNemesis
			"<holder> once forced <target> into sex.",                              // Rapist
			"<holder> is <target>'s leader.",                                       // Leader
			"<holder> is <target>'s revered leader.",                               // GreatLeader
			"<holder> follows <target>.",                                           // Disciple
			"<holder> is <target>'s devoted follower.",                             // DevotedDisciple
			"<holder> is <target>'s father.",
			"<holder> is <target>'s mother.",
			"<holder> is <target>'s son.",
			"<holder> is <target>'s daughter.",
			"<holder> is <target>'s brother.",
			"<holder> is <target>'s sister.",
			"<holder> is <target>'s uncle.",
			"<holder> is <target>'s aunt.",
			"<holder> is <target>'s nephew.",
			"<holder> is <target>'s niece.",
			"<holder> is <target>'s step-father.",
			"<holder> is <target>'s step-mother.",
			"<holder> is <target>'s step-son.",
			"<holder> is <target>'s step-daughter.",
			"<holder> and <target> are cousins.",
			"<holder> is <target>'s grandfather.",
			"<holder> is <target>'s grandmother.",
			"<holder> is <target>'s grandson.",
			"<holder> is <target>'s granddaughter.",
			"<holder> is <target>'s husband.",
			"<holder> is <target>'s wife.",
			"<holder> was once forced into sex by <target>.",                       // VictimOf ("Rape victim", S481)
			"<holder> is <target>'s ex-husband.",                                    // S540
			"<holder> is <target>'s ex-wife.",
			"<holder> and <target> used to be lovers.",
		};
		static_assert(std::size(kDefault) == static_cast<std::size_t>(Role::Count));

		using PairKey = std::tuple<std::uint32_t, std::uint32_t, std::uint8_t>;
		std::mutex g_mx;
		std::map<PairKey, std::string> g_pair;                 // per-pair texts (cosave)
		struct Line { std::uint32_t other = 0; std::string text; bool romance = false; };   // S494m: romance, for MARAS's pairs (D-DT144)
		using Lines = std::vector<Line>;
		std::unordered_map<std::uint32_t, Lines> g_bio;   // finished lines per actor (the decorator picks from them)
		constexpr std::size_t kMaxShown = 8;               // S482: at most this many lines in one bio read

		PairKey Key(std::uint32_t h, std::uint32_t t, Role r) { return { h, t, static_cast<std::uint8_t>(r) }; }

		void Replace(std::string& s, std::string_view from, const std::string& to)
		{
			for (std::size_t at = 0; (at = s.find(from, at)) != std::string::npos; at += to.size()) s.replace(at, from.size(), to);
		}

		bool On() { return Setting("dt.on") >= 0.5f && Setting("bio.rel") >= 0.5f; }

		bool Adult(std::uint32_t a_id)
		{
			auto* a = RE::TESForm::LookupByID<RE::Actor>(a_id);
			return !a || !a->IsChild();   // an unloaded actor's base is not checked here: the tag was refused for a child (R0)
		}

		// game thread: the actor's lines, one per tag they hold
		Lines Build(std::uint32_t a_actor)
		{
			if (!Adult(a_actor)) return {};
			Lines out;
			const auto held = Store::Get().Held(a_actor);
			for (const auto& t : held) {
				if (!Adult(t.target)) continue;
				// S540: an automatic romance tag gives way to the player's own for the pair, as on the card
				if (t.source == Source::Auto && CategoryOf(t.role) == Category::Romance &&
					std::any_of(held.begin(), held.end(), [&](const Tag& x) { return x.target == t.target && x.source == Source::Manual && CategoryOf(x.role) == Category::Romance; })) continue;
				auto line = BioLine(t.holder, t.target, t.role);
				if (!line.empty()) out.push_back({ t.target, std::move(line), CategoryOf(t.role) == Category::Romance && t.source != Source::Manual });   // S540: a tag the player set always shows
			}
			return out;
		}
	}

	const char* RoleDefaultText(Role a_role)
	{
		const auto i = static_cast<std::size_t>(a_role);
		return i < std::size(kDefault) ? kDefault[i] : "";
	}

	std::string BioRaw(std::uint32_t a_holder, std::uint32_t a_target, Role a_role)
	{
		{
			std::lock_guard lk(g_mx);
			if (auto it = g_pair.find(Key(a_holder, a_target, a_role)); it != g_pair.end()) return it->second;
		}
		return CueText("rel", static_cast<int>(a_role));
	}

	bool BioCustom(std::uint32_t a_holder, std::uint32_t a_target, Role a_role)
	{
		std::lock_guard lk(g_mx);
		return g_pair.contains(Key(a_holder, a_target, a_role));
	}

	std::string BioLine(std::uint32_t a_holder, std::uint32_t a_target, Role a_role)
	{
		std::string s = BioRaw(a_holder, a_target, a_role);
		Replace(s, "<holder>", NameOf(a_holder));
		Replace(s, "<target>", NameOf(a_target));
		return s;
	}

	std::string BioSetPair(std::uint32_t a_holder, std::uint32_t a_target, Role a_role, const std::string& a_text)
	{
		std::string s;
		bool replaced = false;
		for (char c : a_text) {
			const auto u = static_cast<unsigned char>(c);
			if (u > 127) { replaced = true; if ((u & 0xC0) != 0x80) s += '?'; }
			else if (u < 32 || u == 127) s += ' ';
			else s += c == '{' ? '(' : c == '}' ? ')' : c;   // SkyrimNet reads { as a template
		}
		const auto a = s.find_first_not_of(' ');
		s = a == std::string::npos ? std::string{} : s.substr(a, s.find_last_not_of(' ') - a + 1);
		const bool cut = s.size() > kMaxLine;
		if (cut) s.resize(kMaxLine);
		if (AgeWord(s)) {   // S482 (D-DT67)
			SKSE::log::info("[DeD.DT] custom refused bio line: age word -- S482");
			return kAdultsOnly;
		}
		const bool reset = s.empty() || s == CueText("rel", static_cast<int>(a_role));
		{
			std::lock_guard lk(g_mx);
			if (reset) g_pair.erase(Key(a_holder, a_target, a_role));
			else g_pair[Key(a_holder, a_target, a_role)] = s;
		}
		SKSE::log::info("[DeD.DT] bio relations {} -> {}: {} ({}) written -- S479", NameOf(a_holder), NameOf(a_target), RoleKey(a_role),
			reset ? "default" : "custom");
		BioRebuild(a_holder);
		if (reset) return "Back to the default.";
		if (cut) return std::format("Saved, cut to {} characters.", kMaxLine);
		return replaced ? "Saved; special characters were replaced." : "Saved.";
	}

	void BioRebuild(std::uint32_t a_actor)
	{
		auto lines = On() ? Build(a_actor) : Lines{};
		std::lock_guard lk(g_mx);
		if (lines.empty()) g_bio.erase(a_actor);
		else g_bio[a_actor] = std::move(lines);
	}

	void BioRebuildAll(const char* a_why)
	{
		std::set<std::uint32_t> ids;
		for (const auto& t : Store::Get().All()) ids.insert(t.holder);
		{
			std::lock_guard lk(g_mx);
			for (const auto& [id, _] : g_bio) ids.insert(id);
			g_bio.clear();
		}
		int lines = 0;
		for (const auto id : ids) {
			auto built = On() ? Build(id) : Lines{};
			if (built.empty()) continue;
			lines += static_cast<int>(built.size());
			std::lock_guard lk(g_mx);
			g_bio[id] = std::move(built);
		}
		SKSE::log::info("[DeD.DT] bio relations rebuilt ({}): {} line(s) for {} actor(s){} -- S479", a_why, lines, ids.size(), On() ? "" : "; section off");
	}

	void BioChanged(std::uint32_t a_holder, std::uint32_t a_target, Role a_role, Role a_back, bool a_removed)
	{
		(void)a_back;
		const bool c1 = BioCustom(a_holder, a_target, a_role), c2 = BioCustom(a_target, a_holder, a_back);
		if (a_removed) {
			std::lock_guard lk(g_mx);
			g_pair.erase(Key(a_holder, a_target, a_role));
			g_pair.erase(Key(a_target, a_holder, Counterpart(a_role, false)));
			g_pair.erase(Key(a_target, a_holder, Counterpart(a_role, true)));
		}
		const char* what = a_removed ? "removed" : "written";
		SKSE::log::info("[DeD.DT] bio relations {} -> {}: {} ({}) {} -- S479", NameOf(a_holder), NameOf(a_target), RoleKey(a_role), c1 ? "custom" : "default", what);
		SKSE::log::info("[DeD.DT] bio relations {} -> {}: {} ({}) {} -- S479", NameOf(a_target), NameOf(a_holder), RoleKey(a_back), c2 ? "custom" : "default", what);
		BioRebuild(a_holder);
		BioRebuild(a_target);
	}

	std::string BioRelText(RE::Actor* a_actor)
	{
		if (!a_actor || a_actor->IsChild()) return {};   // R0
		if (CardOf(a_actor->GetFormID()).empty()) return {};   // S481 (the user): only in or watching a scene
		Lines lines;
		{
			std::lock_guard lk(g_mx);
			auto it = g_bio.find(a_actor->GetFormID());
			if (it == g_bio.end()) return {};
			lines = it->second;
		}
		// S482 (the user: the player can know everyone): only lines about people in or watching a scene now (they have a cue
		// card), at most kMaxShown; the actor's other tags stay out of the prompt
		std::string out;
		std::size_t n = 0;
		for (const auto& [other, line, romance] : lines) {
			if (n >= kMaxShown) break;
			if (CardOf(other).empty()) continue;
			if (romance && MarasHasPair(a_actor->GetFormID(), other)) continue;   // S494m (D-DT144): MARAS's own bio says it
			out += (out.empty() ? "" : "\n") + line;
			++n;
		}
		return out;
	}

	std::vector<BioPair> BioPairs()
	{
		std::lock_guard lk(g_mx);
		std::vector<BioPair> out;
		for (const auto& [k, v] : g_pair) out.push_back({ std::get<0>(k), std::get<1>(k), static_cast<Role>(std::get<2>(k)), v });
		return out;
	}

	void BioLoad(std::vector<BioPair> a_pairs)
	{
		std::lock_guard lk(g_mx);
		g_pair.clear();
		g_bio.clear();
		for (auto& p : a_pairs) g_pair[Key(p.holder, p.target, p.role)] = std::move(p.text);
	}

	void BioClear()
	{
		std::lock_guard lk(g_mx);
		g_pair.clear();
		g_bio.clear();
	}

	void BioInit()
	{
		bool ok = false;
		if (FindFunctions() && PublicRegisterDecorator)
			ok = PublicRegisterDecorator("ded_dt_bio_relations", "DeD Dirty Talk: the actor's DeD relationship lines for the bio (empty without DeD tags)",
				[](RE::Actor* a) { return BioRelText(a); });
		SKSE::log::info("[DeD.DT] bio relations decorator {} (shown only in or watching a scene) -- S481", ok ? "registered" : "NOT registered");
	}

	void BioOnLoad()
	{
		BioRebuildAll("load");
	}
}
