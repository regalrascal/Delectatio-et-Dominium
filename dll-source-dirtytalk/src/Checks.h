// DeD Dirty Talk - what the bio, Lovers Ledger and the game's own records say about someone (S540; spec 6.11). ASCII only.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace DT
{
	void ChecksInit();     // kDataLoaded: the game's relationships as the plugins have them, Lovers Ledger present or not
	void ChecksOnLoad();   // each load: open questions and Lovers Ledger's numbers are dropped
	void ChecksTick(double a_now);   // game thread: sends the next open question (one at a time)

	// ---- the game's own marriages (native reads) ----
	// The game has this pair as spouses or lovers in its plugins, and in this save no longer: the relationship fell to
	// acquaintance or worse, or the marriage itself is gone from the record.
	// 0 no, 1 they were lovers, 2 they were married.
	int RelationshipEnded(RE::BGSRelationship* a_rel, bool a_romanceNow);
	// The player's spouse by the game's marriage faction. 0 never seen married, 1 married, 2 was married before.
	int PlayerMarriage(RE::Actor* a_npc);
	std::vector<std::uint32_t> PlayerExes();   // bases of the player's former spouses (never with MARAS: it moves the faction itself)

	// ---- the base of a person, remembered while they are not loaded ----
	std::uint32_t PairBase(std::uint32_t a_ref);

	// ---- the bio questions (SkyrimNet's decision model; one answer lasts kDays in-game days) ----
	bool BioChecksOn();   // the setting is on and a decision model answers
	enum class Spouse : std::uint8_t { Unknown, Together, Ended, Unclear };
	Spouse SpouseSays(std::uint32_t a_baseOne, std::uint32_t a_baseTwo);                      // the remembered answer
	void   SpouseAsk(RE::Actor* a_one, std::uint32_t a_otherRef, std::uint32_t a_otherBase, const std::string& a_otherName);   // asked when not known or old
	enum class Baby : std::uint8_t { Unknown, Wants, Fears, Neither };
	Baby BabySays(std::uint32_t a_actor);
	void BabyAsk(RE::Actor* a_actor);

	// ---- Lovers Ledger ----
	bool LedgerPresent();
	struct History
	{
		bool  known = false;   // all numbers have arrived
		int   times = 0;       // scenes together, group scenes included
		float days = -1.0f;    // in-game days since the last one, -1 = not known
	};
	void        LedgerAsk(std::uint32_t a_one, std::uint32_t a_two, const std::string& a_scene);   // "" = outside a scene
	History     LedgerSays(std::uint32_t a_one, std::uint32_t a_two);
	std::string HistoryLine(std::uint32_t a_one, std::uint32_t a_two, bool a_knownPair);   // the card's line, "" = none

	// ---- the cosave ----
	struct CheckState
	{
		struct Pair { std::uint32_t a = 0, b = 0; std::uint8_t says = 0; float day = 0.0f; };   // bases
		struct One { std::uint32_t id = 0; std::uint8_t says = 0; float day = 0.0f; };
		std::vector<Pair> spouses;
		std::vector<One>  babies;
		std::vector<One>  married;   // the player's spouses by base: 1 married, 2 former
		std::vector<Pair> bases;     // a = reference, b = its base
	};
	CheckState ChecksSave();
	void       ChecksLoad(CheckState a_state);
	void       ChecksClear();
}
