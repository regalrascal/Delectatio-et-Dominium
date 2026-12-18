#pragma once
// S519f "My settings" (the user, for a tester's request - "Is it possible to have the settings for dirty talks and approaches
// be preserved across saves?" - "Make sure the settings of all modules can be loaded when this feature is used, not just the
// core settings"): every change on the DeD menu's Settings page, in any module, is also kept in
// Data/SKSE/Plugins/DeD_MySettings.ini (MO2: the overwrite folder), outside the saves. A save that never had them (a new
// game, or an old save) gets them once, a while after it loads, through the same route the Settings page uses, so each
// module (a DLL handler, a script event, or the framework's DeD_MCM) applies them its own way. The framework Settings tab
// has two rows: Apply my settings (now, to this save) and Forget my settings (empties the file).

#include <cstdint>
#include <string>

namespace DeD::MySettings
{
	inline constexpr std::uint32_t kRecordType    = 'MYST';   // one byte: this save has had them
	inline constexpr std::uint32_t kSchemaVersion = 1;

	// From PanelHost::OnPage: a ded_set the page sent (game thread). Button presses and the two rows below are not kept.
	void Record(const std::string& a_module, const std::string& a_key, const std::string& a_valueJson);
	// From PanelHost::OnPage: true when the set was one of the two rows (fw.myset.apply / fw.myset.forget) - handled here.
	bool HandleRow(const std::string& a_module, const std::string& a_key);

	void OnGameLoaded(bool a_newGame);   // kPostLoadGame / kNewGame
	void Revert();
	bool Applied();                      // for the cosave record
	void SetApplied(bool a_applied);
}
