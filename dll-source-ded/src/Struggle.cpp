// Struggle -- the button mash (S453). See Struggle.h. The game rules (Game, Rules, the stamina factor), the level
// scaling (Scale) and the HUD contract (window.labUpdate, nine arguments) are StruggleLab 0.4.1's, by its author,
// used and adapted with their permission. DeD's changes: one engine inside DeDService instead of two DLLs, the HUD as
// a DeD Magelight view, the keyboard keys A / D (J opens the journal), VR controller triggers, a pause instead of a
// cancel while a menu pauses the game, the scaling strength from DeD's own setting. ASCII only.

#include "PCH.h"
#include "Struggle.h"

#include "UIHost.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <mutex>

namespace DeD::Struggle
{
	namespace
	{
		constexpr const char* kModule = "baka";
		constexpr const char* kView = "struggle";

		// ---- StruggleLab's game (StruggleCore.h), Normal preset ----
		enum class Side { Left, Right };
		enum class Status { Idle, Running, Won, Timeout, Cancelled };
		struct Rules
		{
			int    presses = 35;
			double duration = 12.0, decay = 4.0, delay = 0.65, minimumInterval = 0.06;
			double staminaCost = 1.0, exhaustionFloor = 0.65;
			double pressurePerSecond = 0.0;   // extra loss per second, even while pressing
			bool   staminaEnabled = true;
			bool   lazy = false;              // S530 Lazy Escape: one press for each break in the chain, no mashing
			double wait = 1.0;                // lazy: seconds between two presses
		};
		// S530: where the chain page breaks (its cracks light at 30 / 60 / 90, the chain bursts at 100)
		constexpr double kLazySteps[] = { 32.0, 62.0, 92.0, 100.0 };
		double StaminaFactor(const Rules& r, double ratio)
		{
			return r.staminaEnabled ? r.exhaustionFloor + (1.0 - r.exhaustionFloor) * std::clamp(ratio, 0.0, 1.0) : 1.0;
		}
		struct Game
		{
			Rules  rules{};
			Status status = Status::Idle;
			Side   next = Side::Left;
			double progress = 0, startTime = 0, lastTick = 0, lastPress = 0;
			int    accepted = 0;
			void   Start(double now, const Rules& r)
			{
				rules = r;
				status = Status::Running;
				next = Side::Left;
				progress = 0;
				startTime = lastTick = lastPress = now;
				accepted = 0;
			}
			double Remaining(double now) const { return std::clamp(rules.duration - (now - startTime), 0.0, rules.duration); }
			bool   Ready(double now) const { return !accepted || now - lastPress >= rules.wait; }   // S530
			void   Tick(double now)
			{
				if (status != Status::Running) return;
				now = std::max(now, lastTick);
				const double end = std::min(now, startTime + rules.duration);
				const double idleLoss = rules.decay * std::max(0.0, end - std::max(lastTick, lastPress + rules.delay));
				const double activeLoss = rules.pressurePerSecond * std::max(0.0, end - lastTick);
				progress = std::max(0.0, progress - idleLoss - activeLoss);
				lastTick = now;
				if (Remaining(now) <= 0) status = Status::Timeout;
			}
			bool Press(Side side, double now, double staminaRatio)
			{
				Tick(now);
				if (rules.lazy) {   // S530: either key, one at a time; no stamina, nothing is lost by waiting
					if (status != Status::Running || !Ready(now)) return false;
					progress = kLazySteps[std::min<std::size_t>(accepted, std::size(kLazySteps) - 1)];
					lastPress = now;
					++accepted;
					if (progress >= 100.0) status = Status::Won;
					return true;
				}
				if (status != Status::Running || side != next || (accepted && now - lastPress < rules.minimumInterval)) return false;
				progress = std::min(100.0, progress + 100.0 / rules.presses * StaminaFactor(rules, staminaRatio));
				lastPress = now;
				++accepted;
				next = side == Side::Left ? Side::Right : Side::Left;
				if (progress >= 100.0 - 1e-8) {
					progress = 100.0;
					status = Status::Won;
				}
				return true;
			}
		};

