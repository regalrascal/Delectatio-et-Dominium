#pragma once
// S451: DeD Defeat "who with whom" - the pairing table, shared by DeDDowned.dll (the encounter and the companion spoils)
// and DeDService.dll (DefeatPairAllowed / DefeatLaneOpen and the get_ded_pair_* decorators for Baka's downed actions).
// Header only, no game types: callers pass the doer's and the receiver's sex (0 male, 1 female).
//
// Settings (DeDDowned's store, layout B): "pair.all" = a pairing index 0..10 (0 Anyone); each lane "pair.<lane>" =
// 0 "As above" (follow pair.all) or 1..11 = pairing index + 1. Robbery, threaten and execute default to 1 (Anyone).
#include <cstdint>
#include <cstring>

namespace DeDPairing
{
	// bits: 1 man on woman, 2 man on man, 4 woman on woman, 8 woman on man (doer on receiver)
	constexpr std::uint8_t kMask[] = {
		15,   // 0  Anyone
		5,    // 1  Women as targets      (M->F, F->F)
		10,   // 2  Men as targets        (M->M, F->M)
		3,    // 3  Men as the doers      (M->F, M->M)
		12,   // 4  Women as the doers    (F->F, F->M)
		1,    // 5  Men on women
		8,    // 6  Women on men
		9,    // 7  Opposite sex
		6,    // 8  Same sex
		2,    // 9  Men on men
		4,    // 10 Women on women
	};
	constexpr int kCount = sizeof(kMask) / sizeof(kMask[0]);

	// the lanes, as their setting key suffix; "leave" / "help_up" and the helping actions have none
	constexpr const char* kLanes[] = { "sex", "harass", "strip", "tattoo", "makeup", "tie", "trade", "execute", "threaten", "rob" };

	inline bool IsLane(const char* a_lane)
	{
		if (!a_lane) return false;
		for (const char* l : kLanes)
			if (!std::strcmp(l, a_lane)) return true;
		return false;
	}

	// an outcome / spoils key -> its lane (nullptr = never filtered)
	inline const char* LaneOf(const char* a_key)
	{
		if (!a_key) return nullptr;
		if (!std::strcmp(a_key, "sell") || !std::strcmp(a_key, "enslave")) return "trade";
		return IsLane(a_key) ? a_key : nullptr;
	}

	inline int Clamp(float a_v, int a_lo, int a_hi)
	{
		const int v = static_cast<int>(a_v + 0.5f);
		return v < a_lo ? a_lo : v > a_hi ? a_hi : v;
	}

	// the pairing index in force for a lane, from the two stored values
	inline int Effective(float a_all, float a_lane)
	{
		const int lane = Clamp(a_lane, 0, kCount);
		return lane == 0 ? Clamp(a_all, 0, kCount - 1) : lane - 1;
	}

	inline std::uint8_t Bit(int a_doerSex, int a_receiverSex)
	{
		const bool df = a_doerSex == 1, rf = a_receiverSex == 1;
		return !df ? (rf ? 1 : 2) : (rf ? 4 : 8);
	}

	inline bool Allowed(int a_index, int a_doerSex, int a_receiverSex)
	{
		return (kMask[a_index < 0 || a_index >= kCount ? 0 : a_index] & Bit(a_doerSex, a_receiverSex)) != 0;
	}

	// a lane's stored default (DeDDowned's settings rows use the same)
	inline float LaneDefault(const char* a_lane)
	{
		return a_lane && (!std::strcmp(a_lane, "rob") || !std::strcmp(a_lane, "threaten") || !std::strcmp(a_lane, "execute")) ? 1.0f : 0.0f;
	}

	// a doer of this sex may do the lane to someone (either sex)
	inline bool AnyReceiver(int a_index, int a_doerSex) { return Allowed(a_index, a_doerSex, 0) || Allowed(a_index, a_doerSex, 1); }

	inline const char* Name(int a_index)
	{
		static const char* const n[] = { "Anyone", "Women as targets", "Men as targets", "Men as the doers", "Women as the doers",
			"Men on women", "Women on men", "Opposite sex", "Same sex", "Men on men", "Women on women" };
		return n[a_index < 0 || a_index >= kCount ? 0 : a_index];
	}
}
