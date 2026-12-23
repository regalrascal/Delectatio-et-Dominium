#pragma once
// Struggle -- the button mash (S453). A native struggle game for the player: alternate LT / RT on a gamepad, the
// two triggers on VR controllers, or A / D on the keyboard. The game, its rules and the Shattered Chains HUD
// (Magelight view baka.struggle) come from StruggleLab 0.4.1 by its author, used and adapted with their permission
// (Docs: LICENSE-STRUGGLELAB.txt). Baka's struggles pick it (DeDService.MashStart) instead of the flash game when the
// player chose it, or on Auto while a gamepad / VR controller is the input in use (MashPreferred).
// Threads: Start / Poll / Cancel come from Papyrus; the game runs on the main thread from the input sink's per-frame
// call (OnFrame). Everything shared sits behind one mutex. ASCII only.

#include <cstdint>

namespace RE
{
	class InputEvent;
}

namespace DeD::Struggle
{
	// S530: a_basePresses below 0 = Lazy Escape: one button, one press for each break in the chain.
	// Papyrus. A token > 0 = queued (the game starts on the next frame); <= 0 = not started: -1 the HUD is not there
	// (no Magelight, Baka's module or its page missing), -2 a game is already running, -3 not in a game.
	std::int32_t Start(std::int32_t a_basePresses, float a_seconds, std::int32_t a_levelDelta, float a_strength);
	// 0 running (or queued), 1 the player won, 2 time ran out, 3 cancelled; -4 an unknown token. A finished result is
	// handed out once.
	std::int32_t Poll(std::int32_t a_token);
	void         Cancel(std::int32_t a_token);
	// True while the last input came from a gamepad or a VR controller (on VR always, until a keyboard key is used).
	bool         PadPreferred();
	bool         Available();

	// main thread, every frame (ServiceDriveSink)
	void OnFrame(RE::InputEvent* const* a_events);
	// SKSE messaging
	void OnPreLoad();
	void OnGameLoaded();
}
