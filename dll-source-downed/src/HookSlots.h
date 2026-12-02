#pragma once

#include <cstddef>

namespace DeDDowned::Hooks
{
	struct Slots
	{
		std::size_t healthDamage, combatUpdate, playerUpdate, activate, clampDamage, drinkPotion;
	};

	// Actor.cpp in CommonLibVR explicitly maps each SE/AE slot to its VR counterpart.
	// TESNPC::Activate is before the VR-only additions and retains its index.
	constexpr Slots Select(bool vr)
	{
		return vr ? Slots{ 0x106, 0xE6, 0xAF, 0x37, 0x129, 0x111 } :
		            Slots{ 0x104, 0xE4, 0xAD, 0x37, 0x127, 0x10F };
	}

	constexpr bool SupportedVR(unsigned major, unsigned minor, unsigned patch, unsigned build)
	{
		return major == 1 && minor == 4 && patch == 15 && build == 0;
	}
}
