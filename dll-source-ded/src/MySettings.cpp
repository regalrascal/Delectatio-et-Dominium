#include "PCH.h"
#include "MySettings.h"
#include "PanelHost.h"
#include "ModuleRegistry.h"
#include "Utf8Safe.h"

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

// S519f: see MySettings.h. The file: [module] sections, "key = value" lines, the value as JSON text (numbers, true / false,
// "quoted text"); a value that is not JSON is taken as text. Hand edits are read on the next load or Apply.
namespace DeD::MySettings
{
	namespace
	{
		using json = nlohmann::json;
		constexpr const char* kTag  = "[DeDService][MYSET]";
		constexpr const char* kPath = "Data/SKSE/Plugins/DeD_MySettings.ini";

		struct Entry
		{
			std::string module, key, value;
		};
		std::mutex         g_mx;
		std::vector<Entry> g_entries;
		bool               g_applied = false;   // this save has had them (cosave MYST)
		std::atomic<int>   g_gen{ 0 };          // a newer load cancels a waiting apply

		std::string Trim(const std::string& s)
		{
			const auto b = s.find_first_not_of(" \t\r\n");
			if (b == std::string::npos) return {};
			const auto e = s.find_last_not_of(" \t\r\n");
			return s.substr(b, e - b + 1);
		}

		// S544: settings that were replaced. An old key is turned into its new one, unless the new one is there already; the old line
		// is dropped (the next write of the file leaves it out). Later updates add rows here.
		struct Moved { const char* module; const char* from; const char* to; std::vector<int> map; };
		void MoveOldKeys()
		{
			static const std::vector<Moved> moved{
				{ "baka", "bi.targetsex", "bi.pair", { 1, 3, 0 } },             // only women / male aggressors / anything goes
				{ "gs-poses", "gs.gender", "gs.who", { 1, 0, 0 } },             // female only / curated / all poses
				{ "gs-poses", "gs.gender", "gs.menposes", { 0, 0, 1 } },
				{ "dirtytalk", "appr.pair", "appr.pairing", { 0, 7, 8, 1, 3 } },
			};
			const std::vector<Entry> old = g_entries;
			for (const auto& e : old)
				for (const auto& m : moved) {
					if (e.module != m.module || e.key != m.from) continue;
					const std::string digits = e.value.front() == '"' ? e.value.substr(1) : e.value;
					const int v = std::atoi(digits.c_str());
					if (v < 0 || v >= static_cast<int>(m.map.size())) continue;
					if (std::any_of(g_entries.begin(), g_entries.end(), [&](const Entry& x) { return x.module == m.module && x.key == m.to; })) continue;
					g_entries.push_back({ m.module, m.to, std::to_string(m.map[v]) });
					SKSE::log::info("{} {}.{} = {} is now {} = {} -- S544", kTag, m.module, m.from, e.value, m.to, m.map[v]);
				}
			std::erase_if(g_entries, [&](const Entry& x) {
				return std::any_of(moved.begin(), moved.end(), [&](const Moved& m) { return x.module == m.module && x.key == m.from; }); });
		}

		// Reads the file into g_entries (lock held). A missing file = none.
		void ReadFile()
		{
			g_entries.clear();
			std::ifstream in(kPath);
			if (!in) return;
			std::string line, module;
			while (std::getline(in, line)) {
				line = Trim(line);
				if (line.empty() || line[0] == ';' || line[0] == '#') continue;
				if (line.front() == '[' && line.back() == ']') {
					module = Trim(line.substr(1, line.size() - 2));
					continue;
				}
				const auto eq = line.find('=');
				if (module.empty() || eq == std::string::npos) continue;
				Entry e{ module, Trim(line.substr(0, eq)), Trim(line.substr(eq + 1)) };
				if (e.key.empty() || e.value.empty()) continue;
				std::erase_if(g_entries, [&](const Entry& x) { return x.module == e.module && x.key == e.key; });
				g_entries.push_back(std::move(e));
			}
			MoveOldKeys();
		}

		// Writes g_entries (lock held): sections in the order first met, the rows in the order set.
		bool WriteFile()
		{
			std::vector<std::string> order;
			for (const auto& e : g_entries)
				if (std::find(order.begin(), order.end(), e.module) == order.end()) order.push_back(e.module);
			std::ostringstream o;
			o << "; DeD - my settings (S519f). Every setting you change on the DeD menu's Settings page is kept here, outside your saves.\n"
			     "; A new game, or a save that never had them, gets them once on load. Settings > Framework > Apply my settings / Forget my settings.\n"
			     "; One [module] section each; key = value (a number, true / false, or \"text\"). Delete a line to stop keeping that setting.\n";
			for (const auto& m : order) {
				o << "\n[" << m << "]\n";
				for (const auto& e : g_entries)
					if (e.module == m) o << e.key << " = " << e.value << "\n";
			}
			std::error_code ec;
			std::filesystem::create_directories(std::filesystem::path(kPath).parent_path(), ec);
			std::ofstream out(kPath, std::ios::trunc | std::ios::binary);
			if (!out) return false;
			out << o.str();
			return static_cast<bool>(out);
		}

