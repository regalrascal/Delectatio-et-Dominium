// DeD Dirty Talk - cues as story facts (spec 8.8.12, S543). What SkyrimNet stores as an event is replayed to later prompts, so it
// holds only what happened and how the person goes about it; directions ("keep it short") travel as a passing note on the cue
// card, or in the narrator's own prompt lane, and are never stored. ASCII only.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace DT
{
	void        CueNote(std::uint32_t a_actor, const std::string& a_note);   // for the speaker's next line; gone after 30 s
	std::string CueNoteOf(std::uint32_t a_actor);                            // any thread; "" = none
	void        NarratorNote(const std::string& a_note);                     // the same for the narrator

	// how someone goes about it, as a clause for a sentence: ", teasing and playful" ("" = nothing known)
	enum class MannerFor { Approach, Yes, No, LetGo };
	std::string MannerClause(MannerFor a_for, std::string_view a_key, std::uint32_t a_actor);   // the decision's pick, else the traits
	std::string TraitManner(std::uint32_t a_actor, bool a_no = false);                          // the Sexual Behavior traits only

	void CuesInit();   // kDataLoaded: the narrator's decorator
}
