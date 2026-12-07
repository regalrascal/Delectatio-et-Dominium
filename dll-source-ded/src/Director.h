#pragma once
// S457 Director Mode (spec docs/specs/ded-director-mode-spec.md; rulings D1-D6). The player picks an action, who does it
// (the subject), who it is done to (the target) and, optionally, why (the intention). The intention becomes the
// subject's SkyrimNet thought (SkyrimNetApi.GenerateNPCThought); the action runs through SkyrimNet's action lane
// (Lane A: SkyrimNetApi.ExecuteAction) or, when a name is ambiguous nearby or SkyrimNet refuses, straight through the
// action's executor (Lane B). The Framework owns the engine; each module's descriptor lists its directable actions in
// a "director" block (rule 16: the Framework names no module or action). ASCII only.

#include <nlohmann/json.hpp>
#include <string>

namespace DeD::Director
{
	// The panel's opening context block: {"on": the Director button shows}.
	nlohmann::json CtxBlock();

	// The page's "ded_director" messages: {"op":"open"} (catalog + people + presets), {"op":"fire", ...}.
	void OnPage(const std::string& a_payload);

	// Every game load: forget in-flight fires and re-read the Director settings.
	void OnGameLoaded();

	// S467 (S466 D1 / D3): the modules' action gates. Directed: a direction of a_subject executed in the last 3 s (its own
	// executor is running). Holds: a_a or a_b has been in a direction in the last 15 s (S467b) and this is not the directed pair
	// (a_b null = a solo action, always held).
	bool Directed(RE::Actor* a_subject);
	bool Holds(RE::Actor* a_a, RE::Actor* a_b);

	// The spec's section 8 test fire (console: cgf "DeDService.DirectorTest" ...). a_mode: 0 Lane A by name,
	// 1 Lane A by SkyrimNet UUID, 2 Lane A by FormID hex, 3 Lane B (the executor).
	bool Test(const std::string& a_action, RE::Actor* a_subject, RE::Actor* a_target, int a_mode);
}
