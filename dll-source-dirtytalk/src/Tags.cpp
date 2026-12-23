// DeD Dirty Talk - relationship tags: names, categories, counterparts and the store (spec section 6). ASCII only.
#include "PCH.h"
#include "Tags.h"

#include <algorithm>
#include <cctype>

namespace DT
{
	namespace
	{
		struct RoleDef
		{
			Role        role;
			const char* key;
			const char* name;   // draft text (register Entry 92)
			Category    cat;
		};
		constexpr RoleDef kRoles[] = {
			{ Role::Friend, "friend", "Friend", Category::Standing },
			{ Role::Ally, "ally", "Ally", Category::Standing },
			{ Role::Lover, "lover", "Lover", Category::Romance },
			{ Role::Enemy, "enemy", "Enemy", Category::Standing },
			{ Role::Nemesis, "nemesis", "Nemesis", Category::Standing },
			{ Role::ArchNemesis, "archnemesis", "Arch-nemesis", Category::Standing },
			{ Role::Rapist, "rapist", "Rapist", Category::Violation },
			{ Role::Leader, "leader", "Leader", Category::Rank },
			{ Role::GreatLeader, "greatleader", "Great-leader", Category::Rank },
			{ Role::Disciple, "disciple", "Disciple", Category::Rank },
			{ Role::DevotedDisciple, "devoteddisciple", "Devoted disciple", Category::Rank },
			{ Role::Father, "father", "Father", Category::Family },
			{ Role::Mother, "mother", "Mother", Category::Family },
			{ Role::Son, "son", "Son", Category::Family },
			{ Role::Daughter, "daughter", "Daughter", Category::Family },
			{ Role::Brother, "brother", "Brother", Category::Family },
			{ Role::Sister, "sister", "Sister", Category::Family },
			{ Role::Uncle, "uncle", "Uncle", Category::Family },
			{ Role::Aunt, "aunt", "Aunt", Category::Family },
			{ Role::Nephew, "nephew", "Nephew", Category::Family },
			{ Role::Niece, "niece", "Niece", Category::Family },
			{ Role::StepFather, "stepfather", "Step-father", Category::Family },
			{ Role::StepMother, "stepmother", "Step-mother", Category::Family },
			{ Role::StepSon, "stepson", "Step-son", Category::Family },
			{ Role::StepDaughter, "stepdaughter", "Step-daughter", Category::Family },
			{ Role::Cousin, "cousin", "Cousin", Category::Family },
			{ Role::Grandfather, "grandfather", "Grandfather", Category::Family },
			{ Role::Grandmother, "grandmother", "Grandmother", Category::Family },
			{ Role::Grandson, "grandson", "Grandson", Category::Family },
			{ Role::Granddaughter, "granddaughter", "Granddaughter", Category::Family },
			{ Role::Husband, "husband", "Husband", Category::Romance },
			{ Role::Wife, "wife", "Wife", Category::Romance },
			{ Role::VictimOf, "victimof", "Rape victim", Category::Violation },   // S481 (the user): a listed tag, Rapist's counterpart
			{ Role::ExHusband, "exhusband", "Ex-husband", Category::Romance },   // S540 (the user)
			{ Role::ExWife, "exwife", "Ex-wife", Category::Romance },
			{ Role::ExLover, "exlover", "Ex-lover", Category::Romance },
		};
		static_assert(std::size(kRoles) == static_cast<std::size_t>(Role::Count));

		const RoleDef& Def(Role a_role)
		{
			const auto i = static_cast<std::size_t>(a_role);
			return i < std::size(kRoles) ? kRoles[i] : kRoles[0];
		}

		std::string Lower(std::string a_text)
		{
			std::string out;
			for (char c : a_text) {
				if (std::isalpha(static_cast<unsigned char>(c))) out += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			}
			return out;
		}
	}

	const char* RoleName(Role a_role) { return Def(a_role).name; }
	const char* RoleKey(Role a_role) { return Def(a_role).key; }
	Category CategoryOf(Role a_role) { return Def(a_role).cat; }
	bool IsOffered(Role a_role) { return a_role < Role::Count; }   // S481: Rape victim is offered too

	const char* CategoryName(Category a_cat)
	{
		switch (a_cat) {
		case Category::Family: return "Family";
		case Category::Romance: return "Romance";
		case Category::Standing: return "Standing";
		case Category::Rank: return "Rank";
		case Category::Violation: return "Violation";
		}
		return "?";
	}

	std::optional<Role> RoleFromKey(const std::string& a_key)
	{
		for (const auto& d : kRoles)
			if (a_key == d.key) return d.role;
		return std::nullopt;
	}

	// Game association labels are free text in the plugin (Skyrim.esm: "Father" / "Mother" ...). Letters only,
	// case-folded, so "Step-mother" and "stepmother" both match.
	std::optional<Role> RoleFromLabel(std::string a_label)
	{
		const auto l = Lower(std::move(a_label));
		if (l.empty()) return std::nullopt;
		for (const auto& d : kRoles)
			if (d.role != Role::VictimOf && l == Lower(d.name)) return d.role;
		if (l == "spouse") return std::nullopt;   // ungendered: the caller genders it
		return std::nullopt;
	}

