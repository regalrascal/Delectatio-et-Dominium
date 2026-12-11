// DeD Dirty Talk - custom kinks and elements (spec 4.9, leg DT-3b, S482): the player's own file, read-only packs, the
// text check (adults only). Game thread unless noted. ASCII only.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace DT
{
	constexpr std::size_t kCustomMaxKinks = 40;      // 4.9 D
	constexpr std::size_t kCustomMaxElements = 24;
	constexpr std::size_t kCustomMaxConds = 3;       // 4.9 C

	struct CustomCond
	{
		std::string kind;    // words | kind | race | rel | state | count | watched | place | scene | speaker
		std::string value;
		bool        neg = false;       // "not"
		bool        partner = false;   // state: on a partner instead of the speaker
	};

	struct CustomKink
	{
		std::string                id, name, desc;
		std::array<std::string, 3> cues;   // low / slightly / fully aroused
		std::string                pack;   // "" = the player's own
	};

	struct CustomElement
	{
		std::string                id, name;
		int                        weight = 50;
		bool                       everyday = false;   // quiet while a planner element is on (D-DT61)
		std::array<std::string, 6> cells;
		std::string                kink;               // the kink key that picks the kink row, "" = none
		std::vector<CustomCond>    conds;
		std::string                pack;
	};

	// ---- the text check (4.9 E, D-DT67): the one place the age words live ----
	bool        AgeWord(std::string_view a_text);   // true = an age word as a whole word, or a number under 18 with "years old" / "yo"
	std::string CleanText(std::string_view a_text, std::size_t a_most, bool* a_replaced = nullptr, bool* a_cut = nullptr);
	inline constexpr const char* kAdultsOnly = "Not saved: Dirty Talk is for adults only.";

	// ---- the store (any thread reads copies) ----
	void                         CustomInit();   // kDataLoaded, before KinksInit's SeverActions work: own file, then packs
	std::vector<CustomKink>      CustomKinks();
	std::vector<CustomElement>   CustomElements();
	std::optional<CustomKink>    CustomKinkOf(std::string_view a_kinkKey);   // "custom:<id>"
	std::optional<CustomElement> CustomElementOf(const std::string& a_id);

	// condition types for the panel: key, label, the values it takes ("" = free text)
	struct CondType { const char* key; const char* label; const char* values; };
	const std::vector<CondType>& CondTypes();
	std::string CondText(const CustomCond& a_cond);   // "Scene words: oral, blowjob" (for the panel and the log)

	// ---- panel edits of the player's own items; each returns a one-line notice ----
	std::string CustomNew(bool a_kink, const std::string& a_name, std::string& a_id);
	std::string CustomSet(bool a_kink, const std::string& a_id, const std::string& a_field, const std::string& a_text);
	std::string CustomDelete(bool a_kink, const std::string& a_id);
	std::string CustomCopy(bool a_kink, const std::string& a_id, std::string& a_newId);   // a pack item into the player's own
}
