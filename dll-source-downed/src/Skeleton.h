#pragma once
// S458 (Misc Dev, user: "If it's clear that animations will work with the creatures, you can create special rules inside DeD on
// how to classify them. However, if you're unsure, don't do it."): who counts as a person. One copy per DLL (DeDService,
// DeDDowned), kept identical.
//  - a race on the game's own human or beast skeleton is a person, whatever its keywords (Miraak, Magink's humanoid Draugr,
//    Vigilant's bosses carry no ActorTypeNPC; a name like "Draugr" does not make them creatures)
//  - a race on the vanilla giant skeleton is a creature (Inigo's IniGiantRace carries ActorTypeNPC)
//  - anything else: the ActorTypeNPC keyword decides, as before
#include <cctype>
#include <cstring>

namespace DeD
{
	// case-insensitive, '/' == '\\'
	inline bool SkelPathIs(const char* a_path, const char* a_want, bool a_prefix = false)
	{
		if (!a_path) return false;
		std::size_t i = 0;
		for (; a_want[i]; ++i) {
			char c = a_path[i];
			if (!c) return false;
			char w = a_want[i];
			if (c == '/') c = '\\';
			if (std::tolower(static_cast<unsigned char>(c)) != std::tolower(static_cast<unsigned char>(w))) return false;
		}
		return a_prefix || a_path[i] == '\0';
	}

	// 1 = a person by skeleton, 0 = a creature by skeleton, -1 = the skeleton does not decide
	inline int SkeletonClass(RE::Actor* a_actor)
	{
		auto* race = a_actor ? a_actor->GetRace() : nullptr;
		if (!race) return -1;
		for (auto& m : race->skeletonModels) {
			const char* p = m.GetModel();
			if (!p || !*p) continue;
			if (SkelPathIs(p, "meshes\\", true)) p += 7;
			if (SkelPathIs(p, "actors\\character\\character assets\\skeleton.nif") ||
				SkelPathIs(p, "actors\\character\\character assets\\skeletonbeast.nif") ||
				SkelPathIs(p, "actors\\character\\character assets female\\skeleton_female.nif") ||
				SkelPathIs(p, "actors\\character\\character assets female\\skeletonbeast_female.nif"))
				return 1;
			// S536: any skeleton in the game's character folders (LoreRim's Racial Body Morphs gives each race its own in
			// "character assets\Body by Race"). Without this a bandit called "Axe-Bearer" was a bear by name.
			if (SkelPathIs(p, "actors\\character\\character assets\\", true) || SkelPathIs(p, "actors\\character\\character assets female\\", true)) return 1;
			if (SkelPathIs(p, "actors\\giant\\", true)) return 0;
		}
		return -1;
	}

	inline bool IsPerson(RE::Actor* a_actor)
	{
		if (!a_actor) return false;
		const int k = SkeletonClass(a_actor);
		if (k >= 0) return k == 1;
		return a_actor->HasKeywordString("ActorTypeNPC");
	}
}