		// ---- StruggleLab's encounter scaling (EncounterScaling.h, its defaults), times DeD's strength ----
		struct Encounter
		{
			int    presses;
			double pressure, curve;
		};
		Encounter Scale(int a_base, int a_delta, double a_strength)
		{
			constexpr int    kMin = 8, kMax = 60;
			constexpr double kHalf = 15.0, kFull = 50.0, kMaxPressure = 20.0, kWeaker = 0.5;
			const int base = std::clamp(std::clamp(a_base, 8, 28), kMin, kMax);
			if (a_strength <= 0.0 || a_delta == 0) return { base, 0.0, 0.0 };
			const double d = static_cast<double>(a_delta);
			if (d < 0) {
				const double target = std::max(static_cast<double>(kMin), base - std::floor(-d * kWeaker * a_strength));
				return { static_cast<int>(target), 0.0, 0.0 };
			}
			const double p = std::clamp((d / (d + kHalf)) * (1.0 + kHalf / kFull) * a_strength, 0.0, 1.0);
			const int presses = std::clamp(base + static_cast<int>(std::floor((kMax - base) * p + 0.5)), kMin, kMax);
			return { presses, kMaxPressure * p * (0.65 + 0.35 * p), p };
		}

		const char* StatusText(Status s)
		{
			switch (s) {
			case Status::Running: return "running";
			case Status::Won: return "success";
			case Status::Timeout: return "timeout";
			case Status::Cancelled: return "cancelled";
			default: return "idle";
			}
		}

		double Now()
		{
			return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
		}

		// keys
		constexpr std::uint32_t kPadLT = 0x09, kPadRT = 0x0A;   // BSWin32GamepadDevice kLeftTrigger / kRightTrigger
		constexpr std::uint32_t kKeyA = 0x1E, kKeyD = 0x20;     // DirectInput scan codes
		constexpr std::uint32_t kVRTrigger = 33;                 // BSOpenVRControllerDevice kTrigger

		std::mutex            g_mx;
		std::atomic<bool>     g_inGame{ false };
		std::atomic<int>      g_pad{ -1 };   // -1 not seen yet, 0 keyboard / mouse, 1 gamepad / VR controller
		Game                  g_game;
		Rules                 g_pendingRules;
		std::int32_t          g_nextToken = 0;
		std::int32_t          g_pending = 0;   // queued, starts on the next frame
		std::int32_t          g_active = 0;    // running (or showing its end)
		std::int32_t          g_doneToken = 0;
		std::int32_t          g_doneResult = 0;
		bool                  g_cancel = false;
		bool                  g_ownsFighting = false;
		bool                  g_visible = false;
		bool                  g_paused = false;
		double                g_pausedAt = 0, g_terminalAt = 0, g_lastPaint = -1;
		double                g_stamina = 1.0, g_staminaSpent = 0.0;
		bool                  g_held[6]{};   // LT RT A D VR-left VR-right
		int                   g_levelDelta = 0;

		double SampleStamina()
		{
			auto* pc = RE::PlayerCharacter::GetSingleton();
			auto* av = pc ? pc->AsActorValueOwner() : nullptr;
			if (!av) return 1.0;
			const double cur = av->GetActorValue(RE::ActorValue::kStamina);
			const double base = av->GetPermanentActorValue(RE::ActorValue::kStamina);
			if (!std::isfinite(cur) || !std::isfinite(base) || base <= 0) return 1.0;
			return std::clamp(cur / base, 0.0, 1.0);
		}

		void SpendStamina()
		{
			if (!g_game.rules.staminaEnabled || g_game.rules.staminaCost <= 0) return;
			auto* pc = RE::PlayerCharacter::GetSingleton();
			auto* av = pc ? pc->AsActorValueOwner() : nullptr;
			if (!av) return;
			const double cur = av->GetActorValue(RE::ActorValue::kStamina);
			if (!std::isfinite(cur) || cur <= 0) return;
			const float cost = static_cast<float>(std::min(cur, g_game.rules.staminaCost));
			av->DamageActorValue(RE::ActorValue::kStamina, cost);
			g_staminaSpent += cost;
		}

