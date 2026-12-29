// ModuleBridge -- S457 (module separation L4). See ModuleBridge.h. ASCII only.
#include "ModuleBridge.h"

#include "ModuleRegistry.h"
#include "PanelHost.h"
#include "UIHost.h"
#include "VmGuard.h"   // S574

#include <nlohmann/json.hpp>

namespace DeD::ModuleBridge
{
	namespace
	{
		// First "key":"value" string of a flat-enough message (data sorts first in our own JSON).
		std::string Str(const std::string& j, const char* key)
		{
			const std::string pat = std::string("\"") + key + "\":\"";
			const auto at = j.find(pat);
			if (at == std::string::npos) return {};
			std::string out;
			for (std::size_t i = at + pat.size(); i < j.size(); ++i) {
				const char c = j[i];
				if (c == '\\' && i + 1 < j.size()) { out += j[++i]; continue; }
				if (c == '"') break;
				out += c;
			}
			return out;
		}

		// The raw JSON text of "key": a quoted string (quotes kept), or a bare token up to , } ].
		std::string Raw(const std::string& j, const char* key)
		{
			const std::string pat = std::string("\"") + key + "\":";
			const auto at = j.find(pat);
			if (at == std::string::npos) return {};
			std::size_t i = at + pat.size();
			if (i < j.size() && j[i] == '"') {
				std::size_t k = i + 1;
				for (; k < j.size(); ++k) {
					if (j[k] == '\\') { ++k; continue; }
					if (j[k] == '"') break;
				}
				return j.substr(i, k - i + 1);
			}
			std::size_t k = i;
			while (k < j.size() && j[k] != ',' && j[k] != '}' && j[k] != ']') ++k;
			return j.substr(i, k - i);
		}

		std::string ScriptOf(const std::string& a_module)
		{
			if (!ModuleRegistry::GetSingleton().IsInstalled(a_module)) return {};
			const auto* spec = ModuleRegistry::GetSingleton().FindUnsafe(a_module);
			return spec ? spec->panelScript : std::string{};
		}

		void CallStatic(const std::string& a_script, const char* a_fn, RE::BSScript::IFunctionArguments* a_args)
		{
			auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
			if (!vm) {
				delete a_args;
				SKSE::log::error("[DeDService][BRIDGE] {}.{}: VM unavailable.", a_script, a_fn);
				return;
			}
			if (DeDVm::StaticMissing(a_script.c_str(), a_fn)) {   // S574
				delete a_args;
				return;
			}
			RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
			vm->DispatchStaticCall(RE::BSFixedString(a_script.c_str()), RE::BSFixedString(a_fn), a_args, cb);
			delete a_args;
		}

		std::string DataText(const std::string& a_json)
		{
			const auto parsed = nlohmann::json::parse(a_json, nullptr, false);
			if (parsed.is_discarded() || !parsed.contains("data") || !parsed["data"].is_object()) return {};
			return parsed["data"].value("text", std::string{});
		}

		// Game thread (PanelHost::Dispatch).
		void OnPanel(const char* a_module, const char* a_kind, const char* a_json, std::uint32_t a_target, void*)
		{
			const std::string module = a_module ? a_module : "";
			const std::string script = ScriptOf(module);
			if (script.empty()) {
				SKSE::log::warn("[DeDService][BRIDGE] panel message for '{}' dropped -- no panelScript (S457 L4).", module);
				return;
			}
			const std::string k = a_kind ? a_kind : "";
			const std::string j = a_json ? a_json : "";
			std::string section = Str(j, "section");
			if (section.empty()) section = "main";
			const auto tab   = Str(j, "tab");
			const auto pick  = Str(j, "pick");
			const auto key   = Str(j, "key");
			const auto value = k == "set" ? Raw(j, "value") : std::string{};
			if (k == "act") {
				// S326: "desc|<section>|<name>" + data.text = a tattoo description edit (the SlaveTats section).
				if (module == "slavetats" && pick.rfind("desc|", 0) == 0) {
					const auto a = pick.find('|', 5);
					if (a != std::string::npos) SlaveTatsSetCustomDescription(pick.substr(5, a - 5), pick.substr(a + 1), DataText(j));
				}
				// S367: editable module texts for every bridged module.
				if (pick.rfind("text|", 0) == 0) {
					ModuleTextSet(module, pick.substr(5), DataText(j));
				} else if (pick.rfind("textreset|", 0) == 0) {
					ModuleTextSet(module, pick.substr(10), std::string{});
				} else if (pick.rfind("textresetall|", 0) == 0) {
					ModuleTextResetPrefix(module, pick.substr(13));
				}
			}
			auto* target = a_target ? RE::TESForm::LookupByID<RE::Actor>(a_target) : nullptr;
			SKSE::log::info("[DeDService][BRIDGE] {} {} section={} tab={} pick={} key={} target 0x{:08X} -> {}.PanelMsg (S457 L4).",
				module, k, section, tab, pick, key, a_target, script);
			CallStatic(script, "PanelMsg", RE::MakeFunctionArguments(RE::BSFixedString(k.c_str()), RE::BSFixedString(section.c_str()),
				RE::BSFixedString(tab.c_str()), RE::BSFixedString(pick.c_str()), RE::BSFixedString(key.c_str()),
				RE::BSFixedString(value.c_str()), static_cast<RE::Actor*>(target)));
		}

