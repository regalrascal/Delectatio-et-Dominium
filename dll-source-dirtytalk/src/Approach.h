// DeD Dirty Talk - approaches (spec 8; DT-6a S484, DT-6b S485, the S486 rulings). ASCII only.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace DT
{
	void ApproachTick(double a_now);   // game thread, with the scene poll
	void ApproachOnLoad();
	void ApproachOnSpeech(const std::string& a_type, std::uint32_t a_from, const std::string& a_data);   // any thread
	// S494 (spec 8.8.5): the approach card of an actor in an approach ("" = none; any thread), and the scene card's
	// "how it began" line for the first minutes of the scene the approach started ("" = none; any thread)
	std::string ApproachCard(std::uint32_t a_actor);
	std::string ApproachBegan(std::uint32_t a_actor);
	std::string ApproachResetAll();           // S494h: every approach stops, its effects undone
	int ApproachBakaPolicy();                 // S494g: Baka's player-target setting (0 off, 1 on, 2 ask)
	void ApproachSetBakaPolicy(int a_value);
	std::string ApproachCool(std::uint32_t a_actor);    // D-DT122: the cool-off note of a refusal, for its cooldown ("" = none)
	void ApproachInit();   // S485 (DT-6b): the method events, once at data loaded

	// S485 (DT-6b, spec 8.4): the methods GS Poses and Baka registered (id, shown name), one per id, for the settings.
	struct ApproachMethodRow { std::string id, name, owner; };
	std::vector<ApproachMethodRow> ApproachMethodRows();

	// S486 (D-DT96): an approach the user orders (the panel, the Director). No decision gate, no cooldowns, no cap.
	// a_from == the player: the player approaches (the popups, D-DT98). Returns "" or why it cannot start.
	std::string ApproachStartManual(std::uint32_t a_from, std::uint32_t a_to, const char* a_why);

	// S490: the self-test (SelfTest.cpp) and its hooks here
	bool ApproachTestHold(std::uint32_t a_npc, bool a_on);   // the hold package on / off; false = no package or not an NPC
	bool ApproachTestHeld(std::uint32_t a_npc);              // the NPC runs the hold package now
	void ApproachTestEvent();                                // sends DeD_DT_ApproachStart "selftest"
	bool ApproachTestEventHeard();
	bool ApproachTestMenus();                                // a menu holds the screen (the popup waits)
	bool ApproachTestPopup(const std::string& a_body, const std::vector<std::string>& a_buttons);   // false = no page
	int  ApproachTestPopupAnswer();                          // -9 waiting, -1 Escape, -2 the page failed, else the button

	void        SelfTestStart(std::uint32_t a_npc);   // game thread
	void        SelfTestTick(double a_now);
	bool        SelfTestRunning();
	std::string SelfTestSummary();                    // "" = never run
	struct SelfTestLine { bool pass; std::string name, detail; };
	std::vector<SelfTestLine> SelfTestLines();
}
