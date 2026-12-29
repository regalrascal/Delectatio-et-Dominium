// DeD Dirty Talk - shared declarations of the module DLL (spec docs/specs/ded-dirty-talk-spec.md). ASCII only.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "Tags.h"

namespace DT
{
	inline constexpr auto kTag = "[DT]";

	// ---- settings (saved in the module's cosave; defaults below) ----
	float Setting(const std::string& a_key);
	void  SetSetting(const std::string& a_key, float a_value);
	void  ResetSettings();
	std::vector<std::pair<std::string, float>> AllSettings();   // the changed ones only: a new default reaches old saves

	// ---- actors ----
	std::string NameOf(std::uint32_t a_formID);   // display name, "?" when unknown
	std::string NameOf(RE::Actor* a_actor);
	bool IsFemale(RE::Actor* a_actor);
	bool IsHumanoid(RE::Actor* a_actor);
	bool IsRelatable(RE::Actor* a_actor);   // S481: a person, or an animal with its own name (a named horse, not "Sabre Cat")
	float DaysPassed();

	// ---- ties: what an actor is to other people, from DeD tags and the game's relationships (6.3 / 6.5) ----
	struct Tie
	{
		std::uint32_t otherRef = 0;    // the other actor's reference (0 = only the base is known)
		std::uint32_t otherBase = 0;   // the other actor's base (TESNPC), the pairing key for overrides
		std::string   otherName;
		Role          role = Role::Friend;
		Source        source = Source::Manual;
		bool          hidden = false;  // a game tie hidden by a DeD tag of the same category (D-DT18)
		std::string   hiddenBy;        // the DeD role that hides it
		std::string   hiddenNote;      // S494m (D-DT143): the panel's reason when not "Hidden by your <role> tag."
		std::string   label;           // S494m: a MARAS status shown instead of the role name ("Fiancee", "Dating partner")
		bool          open = false;    // S494m (D-DT142): MARAS has this pair as an open relationship
		bool          byUser = false;  // S575: a game tie the player hid in the panel (hidden is set too)
	};
	std::vector<Tie> TiesOf(RE::Actor* a_holder);
	// S575: game ties the player hid, by the pair's bases; both directions, saved in the cosave
	struct HiddenPair { std::uint32_t a = 0, b = 0; };
	void HidePair(std::uint32_t a_base, std::uint32_t a_other, bool a_hide);
	std::vector<HiddenPair> HiddenPairs();
	void HiddenLoad(std::vector<HiddenPair> a_pairs);   // also forgets who is in the world
	void WorldForget();                                 // look again who is in the world (panel opened)
	std::uint32_t BaseOf(std::uint32_t a_ref);

	// ---- panel (Panel.cpp) ----
	void InputAuditInit();    // S493: the input audit (log only)
	void InputAuditOnLoad();
	void PanelInit();         // resolve DeDService's UI API
	void PanelAttach();       // set the panel handler (each load; lesson 50)
	void PanelRefresh(std::uint32_t a_actor);   // the Kinks tab shows this actor: send it again (game thread)

	// ---- the relationship bio block (Bio.cpp, spec 6.9, S479) ----
	struct BioPair { std::uint32_t holder = 0, target = 0; Role role = Role::Friend; std::string text; };
	const char* RoleDefaultText(Role a_role);                  // the built-in default (draft text)
	std::string BioRaw(std::uint32_t a_holder, std::uint32_t a_target, Role a_role);    // per-pair text > role text, tokens kept
	std::string BioLine(std::uint32_t a_holder, std::uint32_t a_target, Role a_role);   // names filled in
	bool        BioCustom(std::uint32_t a_holder, std::uint32_t a_target, Role a_role);
	std::string BioSetPair(std::uint32_t a_holder, std::uint32_t a_target, Role a_role, const std::string& a_text);   // "" = default; a notice
	void        BioChanged(std::uint32_t a_holder, std::uint32_t a_target, Role a_role, Role a_back, bool a_removed);   // after a tag add / remove
	void        BioRebuild(std::uint32_t a_actor);
	void        BioRebuildAll(const char* a_why);
	std::vector<BioPair> BioPairs();
	void        BioLoad(std::vector<BioPair> a_pairs);
	void        BioClear();
	void        BioInit();     // kDataLoaded: the decorator
	void        BioOnLoad();   // each load: rebuild

	// ---- dynamic tags (Dynamic.cpp, spec 6.4 / 6.4b, S480) ----
	struct DynState
	{
		struct Count { std::uint32_t a = 0, b = 0; int n = 0; };
		struct Block { std::uint32_t holder = 0, target = 0; Role role = Role::Friend; };
		std::vector<Count> counts;
		std::vector<Block> blocked;
	};
	void     DynRemoved(std::uint32_t a_holder, std::uint32_t a_target, Role a_role);   // the player removed a dynamic tag
	DynState DynSave();
	void     DynLoad(DynState a_state);
	void     DynClear();
	int      DynCount(std::uint32_t a_a, std::uint32_t a_b);   // non-aggressive scenes together

	// ---- DT-0 scene / speech log kept for the OStim test (Probe.cpp) ----
	void ProbeInit();
	void ProbeOnLoad(const char* a_why);
	bool InSceneFaction(std::uint32_t a_actor, bool& a_sexlab);   // S534: SexLab's / OStim's own scene faction on the actor, read now
	double ProbeNow();   // seconds on a steady clock; any thread
}