	Role Counterpart(Role a_role, bool a_f)
	{
		switch (a_role) {
		case Role::Friend: case Role::Ally: case Role::Lover: case Role::Enemy: case Role::Nemesis: case Role::ArchNemesis:
		case Role::Cousin: case Role::ExLover:
			return a_role;
		case Role::Brother: case Role::Sister: return a_f ? Role::Sister : Role::Brother;
		case Role::Husband: case Role::Wife: return a_f ? Role::Wife : Role::Husband;
		case Role::ExHusband: case Role::ExWife: return a_f ? Role::ExWife : Role::ExHusband;   // S540
		case Role::Father: case Role::Mother: return a_f ? Role::Daughter : Role::Son;
		case Role::Son: case Role::Daughter: return a_f ? Role::Mother : Role::Father;
		case Role::Uncle: case Role::Aunt: return a_f ? Role::Niece : Role::Nephew;
		case Role::Nephew: case Role::Niece: return a_f ? Role::Aunt : Role::Uncle;
		case Role::StepFather: case Role::StepMother: return a_f ? Role::StepDaughter : Role::StepSon;
		case Role::StepSon: case Role::StepDaughter: return a_f ? Role::StepMother : Role::StepFather;
		case Role::Grandfather: case Role::Grandmother: return a_f ? Role::Granddaughter : Role::Grandson;
		case Role::Grandson: case Role::Granddaughter: return a_f ? Role::Grandmother : Role::Grandfather;
		case Role::Leader: return Role::Disciple;
		case Role::Disciple: return Role::Leader;
		case Role::GreatLeader: return Role::DevotedDisciple;
		case Role::DevotedDisciple: return Role::GreatLeader;
		case Role::Rapist: return Role::VictimOf;
		case Role::VictimOf: return Role::Rapist;
		default: return a_role;
		}
	}

	Store& Store::Get()
	{
		static Store s;
		return s;
	}

	std::vector<Tag> Store::All() const
	{
		std::lock_guard lk(m_lock);
		return m_tags;
	}

	std::vector<Tag> Store::Held(std::uint32_t a_holder) const
	{
		std::lock_guard lk(m_lock);
		std::vector<Tag> out;
		for (const auto& t : m_tags)
			if (t.holder == a_holder) out.push_back(t);
		return out;
	}

	std::vector<Tag> Store::Between(std::uint32_t a_holder, std::uint32_t a_target) const
	{
		std::lock_guard lk(m_lock);
		std::vector<Tag> out;
		for (const auto& t : m_tags)
			if (t.holder == a_holder && t.target == a_target) out.push_back(t);
		return out;
	}

	bool Store::Has(std::uint32_t a_holder, std::uint32_t a_target, Role a_role) const
	{
		std::lock_guard lk(m_lock);
		return std::any_of(m_tags.begin(), m_tags.end(),
			[&](const Tag& t) { return t.holder == a_holder && t.target == a_target && t.role == a_role; });
	}

	bool Store::Add(std::uint32_t a_holder, std::uint32_t a_target, Role a_role, bool a_targetFemale, Source a_source, float a_day)
	{
		if (!a_holder || !a_target || a_holder == a_target || a_role >= Role::Count) return false;
		std::lock_guard lk(m_lock);
		auto has = [&](std::uint32_t h, std::uint32_t t, Role r) {
			return std::any_of(m_tags.begin(), m_tags.end(), [&](const Tag& x) { return x.holder == h && x.target == t && x.role == r; });
		};
		bool added = false;
		if (!has(a_holder, a_target, a_role)) {
			m_tags.push_back({ a_holder, a_target, a_role, a_source, a_day });
			added = true;
		}
		const Role back = Counterpart(a_role, a_targetFemale);
		if (!has(a_target, a_holder, back)) m_tags.push_back({ a_target, a_holder, back, a_source, a_day });
		return added;
	}

	int Store::Remove(std::uint32_t a_holder, std::uint32_t a_target, Role a_role)
	{
		std::lock_guard lk(m_lock);
		const Role backM = Counterpart(a_role, false);
		const Role backF = Counterpart(a_role, true);
		const auto before = m_tags.size();
		std::erase_if(m_tags, [&](const Tag& t) {
			return (t.holder == a_holder && t.target == a_target && t.role == a_role) ||
			       (t.holder == a_target && t.target == a_holder && (t.role == backM || t.role == backF));
		});
		return static_cast<int>(before - m_tags.size());
	}

	void Store::Clear()
	{
		std::lock_guard lk(m_lock);
		m_tags.clear();
	}

	void Store::Load(std::vector<Tag> a_tags)
	{
		std::lock_guard lk(m_lock);
		m_tags = std::move(a_tags);
	}
}
