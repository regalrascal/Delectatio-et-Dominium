#include "../src/HookSlots.h"

using namespace DeDDowned::Hooks;

// CommonLibVR's Actor.cpp RelocateVirtual pairs: SE/AE first, VR second.
constexpr auto flat = Select(false);
constexpr auto vr = Select(true);
static_assert(flat.healthDamage == 0x104 && vr.healthDamage == 0x106);
static_assert(flat.combatUpdate == 0xE4 && vr.combatUpdate == 0xE6);
static_assert(flat.playerUpdate == 0xAD && vr.playerUpdate == 0xAF);
static_assert(flat.clampDamage == 0x127 && vr.clampDamage == 0x129);
static_assert(flat.drinkPotion == 0x10F && vr.drinkPotion == 0x111);
static_assert(flat.activate == 0x37 && vr.activate == 0x37);
static_assert(SupportedVR(1, 4, 15, 0));
static_assert(!SupportedVR(1, 4, 14, 0));
static_assert(!SupportedVR(1, 4, 15, 1));
static_assert(!SupportedVR(1, 5, 97, 0));
static_assert(!SupportedVR(1, 6, 1170, 0));

int main() {}
