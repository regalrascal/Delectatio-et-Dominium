// DeD Dirty Talk - S493 input audit, lightweight (S493c, the user: "only lightweight logging connected with that issue").
// The S493 fault (Save92 / Save93): after a load the menu, activate, pov and zoom controls stayed off. This logs only when
// that is the case: once 30 s after a load, and on a Tab / Escape / I / J / pad Start / Back / B / Y press while menu or
// activate is off (what the game made of the press, the controls, the input contexts, the open menus). A healthy game logs
// nothing. Reads, never consumes or changes input. ASCII only.
#include "PCH.h"
#include "Module.h"

#include <RE/B/BSInputDeviceManager.h>

namespace DT
{
	namespace
	{
		bool Faulty()
		{
			auto* map = RE::ControlMap::GetSingleton();
			using F = RE::UserEvents::USER_EVENT_FLAG;
			return map && !(map->AreControlsEnabled(F::kMenu) && map->AreControlsEnabled(F::kActivate));
		}

		std::string Controls()
		{
			auto* map = RE::ControlMap::GetSingleton();
			if (!map) return "no ControlMap";
			using F = RE::UserEvents::USER_EVENT_FLAG;
			const std::pair<F, const char*> flags[] = { { F::kMovement, "movement" }, { F::kLooking, "looking" }, { F::kActivate, "activate" },
				{ F::kMenu, "menu" }, { F::kConsole, "console" }, { F::kPOVSwitch, "pov" }, { F::kFighting, "fighting" }, { F::kSneaking, "sneaking" },
				{ F::kMainFour, "mainfour" }, { F::kWheelZoom, "wheelzoom" }, { F::kJumping, "jumping" }, { F::kVATS, "vats" } };
			std::string off;
			for (const auto& [f, n] : flags)
				if (!map->AreControlsEnabled(f)) off += std::string(off.empty() ? "" : ",") + n;
			return off.empty() ? std::string("all on") : "OFF: " + off;
		}

		std::string Contexts()
		{
			auto* map = RE::ControlMap::GetSingleton();
			if (!map) return "?";
			std::string out;
			for (const auto c : map->GetRuntimeData().contextPriorityStack) out += std::format("{}{}", out.empty() ? "" : ",", static_cast<int>(c));
			return std::format("context stack [{}] (0 = gameplay)", out);
		}

		std::string OpenMenus()
		{
			auto* ui = RE::UI::GetSingleton();
			if (!ui) return "no UI";
			std::string out;
			for (auto& [name, entry] : ui->menuMap) {
				if (!entry.menu || !ui->IsMenuOpen(name)) continue;
				out += std::format("{}{} (flags 0x{:X})", out.empty() ? "" : "; ", name.c_str(), static_cast<std::uint32_t>(entry.menu->menuFlags.underlying()));
			}
			return std::format("paused {}, open menus: {}", ui->GameIsPaused(), out.empty() ? "none" : out);
		}

		// S493e (the user: "Add the control re-enable if the dead-controls issue is detected"): the S493 signature only -
		// activate, menu, pov and zoom off while movement and looking are on, the game running, no menu over it, the player in
		// no SexLab scene. Scenes, Baka's holds, DeD Downed's down and bound states and cutscenes all turn movement off too,
		// so they never match. Once per load.
		bool Signature()
		{
			auto* map = RE::ControlMap::GetSingleton();
			auto* ui = RE::UI::GetSingleton();
			auto* pc = RE::PlayerCharacter::GetSingleton();
			if (!map || !ui || !pc) return false;
			using F = RE::UserEvents::USER_EVENT_FLAG;
			const bool dead = !map->AreControlsEnabled(F::kActivate) && !map->AreControlsEnabled(F::kMenu) && !map->AreControlsEnabled(F::kPOVSwitch) &&
			                  !map->AreControlsEnabled(F::kWheelZoom);
			const bool moving = map->AreControlsEnabled(F::kMovement) && map->AreControlsEnabled(F::kLooking);
			if (!dead || !moving || ui->GameIsPaused() || ui->IsApplicationMenuOpen() || ui->IsModalMenuOpen()) return false;
			if (auto* dh = RE::TESDataHandler::GetSingleton())
				if (auto* fac = dh->LookupForm<RE::TESFaction>(0x00E50F, "SexLab.esm"); fac && pc->IsInFaction(fac)) return false;   // SexLab's animating faction
			return true;
		}

		void Restore()
		{
			auto* map = RE::ControlMap::GetSingleton();
			if (!map || !Signature()) return;
			const std::string before = Controls();
			using F = RE::UserEvents::USER_EVENT_FLAG;
			for (const auto f : { F::kActivate, F::kMenu, F::kPOVSwitch, F::kWheelZoom }) map->ToggleControls(f, true, false);
			SKSE::log::info("[DT] CONTROLS RESTORED after the load: activate, menu, pov and zoom were off with movement on (the S493 dead-controls fault, "
			                "carried in the save); before: {}; {}; {} -- S493e",
				before, Contexts(), OpenMenus());
			RE::SendHUDMessage::ShowHUDMessage("DeD: your controls were stuck after the load and have been restored.");
		}

		struct Sink : RE::BSTEventSink<RE::InputEvent*>
		{
			RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events, RE::BSTEventSource<RE::InputEvent*>*) override
			{
				for (auto* e = a_events ? *a_events : nullptr; e; e = e->next) {
					auto* b = e->AsButtonEvent();
					if (!b || !b->IsDown()) continue;
					const auto dev = e->GetDevice();
					const auto code = b->GetIDCode();
					const char* what = nullptr;
					if (dev == RE::INPUT_DEVICE::kKeyboard) {
						if (code == 0x0F) what = "Tab";
						else if (code == 0x01) what = "Escape";
						else if (code == 0x17) what = "I";
						else if (code == 0x24) what = "J";
					} else if (dev == RE::INPUT_DEVICE::kGamepad) {
						if (code == 0x0010) what = "pad Start";
						else if (code == 0x0020) what = "pad Back";
						else if (code == 0x2000) what = "pad B";
						else if (code == 0x8000) what = "pad Y";
					}
					if (!what || !Faulty()) continue;
					const std::string ue = b->QUserEvent().c_str() ? b->QUserEvent().c_str() : "";
					SKSE::log::info("[DT] INPUT-AUDIT press {} with menu / activate off (user event '{}'): controls {}; {}; {} -- S493", what, ue, Controls(),
						Contexts(), OpenMenus());
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		} g_sink;

		bool g_armed = false;
	}

	void InputAuditInit()
	{
		if (g_armed) return;
		if (auto* m = RE::BSInputDeviceManager::GetSingleton()) {
			m->AddEventSink(&g_sink);
			g_armed = true;
			SKSE::log::info("[DT] INPUT-AUDIT armed (logs only while menu / activate are off: 30 s after a load, and menu-key presses) -- S493");
		}
	}

	void InputAuditOnLoad()
	{
		std::thread([]() {
			std::this_thread::sleep_for(std::chrono::seconds(30));
			if (auto* t = SKSE::GetTaskInterface())
				t->AddTask([]() {
					if (Faulty()) {
						SKSE::log::info("[DT] INPUT-AUDIT (30 s after the load): menu / activate still off: controls {}; {}; {} -- S493", Controls(), Contexts(),
							OpenMenus());
						Restore();
					}
				});
		}).detach();
	}
}
