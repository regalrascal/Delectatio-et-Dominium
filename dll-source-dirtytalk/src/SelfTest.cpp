// DeD Dirty Talk - the in-game self-test (S490, the user: "an automated test of most of the dirty talk features ... I could
// run in game"). Started from the Approach tab on an NPC; runs once the panel is closed. Checks what needs no LLM: the
// SkyrimNet API, settings, kinks, the cue card, the element draw, the approach methods, the Magelight page, the prompt
// files, the hold package on and off, the SexLab scene lock key on and off, the approach ModEvent route, and (last) the
// choice popup with one question for the player. Each result is logged ("self-test PASS/FAIL ... -- S490") and shown in
// the Approach tab. Game thread. ASCII only.
#include "PCH.h"
#include "Approach.h"
#include "Kinks.h"
#include "Module.h"
#include "Scene.h"
#include "Vm.h"

#include <filesystem>
#include <map>

#include "PublicAPI.h"
#include "DeDUI_API.h"

namespace DT
{
	namespace
	{
		constexpr std::uint32_t kPlayer = 0x14;

		std::vector<SelfTestLine> g_res;
		int                       g_step = -1;   // -1 idle
		double                    g_at = 0.0;
		std::uint32_t             g_npc = 0;
		int                       g_lockDone = 0;   // the lock key's two answers
		bool                      g_lockOn = false, g_lockOff = true;
		std::string               g_summary;

		void Rec(bool a_pass, const std::string& a_name, const std::string& a_detail)
		{
			g_res.push_back({ a_pass, a_name, a_detail });
			SKSE::log::info("{} self-test {} {}: {} -- S490", kTag, a_pass ? "PASS" : "FAIL", a_name, a_detail);
		}

		RE::Actor* Npc() { return g_npc ? RE::TESForm::LookupByID<RE::Actor>(g_npc) : nullptr; }

		void Sync()
		{
			// the SkyrimNet API Dirty Talk uses
			{
				const bool ok = PublicSendCustomDecisionToLLM && PublicSetActorBusy && PublicClearActorBusy && PublicIsActorBusy;
				Rec(ok, "SkyrimNet API", ok ? "decisions and the busy marks found" : "a function is missing: SkyrimNet too old or not loaded");
			}
			// settings: a write reads back, then the old value is restored
			{
				const float old = Setting("appr.gap");
				SetSetting("appr.gap", old + 1.0f);
				const bool ok = std::abs(Setting("appr.gap") - (old + 1.0f)) < 0.001f;
				SetSetting("appr.gap", old);
				Rec(ok, "settings", std::format("write and read back {}; Dirty Talk {}, approaches {}, focus {}, voice (you approach) {}, voice (approached) {}, scene lock {}",
					ok ? "ok" : "WRONG", Setting("dt.on") >= 0.5f ? "on" : "OFF", Setting("appr.on") >= 0.5f ? "on" : "off", Setting("appr.focus") >= 0.5f ? "on" : "off",
					Setting("appr.pcvoice") >= 0.5f ? "on" : "off", Setting("appr.pcvoiceto") >= 0.5f ? "on" : "off", Setting("appr.lock") >= 0.5f ? "on" : "off"));
			}
			// kinks
			{
				const int n = KinkCount();
				Rec(n > 0, "kinks", std::format("{} kinks defined{}", n, n > 0 ? std::string(", the first ") + KinkAt(0).name : std::string{}));
			}
			// the cue card, as the panel's sample builds it
			{
				auto* npc = Npc();
				auto* pc = RE::PlayerCharacter::GetSingleton();
				const std::string card = npc && pc ? CardSample(npc, pc, false) : std::string{};
				Rec(!card.empty(), "cue card", card.empty() ? "no card built" : std::format("{} characters for {}", card.size(), NameOf(npc)));
			}
			// the element draw's drop and refill
			{
				const auto r = CardDrawCheck();
				Rec(r.starts_with("ok"), "element draw", r);
			}
			// the approach methods GS Poses and Baka registered
			{
				std::map<std::string, int> by;
				for (const auto& m : ApproachMethodRows()) ++by[m.owner.empty() ? "?" : m.owner];
				std::string d;
				int n = 0;
				for (const auto& [o, c] : by) {
					d += std::format("{}{} {}", d.empty() ? "" : ", ", o, c);
					n += c;
				}
				Rec(n > 0, "approach methods", n > 0 ? std::format("{} registered ({})", n, d) : "none registered (GS Poses / Baka not installed, or not asked yet)");
			}
			// the Magelight choice page
			{
				const auto* ui = DeDUI::RequestApi2();
				const bool ok = ui && ui->IsAvailable() && ui->IsModuleInstalled("dirtytalk");
				Rec(ok, "Magelight page", ok ? "DeDService and dirtytalk.json found" :
				                          !ui ? "DeDService missing or older" : !ui->IsAvailable() ? "Magelight not running" : "dirtytalk.json not installed");
			}
			// the approach prompt files
			{
				const std::filesystem::path dir = "Data/SKSE/Plugins/SkyrimNet/external/regalrascal.ded-dirty-talk/prompts/decisions/ded_dirty_talk";
				std::string missing;
				for (const char* f : { "approach.prompt", "approach_reply.prompt", "approach_refused.prompt" }) {
					std::error_code ec;
					if (!std::filesystem::exists(dir / f, ec)) missing += std::string(missing.empty() ? "" : ", ") + f;
				}
				Rec(missing.empty(), "prompt files", missing.empty() ? "the three approach decisions found" : "missing: " + missing);
			}
		}
	}