		// the fighting controls: off for the game when nobody else turned them off (Baka's scenes already have)
		void TakeFighting()
		{
			auto* map = RE::ControlMap::GetSingleton();
			if (!map || !map->IsFightingControlsEnabled()) return;
			map->ToggleControls(RE::UserEvents::USER_EVENT_FLAG::kFighting, false, false);
			g_ownsFighting = !map->IsFightingControlsEnabled();
		}
		void ReleaseFighting()
		{
			if (!g_ownsFighting) return;
			if (auto* map = RE::ControlMap::GetSingleton()) {
				map->ToggleControls(RE::UserEvents::USER_EVENT_FLAG::kFighting, true, false);
				g_ownsFighting = false;
			}
		}

		void Show(bool a_show)
		{
			if (g_visible == a_show) return;
			g_visible = a_show;
			UIHost::GetSingleton().ShowView(kModule, kView, a_show);
		}

		void Paint(double now, bool force)
		{
			if (!g_visible || !UIHost::GetSingleton().ViewReady(kModule, kView)) return;
			if (!force && now - g_lastPaint < 0.10) return;
			g_lastPaint = now;
			char js[320];
			std::snprintf(js, sizeof(js), "window.labUpdate&&window.labUpdate('%s',%.3f,%d,%.3f,%d,'%s',%.3f,%d,%d);",
				StatusText(g_game.status), g_game.progress,
				g_game.rules.lazy ? (g_game.Ready(now) ? 0 : 1) : g_game.next == Side::Left ? 0 : 1, g_game.Remaining(now),
				g_game.accepted, g_game.rules.lazy ? (g_pad.load() == 1 ? "LT" : "A") : "Custom", g_stamina,
				g_game.rules.staminaEnabled ? 1 : 0, g_game.rules.lazy ? 1 : 0);   // S530: the last one = one button
			UIHost::GetSingleton().InvokeView(kModule, kView, js);
		}

		void Finish(double now)
		{
			int result = 3;
			if (g_game.status == Status::Won) result = 1;
			else if (g_game.status == Status::Timeout) result = 2;
			g_doneToken = g_active;
			g_doneResult = result;
			g_terminalAt = now;
			ReleaseFighting();
			SKSE::log::info("[DeDService][MASH] token {} ended: {} (presses {} of {}, progress {:.1f}, stamina spent {:.1f}, gap {}) -- S453",
				g_active, StatusText(g_game.status), g_game.accepted, g_game.rules.presses, g_game.progress, g_staminaSpent, g_levelDelta);
			Paint(now, true);
		}

		void Reset()
		{
			ReleaseFighting();
			Show(false);
			g_game = Game{};
			g_active = 0;
			g_cancel = false;
			g_paused = false;
			g_lastPaint = -1;
			for (auto& h : g_held) h = false;
		}

		bool Edge(bool& held, bool down)
		{
			const bool e = down && !held;
			held = down;
			return e;
		}

		void Attempt(Side side, const char* key, double now)
		{
			if (g_game.status != Status::Running) return;
			g_stamina = SampleStamina();
			const bool ok = g_game.Press(side, now, g_stamina);
			if (ok) {
				SpendStamina();
				g_stamina = SampleStamina();
			}
			SKSE::log::debug("[DeDService][MASH] {} accepted={} progress={:.1f}", key, ok, g_game.progress);
			if (g_game.status != Status::Running) Finish(now);
			else Paint(now, true);
		}

		bool IsVRDevice(RE::INPUT_DEVICE d)
		{
			return REL::Module::IsVR() && static_cast<int>(d) >= 3 && static_cast<int>(d) <= 8;
		}

		void TrackDevice(RE::InputEvent* const* a_events)
		{
			for (auto* e = a_events ? *a_events : nullptr; e; e = e->next) {
				const auto t = e->GetEventType();
				if (t != RE::INPUT_EVENT_TYPE::kButton && t != RE::INPUT_EVENT_TYPE::kThumbstick) continue;
				const auto d = e->GetDevice();
				int pad = -1;
				if (d == RE::INPUT_DEVICE::kGamepad || IsVRDevice(d)) pad = 1;
				else if (d == RE::INPUT_DEVICE::kKeyboard || d == RE::INPUT_DEVICE::kMouse) pad = 0;
				if (pad >= 0 && g_pad.exchange(pad) != pad)
					SKSE::log::info("[DeDService][MASH] input in use: {} -- S453", pad ? "gamepad / VR controller" : "keyboard / mouse");
			}
		}

