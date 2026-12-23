// DeD Dirty Talk - cues as story facts (spec 8.8.12, S543); see Cues.h. ASCII only.
#include "PCH.h"
#include "Cues.h"
#include "Kinks.h"
#include "Module.h"

#include <mutex>
#include <unordered_map>

#include "PublicAPI.h"

namespace DT
{
	namespace
	{
		constexpr double kNoteFor = 30.0;
		struct Note { std::string text; double until = 0.0; };
		std::mutex                              g_nx;
		std::unordered_map<std::uint32_t, Note> g_notes;
		Note                                    g_narr;

		// the decision prompts' keys (approach.prompt, approach_reply.prompt, approach_refused.prompt) -> draft words, no pronouns
		struct Word { const char* key; const char* text; };
		constexpr Word kApproach[] = {
			{ "tender", "soft-spoken and careful" }, { "playful", "teasing, with a grin" }, { "bold", "sure and outspoken" },
			{ "crude", "crude and openly hungry" }, { "shy", "shy and a little clumsy with the words" }, { "smooth", "smooth and full of flattery" },
			{ "commanding", "in charge and used to being listened to" }, { "earnest", "honest and serious about it" } };
		constexpr Word kReply[] = {
			{ "warm", "warm and kind about it" }, { "eager", "eager and not hiding it" }, { "shy", "shy and a little flustered" },
			{ "teasing", "teasing, with a laugh" }, { "calm", "calm and matter-of-fact" }, { "nervous", "nervous and unsure" },
			{ "cold", "cold and curt" }, { "angry", "angry and offended" }, { "scornful", "scornful and unimpressed" } };
		constexpr Word kLetGo[] = {
			{ "graceful", "gracefully and without a grudge" }, { "sulky", "sulking about it" }, { "teasing", "laughing it off with a tease" },
			{ "hurt", "hurt and gone quiet" }, { "scornful", "scornful, as if it never mattered" } };

		// Sexual Behavior traits as words, the telling ones first; no = also fits someone saying no
		struct TraitWord { const char* key; const char* text; bool no; };
		constexpr TraitWord kTraits[] = {
			{ "violent", "rough", false }, { "depraved", "shameless", false }, { "traumatized", "guarded", true }, { "shy", "shy", true },
			{ "innocent", "unsure", true }, { "reserved", "reserved", true }, { "dominant", "commanding", true }, { "bold", "bold", true },
			{ "playful", "playful", true }, { "flirtatious", "flirty", false }, { "romantic", "tender", false }, { "gentle", "gentle", true },
			{ "passionate", "passionate", false }, { "sensual", "sensual", false }, { "submissive", "yielding", false },
			{ "very-high-libido", "hungry", false }, { "patient", "patient", true }, { "curious", "curious", false } };

		template <std::size_t N>
		std::string Text(const Word (&a_words)[N], std::string_view a_key)
		{
			for (const auto& w : a_words)
				if (a_key == w.key) return std::string(", ") + w.text;
			return {};
		}
	}

	void CueNote(std::uint32_t a_actor, const std::string& a_note)
	{
		std::lock_guard lk(g_nx);
		const double now = ProbeNow();
		std::erase_if(g_notes, [&](const auto& x) { return x.second.until < now; });
		g_notes[a_actor] = { a_note, now + kNoteFor };
	}

	std::string CueNoteOf(std::uint32_t a_actor)
	{
		std::lock_guard lk(g_nx);
		auto it = g_notes.find(a_actor);
		return it != g_notes.end() && it->second.until >= ProbeNow() ? it->second.text : std::string{};
	}

	void NarratorNote(const std::string& a_note)
	{
		std::lock_guard lk(g_nx);
		g_narr = { a_note, ProbeNow() + kNoteFor };
	}

	std::string TraitManner(std::uint32_t a_actor, bool a_no)
	{
		std::string s;
		int n = 0;
		const auto has = KinkStore::Of(a_actor);
		for (const auto& w : kTraits) {
			bool ok = false;
			for (const auto& e : has) {
				const auto& d = KinkAt(e.kink);
				ok = ok || (d.group == 1 && !d.gone && std::string_view(d.key) == w.key);
			}
			if (!ok || (a_no && !w.no)) continue;
			s += (n ? " and " : ", ") + std::string(w.text);
			if (++n == 2) break;
		}
		return s.empty() ? s : s + " as ever";
	}

	std::string MannerClause(MannerFor a_for, std::string_view a_key, std::uint32_t a_actor)
	{
		std::string s;
		switch (a_for) {
		case MannerFor::Approach: s = Text(kApproach, a_key); break;
		case MannerFor::Yes: s = a_key == "angry" || a_key == "scornful" ? std::string{} : Text(kReply, a_key); break;
		case MannerFor::No: s = a_key == "eager" ? std::string{} : Text(kReply, a_key); break;
		case MannerFor::LetGo: s = Text(kLetGo, a_key); break;
		}
		return !s.empty() ? s : TraitManner(a_actor, a_for == MannerFor::No || a_for == MannerFor::LetGo);
	}

	void CuesInit()
	{
		bool ok = false;
		if (FindFunctions() && PublicRegisterDecorator)
			ok = PublicRegisterDecorator("ded_dt_narrator", "DeD Dirty Talk: how the narrator tells the moment Dirty Talk just named (ask with the player; empty otherwise)",
				[](RE::Actor* a) {
					if (!a || !a->IsPlayerRef()) return std::string{};
					std::lock_guard lk(g_nx);
					return g_narr.until >= ProbeNow() ? g_narr.text : std::string{};
				});
		SKSE::log::info("{} cues as story facts: narrator decorator {} -- S543", kTag, ok ? "registered" : "NOT registered");
	}
}