	void SelfTestStart(std::uint32_t a_npc)
	{
		g_res.clear();
		g_summary.clear();
		g_npc = a_npc;
		g_step = 0;
		g_at = 0.0;
		SKSE::log::info("{} self-test armed on {} (runs once the menus are closed) -- S490", kTag, NameOf(a_npc));
	}

	bool SelfTestRunning() { return g_step >= 0; }
	std::string SelfTestSummary() { return g_summary; }
	std::vector<SelfTestLine> SelfTestLines() { return g_res; }

	void SelfTestTick(double now)
	{
		if (g_step < 0) return;
		switch (g_step) {
		case 0:   // wait for the panel to close
			if (ApproachTestMenus()) return;
			SKSE::log::info("{} self-test started on {} -- S490", kTag, NameOf(g_npc));
			Sync();
			if (!Npc() || !ApproachTestHold(g_npc, true)) {
				Rec(false, "hold", Npc() ? "no hold package (DeD_Framework.esp 0x807)" : "the NPC is gone");
				g_step = 3;
				return;
			}
			g_at = now;
			g_step = 1;
			return;
		case 1:   // the hold package runs
			if (now - g_at < 2.0) return;
			Rec(ApproachTestHeld(g_npc), "hold on", std::format("{} {} the hold package", NameOf(g_npc), ApproachTestHeld(g_npc) ? "runs" : "does NOT run"));
			ApproachTestHold(g_npc, false);
			g_at = now;
			g_step = 2;
			return;
		case 2:   // and lets go
			if (now - g_at < 2.0) return;
			Rec(!ApproachTestHeld(g_npc), "hold off", std::format("{} {}", NameOf(g_npc), ApproachTestHeld(g_npc) ? "STILL runs the hold package" : "is back to their own business"));
			g_step = 3;
			return;
		case 3: {   // the SexLab scene lock key on and off (SkyrimNet-SexLab's own eligibility key)
			auto* npc = Npc();
			if (!npc) {
				Rec(false, "scene lock", "the NPC is gone");
				g_step = 5;
				return;
			}
			g_lockDone = 0;
			auto* form = static_cast<RE::TESForm*>(npc);
			const RE::BSFixedString key("skyrimnet_sexlab_scene_actor_lock");
			VmCall("StorageUtil", "SetIntValue", [](const Answer&) {}, form, key, static_cast<std::int32_t>(1));
			VmCall("StorageUtil", "HasIntValue", [](const Answer& r) { g_lockOn = r.truthy; ++g_lockDone; }, form, key);
			VmCall("StorageUtil", "UnsetIntValue", [](const Answer&) {}, form, key);
			VmCall("StorageUtil", "HasIntValue", [](const Answer& r) { g_lockOff = r.truthy; ++g_lockDone; }, form, key);
			g_at = now;
			g_step = 4;
			return;
		}
		case 4:
			if (g_lockDone < 2 && now - g_at < 8.0) return;
			Rec(g_lockDone >= 2 && g_lockOn && !g_lockOff, "scene lock",
				g_lockDone < 2 ? "StorageUtil did not answer in 8 s" : std::format("key on: {}, key off: {}", g_lockOn ? "set" : "NOT set", g_lockOff ? "STILL set" : "gone"));
			g_step = 5;
			return;
		case 5:   // the approach ModEvent route (the Director's lane sends the same event)
			ApproachTestEvent();
			g_at = now;
			g_step = 6;
			return;
		case 6:
			if (!ApproachTestEventHeard() && now - g_at < 3.0) return;
			Rec(ApproachTestEventHeard(), "approach event", ApproachTestEventHeard() ? "DeD_DT_ApproachStart reaches Dirty Talk" : "DeD_DT_ApproachStart was not heard in 3 s");
			g_step = 7;
			return;
		case 7:   // the popup: one question for the player
			if (ApproachTestMenus()) return;
			if (!ApproachTestPopup("Dirty Talk self-test: this popup is the approach popup page. Pick the second button.",
					{ "First button", "Second button", "Third button" })) {
				Rec(false, "popup page", "the page did not open (see the Magelight page line)");
				g_step = 9;
				return;
			}
			g_at = now;
			g_step = 8;
			return;
		case 8: {
			const int b = ApproachTestPopupAnswer();
			if (b == -9 && now - g_at < 120.0) return;
			Rec(b == 1, "popup page", b == -9 ? "no answer in 120 s" : b == -2 ? "the page failed" : b == -1 ? "left with Escape" :
			                         std::format("you picked button {} ({})", b + 1, b == 1 ? "as asked" : "not the second"));
			g_step = 9;
			return;
		}
		default: {
			int pass = 0;
			for (const auto& l : g_res) pass += l.pass ? 1 : 0;
			const int fail = static_cast<int>(g_res.size()) - pass;
			g_summary = std::format("Self-test: {} passed, {} failed. Details below and in DeDDirtyTalk.log.", pass, fail);
			SKSE::log::info("{} self-test done: {} passed, {} failed -- S490", kTag, pass, fail);
			RE::SendHUDMessage::ShowHUDMessage(std::format("Dirty Talk self-test: {} passed, {} failed", pass, fail).c_str());
			g_step = -1;
			return;
		}
		}
	}
}