		// Debug.Notification through the VM (this CommonLib has no RE::DebugNotification; DeDDowned does the same)
		void Notify(std::string a_text)
		{
			SKSE::GetTaskInterface()->AddTask([t = std::move(a_text)]() {
				auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
				if (!vm) return;
				RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
				auto* args = RE::MakeFunctionArguments(RE::BSFixedString(t.c_str()));
				vm->DispatchStaticCall("Debug", "Notification", args, cb);
				delete args;
			});
		}

		// Sends every kept setting to its module (game thread). Returns the count sent.
		int Apply(const char* a_why)
		{
			std::vector<Entry> list;
			{
				std::lock_guard lk(g_mx);
				ReadFile();
				list     = g_entries;
				g_applied = true;
			}
			int sent = 0, skipped = 0;
			for (const auto& e : list) {
				if (!ModuleRegistry::GetSingleton().IsInstalled(e.module)) {
					++skipped;
					SKSE::log::info("{} skip {}.{} - the module is not installed.", kTag, e.module, e.key);
					continue;
				}
				json v;
				try {
					v = json::parse(e.value);
				} catch (...) {
					v = e.value;   // plain text
				}
				PanelHost::GetSingleton().ReplaySetting(e.module, e.key, v.dump());
				++sent;
			}
			SKSE::log::info("{} applied ({}): {} setting(s) sent to their modules, {} skipped (module not installed) -- S519f", kTag, a_why, sent, skipped);
			return sent;
		}
	}

	void Record(const std::string& a_module, const std::string& a_key, const std::string& a_valueJson)
	{
		if (a_module.empty() || a_key.empty() || a_valueJson.empty()) return;
		if (a_valueJson == "\"press\"") return;                                  // a button row (an action, not a setting)
		if (a_key.rfind("fw.myset.", 0) == 0 || a_key.rfind("fw.panic", 0) == 0) return;
		std::lock_guard lk(g_mx);
		ReadFile();   // hand edits since the last write are kept
		std::erase_if(g_entries, [&](const Entry& x) { return x.module == a_module && x.key == a_key; });
		g_entries.push_back({ a_module, a_key, a_valueJson });
		g_applied = true;   // this save is in step with the file
		const bool ok = WriteFile();
		SKSE::log::info("{} kept {}.{} = {} ({} in the file){} -- S519f", kTag, a_module, a_key, a_valueJson, g_entries.size(),
			ok ? "" : " - WRITE FAILED");
	}

	bool HandleRow(const std::string& a_module, const std::string& a_key)
	{
		if (a_module != "framework") return false;
		if (a_key == "fw.myset.apply") {
			const int n = Apply("the Apply my settings row");
			Notify(n ? "DeD: " + std::to_string(n) + " of your settings applied." : std::string("DeD: you have no saved settings yet."));
			return true;
		}
		if (a_key == "fw.myset.forget") {
			std::size_t n = 0;
			{
				std::lock_guard lk(g_mx);
				ReadFile();
				n = g_entries.size();
				g_entries.clear();
				std::error_code ec;
				std::filesystem::remove(kPath, ec);
			}
			SKSE::log::info("{} forgotten: {} setting(s), the file removed (this save keeps its values) -- S519f", kTag, n);
			Notify("DeD: your saved settings are forgotten. This game keeps its settings.");
			return true;
		}
		return false;
	}

	void OnGameLoaded(bool a_newGame)
	{
		const int gen = ++g_gen;
		std::size_t n = 0;
		bool applied = false;
		{
			std::lock_guard lk(g_mx);
			ReadFile();
			n       = g_entries.size();
			applied = g_applied;
		}
		if (applied || !n) {
			SKSE::log::info("{} {}: {} kept setting(s); {} -- S519f", kTag, a_newGame ? "new game" : "load", n,
				!n ? "nothing to apply" : "this save already has them");
			return;
		}
		// The modules' script hosts register in their OnPlayerLoadGame / OnInit: wait, then send them on the game thread.
		const int wait = a_newGame ? 45 : 20;
		SKSE::log::info("{} {}: {} kept setting(s); this save never had them - applied in {} s -- S519f", kTag, a_newGame ? "new game" : "load", n, wait);
		std::thread([gen, wait, a_newGame]() {
			std::this_thread::sleep_for(std::chrono::seconds(wait));
			for (int i = 0; i < 60 && gen == g_gen.load(); ++i) {   // past any loading screen
				auto* ui = RE::UI::GetSingleton();
				if (ui && !ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME)) break;
				std::this_thread::sleep_for(std::chrono::seconds(1));
			}
			if (gen != g_gen.load()) return;   // another load came first
			SKSE::GetTaskInterface()->AddTask([gen, a_newGame]() {
				if (gen != g_gen.load()) return;
				const int n = Apply(a_newGame ? "a new game" : "a save that never had them");
				if (n) Notify("DeD: " + std::to_string(n) + " of your saved settings applied.");
			});
		}).detach();
	}

	void Revert()
	{
		std::lock_guard lk(g_mx);
		g_applied = false;
	}

	bool Applied()
	{
		std::lock_guard lk(g_mx);
		return g_applied;
	}

	void SetApplied(bool a_applied)
	{
		std::lock_guard lk(g_mx);
		g_applied = a_applied;
	}
}
