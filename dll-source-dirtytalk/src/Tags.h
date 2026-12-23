// DeD Dirty Talk - relationship tags (spec docs/specs/ded-dirty-talk-spec.md section 6). ASCII only.
// A tag is directed: holder -> target, role = what the holder is to the target ("Lucan: Father -> Camilla").
// Adding a tag adds its counterpart on the target, gendered by the target's sex (6.2). DeD stores only its own tags
// (manual now, dynamic "auto" ones from DT-4); the game's relationships are read live (Sources) and a DeD tag hides the
// game's tags of the same category for that pair (6.3, D-DT18).
#pragma once

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace DT
{
	enum class Role : std::uint8_t
	{
		Friend, Ally, Lover, Enemy, Nemesis, ArchNemesis, Rapist, Leader, GreatLeader, Disciple, DevotedDisciple,
		Father, Mother, Son, Daughter, Brother, Sister, Uncle, Aunt, Nephew, Niece,
		StepFather, StepMother, StepSon, StepDaughter, Cousin, Grandfather, Grandmother, Grandson, Granddaughter,
		Husband, Wife,
		VictimOf,   // "Rape victim", the counterpart of Rapist (S481, the user: listed and offered; was hidden, D-DT16)
		ExHusband, ExWife, ExLover,   // S540 (the user): used to be together; no partners
		Count
	};
	enum class Category : std::uint8_t { Family, Romance, Standing, Rank, Violation };
	enum class Source : std::uint8_t { Manual = 0, Auto = 1, Game = 2, Maras = 3, Bio = 4 };   // S540: Bio = the bio says a game couple ended, never stored
	//   // S494m (D-DT141): Maras = read live from MARAS, never stored

	const char* RoleName(Role a_role);          // "Father", "Step-mother", ... (draft text, register Entry 92)
	const char* RoleKey(Role a_role);           // stable ASCII key for the cosave log and panel ids ("father")
	std::optional<Role> RoleFromKey(const std::string& a_key);
	std::optional<Role> RoleFromLabel(std::string a_label);   // a game association label ("Mother", "Granddaughter")
	Category CategoryOf(Role a_role);
	const char* CategoryName(Category a_cat);
	inline bool IsEx(Role a_role) { return a_role == Role::ExHusband || a_role == Role::ExWife || a_role == Role::ExLover; }          // S540
	inline bool IsPartner(Role a_role) { return a_role == Role::Lover || a_role == Role::Husband || a_role == Role::Wife; }   // S540: together now
	bool IsOffered(Role a_role);                // every role (S481)
	// The counterpart the target receives; a_targetFemale picks the gendered form.
	Role Counterpart(Role a_role, bool a_targetFemale);

	struct Tag
	{
		std::uint32_t holder = 0;
		std::uint32_t target = 0;
		Role          role = Role::Friend;
		Source        source = Source::Manual;
		float         day = 0.0f;   // game days passed when written
	};

	// The module's own tags (manual + auto). Main-thread writers; the lock lets later readers (decorator snapshots)
	// copy safely.
	class Store
	{
	public:
		static Store& Get();

		std::vector<Tag> All() const;
		std::vector<Tag> Held(std::uint32_t a_holder) const;                       // tags the actor holds
		std::vector<Tag> Between(std::uint32_t a_holder, std::uint32_t a_target) const;
		bool Has(std::uint32_t a_holder, std::uint32_t a_target, Role a_role) const;
		// Adds holder -> target and the counterpart target -> holder. Returns false when the tag already existed.
		bool Add(std::uint32_t a_holder, std::uint32_t a_target, Role a_role, bool a_targetFemale, Source a_source, float a_day);
		// Removes holder -> target (role) and its counterpart. Returns the number of tags removed.
		int Remove(std::uint32_t a_holder, std::uint32_t a_target, Role a_role);
		void Clear();
		void Load(std::vector<Tag> a_tags);

	private:
		mutable std::mutex m_lock;
		std::vector<Tag>   m_tags;
	};
}
