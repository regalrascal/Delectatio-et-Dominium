#pragma once
// ModuleBridge -- S457 (module separation L4). The motherboard serves Papyrus-only modules itself: a module whose
// descriptor names a "panelScript" (a script of Global functions) gets its panel section and its own views served by
// DeDService, with no other DLL in between. Requests / actions / settings / closes go to <panelScript>.PanelMsg, picks
// from the module's own views to <panelScript>.ViewPick(view, payload), a view left without a pick to
// <panelScript>.ViewClosed(view), and with "panelOnLoad": true every game load calls <panelScript>.OnGameLoaded().
// Edits of tattoo descriptions ("desc|section|name") and module texts ("text|key", "textreset|key",
// "textresetall|prefix") are saved here in C++ first (the S326 / S367 rule), so DeDService is the one writer of those
// files. Another DLL's handler for a bridged module is refused (PanelHost / UIHost). Holds no module logic. ASCII only.

#include <string>

namespace RE::BSScript { class IVirtualMachine; }

namespace DeD
{
	namespace ModuleBridge
	{
		// kDataLoaded, after ModuleRegistry::Load and UIHost::Init.
		void Init();
		// kPostLoadGame / kNewGame.
		void OnGameLoaded();
		// True when the module's descriptor names a panelScript and the module is installed.
		bool Serves(const std::string& a_module);
	}

	// SlaveTatsNative.cpp (S457 L4): the SlaveTats natives on the DeDService script.
	void RegisterSlaveTatsNatives(RE::BSScript::IVirtualMachine* a_vm);
}

// SlaveTatsNative.cpp: the C++ writers the bridge calls.
bool SlaveTatsSetCustomDescription(const std::string& a_section, const std::string& a_name, const std::string& a_text);
bool ModuleTextSet(const std::string& a_module, const std::string& a_key, const std::string& a_text);
bool ModuleTextResetPrefix(const std::string& a_module, const std::string& a_prefix);