		void ReadKeys(RE::InputEvent* const* a_events, double now)
		{
			for (auto* e = a_events ? *a_events : nullptr; e; e = e->next) {
				if (e->GetEventType() != RE::INPUT_EVENT_TYPE::kButton) continue;
				const auto* b = e->AsButtonEvent();
				if (!b) continue;
				const bool down = b->IsPressed();
				const auto id = b->GetIDCode();
				const auto d = b->GetDevice();
				if (d == RE::INPUT_DEVICE::kGamepad) {
					if (id == kPadLT && Edge(g_held[0], down)) Attempt(Side::Left, "LT", now);
					else if (id == kPadRT && Edge(g_held[1], down)) Attempt(Side::Right, "RT", now);
				} else if (d == RE::INPUT_DEVICE::kKeyboard) {
					if (id == kKeyA && Edge(g_held[2], down)) Attempt(Side::Left, "A", now);
					else if (id == kKeyD && Edge(g_held[3], down)) Attempt(Side::Right, "D", now);
				} else if (IsVRDevice(d) && id == kVRTrigger) {
					// the secondary (off) hand's trigger = left, the primary hand's = right
					const bool secondary = (static_cast<int>(d) % 2) == 0;
					if (secondary && Edge(g_held[4], down)) Attempt(Side::Left, "VR-L", now);
					else if (!secondary && Edge(g_held[5], down)) Attempt(Side::Right, "VR-R", now);
				}
				if (g_game.status != Status::Running) return;
			}
		}
	}

	bool Available()
	{
		return UIHost::GetSingleton().HasView(kModule, kView);
	}

	bool PadPreferred()
	{
		const int pad = g_pad.load();
		if (pad >= 0) return pad == 1;
		if (REL::Module::IsVR()) return true;
		auto* idm = RE::BSInputDeviceManager::GetSingleton();
		return idm && idm->IsGamepadConnected() && idm->IsGamepadEnabled();
	}

	std::int32_t Start(std::int32_t a_basePresses, float a_seconds, std::int32_t a_levelDelta, float a_strength)
	{
		if (!Available()) {
			SKSE::log::info("[DeDService][MASH] start refused: the HUD view baka.struggle is not there -- S453");
			return -1;
		}
		std::lock_guard lk(g_mx);
		if (!g_inGame.load()) return -3;
		if (g_pending || (g_active && g_game.status == Status::Running)) return -2;
		const auto enc = Scale(a_basePresses, a_levelDelta, std::clamp(static_cast<double>(a_strength), 0.0, 2.0));
		Rules r{};
		r.presses = enc.presses;
		r.duration = (std::isfinite(a_seconds) && a_seconds >= 2.0f && a_seconds <= 120.0f) ? a_seconds : 20.0;
		r.pressurePerSecond = enc.pressure;
		if (a_basePresses < 0) {   // S530 Lazy Escape: no loss, no stamina; a stronger opponent only makes each press wait longer
			r.lazy = true;
			r.presses = static_cast<int>(std::size(kLazySteps));
			r.decay = r.pressurePerSecond = r.staminaCost = 0.0;
			r.staminaEnabled = false;
			r.wait = 0.8 + 2.0 * enc.curve;
			SKSE::log::info("[DeDService][MASH] Lazy Escape: {} presses, {:.1f} s apart -- S530", r.presses, r.wait);
		}
		g_pendingRules = r;
		g_levelDelta = a_levelDelta;
		if (g_nextToken >= 0x7FFFFFF0) g_nextToken = 0;
		g_pending = ++g_nextToken;
		SKSE::log::info("[DeDService][MASH] token {} queued: base {} gap {} strength {:.2f} -> presses {}, pull {:.2f}/s (curve {:.3f}), {:.0f}s -- S453",
			g_pending, a_basePresses, a_levelDelta, a_strength, r.presses, r.pressurePerSecond, enc.curve, r.duration);
		return g_pending;
	}

