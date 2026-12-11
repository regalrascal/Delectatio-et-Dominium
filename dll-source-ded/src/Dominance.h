#pragma once
// Dominance -- who feels stronger than whom (docs/specs/ded-dominance-spec.md v0.2; S478). DeDService is the
// motherboard: any module may read the score, none has to supply it. Traits arrive by mod event (DeD_DomTrait, sent by
// Dirty Talk, which syncs SeverActions' dominant / submissive), settings are pushed by DeD_MCM (DomSetting). Rank tiers
// come from SKSE/Plugins/DeD/dominance_ranks.json (faction editor IDs; needs po3 Tweaks "Load EditorIDs", which LoreRim
// has). Nothing is saved: traits are pushed again on each load. ASCII only.

#include <cstdint>
#include <string>

namespace DeD::Dominance
{
	struct Breakdown
	{
		float trait = 0, rank = 0, level = 0, combat = 0, gender = 0, extra = 0, total = 0;
		int   traitKind = 0;   // 1 dominant, -1 submissive, 0 none
		std::string rankName;  // the tier that applied
	};

	void Init(void* a_skyrimNet, int a_snVersion);     // kDataLoaded: the rank list, the trait sink, the decorator
	void OnPreLoad();                                  // traits are pushed again by Dirty Talk after the load

	bool      On();
	void      SetSetting(const std::string& a_key, float a_value);
	void      SetTrait(std::uint32_t a_actor, int a_kind);
	Breakdown Score(RE::Actor* a_actor);
	float     Edge(RE::Actor* a_a, RE::Actor* a_b);          // Score(a) - Score(b) plus the pair-only terms
	std::string Word(RE::Actor* a_a, RE::Actor* a_b);        // "feels far above B" ... "is cowed by B" ("" when off)
	bool      FeelsStronger(RE::Actor* a_a, RE::Actor* a_b);
	std::string Describe(RE::Actor* a_actor);               // the panel's debug breakdown
}