		// Game thread (UIHost). A pick from one of the module's own views: the view closes, then the script hears it.
		void OnPick(const char* a_module, const char* a_view, const char*, const char* a_payload, void*)
		{
			const std::string module  = a_module ? a_module : "";
			const std::string view    = a_view ? a_view : "";
			const std::string payload = a_payload ? a_payload : "";
			const std::string script  = ScriptOf(module);
			SKSE::log::info("[DeDService][BRIDGE] pick from {}.{}: '{}' -> {}.ViewPick (S457 L4).", module, view, payload, script);
			SKSE::GetTaskInterface()->AddTask([module, view]() { UIHost::GetSingleton().CloseView(module.c_str(), view.c_str()); });
			if (script.empty()) return;
			CallStatic(script, "ViewPick", RE::MakeFunctionArguments(RE::BSFixedString(view.c_str()), RE::BSFixedString(payload.c_str())));
		}

		void OnViewClosed(const char* a_module, const char* a_view, DeDUI::CloseReason a_reason, void*)
		{
			const std::string module = a_module ? a_module : "";
			const std::string view   = a_view ? a_view : "";
			const std::string script = ScriptOf(module);
			SKSE::log::info("[DeDService][BRIDGE] {}.{} closed without a pick (reason {}) -> {}.ViewClosed (S457 L4).", module, view,
				static_cast<int>(a_reason), script);
			if (script.empty()) return;
			CallStatic(script, "ViewClosed", RE::MakeFunctionArguments(RE::BSFixedString(view.c_str())));
		}
	}

	bool Serves(const std::string& a_module)
	{
		return !ScriptOf(a_module).empty();
	}

	void Init()
	{
		int panels = 0, views = 0;
		for (const auto& m : ModuleRegistry::GetSingleton().Modules()) {
			if (m.panelScript.empty()) continue;
			if (m.hasPanel && PanelHost::GetSingleton().SetHandlerOwn(m.id.c_str(), &OnPanel, nullptr)) ++panels;
			if (!m.views.empty() && UIHost::GetSingleton().SetHandlerOwn(m.id.c_str(), &OnPick, &OnViewClosed, nullptr)) ++views;
			SKSE::log::info("[DeDService][BRIDGE] module '{}' served by the framework bridge -> {} (panel {}, views {}) (S457 L4).",
				m.id, m.panelScript, m.hasPanel, m.views.size());
		}
		SKSE::log::info("[DeDService][BRIDGE] {} panel section(s), {} view handler(s) bridged (S457 L4).", panels, views);
	}

	void OnGameLoaded()
	{
		for (const auto& m : ModuleRegistry::GetSingleton().Modules()) {
			if (m.panelScript.empty() || !m.panelOnLoad) continue;
			SKSE::log::info("[DeDService][BRIDGE] game loaded -> {}.OnGameLoaded (S457 L4).", m.panelScript);
			CallStatic(m.panelScript, "OnGameLoaded", RE::MakeFunctionArguments());
		}
	}
}