	std::int32_t Poll(std::int32_t a_token)
	{
		std::lock_guard lk(g_mx);
		if (a_token <= 0) return -4;
		if (a_token == g_doneToken && g_doneResult) {
			const auto r = g_doneResult;
			g_doneToken = 0;
			g_doneResult = 0;
			return r;
		}
		if (a_token == g_pending || a_token == g_active) return 0;
		return -4;
	}

	void Cancel(std::int32_t a_token)
	{
		std::lock_guard lk(g_mx);
		if (a_token <= 0) return;
		if (a_token == g_pending) {
			g_pending = 0;
			SKSE::log::info("[DeDService][MASH] token {} called off before it started -- S453", a_token);
		} else if (a_token == g_active && g_game.status == Status::Running) {
			g_cancel = true;
		}
		if (a_token == g_doneToken) {
			g_doneToken = 0;
			g_doneResult = 0;
		}
	}

	void OnFrame(RE::InputEvent* const* a_events)
	{
		TrackDevice(a_events);
		std::lock_guard lk(g_mx);
		if (!g_pending && !g_active) return;
		const double now = Now();
		auto* ui = RE::UI::GetSingleton();
		const bool paused = !ui || ui->GameIsPaused();

		if (g_pending && !g_active && !paused) {
			g_active = g_pending;
			g_pending = 0;
			g_doneToken = 0;
			g_doneResult = 0;
			g_cancel = false;
			g_stamina = SampleStamina();
			g_staminaSpent = 0.0;
			for (auto& h : g_held) h = false;
			TakeFighting();
			g_game.Start(now, g_pendingRules);
			g_lastPaint = -1;
			Show(true);
			SKSE::log::info("[DeDService][MASH] token {} started: {} presses in {:.0f}s, pull {:.2f}/s, stamina {:.2f}, fighting {} -- S453",
				g_active, g_game.rules.presses, g_game.rules.duration, g_game.rules.pressurePerSecond, g_stamina,
				g_ownsFighting ? "turned off here" : "already off");
			Paint(now, true);
			return;
		}
		if (!g_active) return;

		if (g_game.status == Status::Running) {
			if (g_cancel) {
				g_game.status = Status::Cancelled;
				Finish(now);
				return;
			}
			if (paused) {   // a menu paused the game: the clock stops and the HUD steps aside
				if (!g_paused) {
					g_paused = true;
					g_pausedAt = now;
					Show(false);
					SKSE::log::info("[DeDService][MASH] token {} paused (a menu) -- S453", g_active);
				}
				return;
			}
			if (g_paused) {
				const double gap = now - g_pausedAt;
				g_game.startTime += gap;
				g_game.lastTick += gap;
				g_game.lastPress += gap;
				g_paused = false;
				for (auto& h : g_held) h = false;
				Show(true);
				SKSE::log::info("[DeDService][MASH] token {} resumed after {:.1f}s -- S453", g_active, gap);
			}
			g_stamina = SampleStamina();
			ReadKeys(a_events, now);
			if (g_game.status == Status::Running) {
				g_game.Tick(now);
				if (g_game.status != Status::Running) Finish(now);
				else Paint(now, false);
			}
			return;
		}
		// ended: the HUD shows the end (the chain breaks or locks) for a moment, a cancel goes at once
		const double hold = g_game.status == Status::Cancelled ? 0.4 : 1.8;
		if (now - g_terminalAt >= hold || paused) Reset();
	}

	void OnPreLoad()
	{
		std::lock_guard lk(g_mx);
		g_inGame = false;
		if (g_active || g_pending) SKSE::log::info("[DeDService][MASH] a load ends the running game -- S453");
		g_pending = 0;
		g_doneToken = 0;
		g_doneResult = 0;
		Reset();
	}

	void OnGameLoaded()
	{
		std::lock_guard lk(g_mx);
		g_pending = 0;
		g_doneToken = 0;
		g_doneResult = 0;
		Reset();
		g_inGame = true;
	}
}
