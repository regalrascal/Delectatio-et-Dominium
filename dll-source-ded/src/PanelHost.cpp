#include "PCH.h"
#include "Skeleton.h"   // S458
#include "Utf8Safe.h"   // S380 A2
#include "PanelHost.h"
#include "ModuleBridge.h"   // S457 L4
#include "Director.h"       // S457 Director Mode
#include "Downed.h"         // S544: the settings store (gender.*)

#include <atomic>   // S363 F10
#include <chrono>
#include "ModuleRegistry.h"
#include "PanelFlags.h"
#include "EventPump.h"
#include "UIHost.h"
#include "Preview.h"
#include "MySettings.h"   // S519f

#include <algorithm>
#include <cctype>

#include <nlohmann/json.hpp>

namespace DeD
{
	namespace
	{
		using json = nlohmann::json;

		constexpr float kInteractRadius = 150.0f;   // same fallback range as the Baka DLL's pick (REV-61 tuning)
		constexpr int   kGenericMax     = 10;       // rules at or below this priority give way to the last place (3.3)

		// S378 (user: the menu was slow - four DeD power casts opened nothing): the pick chose a bandit the Downed test had
		// disabled (still in the cell, no 3D: Baka read its distance as 3.4e38 and refused). A disabled, deleted or
		// unloaded actor is never a target.
		bool Usable(RE::Actor* a)
		{
			if (!a) return false;
			if (!a->IsDisabled() && !a->IsDeleted() && a->Is3DLoaded()) return true;
			static std::uint32_t s_lastSkip = 0;   // once per actor in a row (the nearest scan sees it on every open)
			if (s_lastSkip != a->GetFormID()) {
				s_lastSkip = a->GetFormID();
				SKSE::log::info("[DeDService][PANEL] PICK skips {:08X}: disabled, deleted or not loaded (S378).", a->GetFormID());
			}
			return false;
		}

		RE::Actor* CrosshairActor()
		{
			auto* pick = RE::CrosshairPickData::GetSingleton();
			if (!pick) return nullptr;
			// VR fills a per-device array: read the headset slot. Flat uses index 0.
			const std::size_t idx = REL::Module::IsVR() ? static_cast<std::size_t>(RE::VR_DEVICE::kHeadset) : 0;
			if (auto ref = pick->targetActor[idx].get()) {
				if (auto* a = skyrim_cast<RE::Actor*>(ref.get()); Usable(a)) return a;
			}
			if (auto ref = pick->target[idx].get()) {
				if (auto* a = skyrim_cast<RE::Actor*>(ref.get()); Usable(a)) return a;
			}
			return nullptr;
		}

		// Nearest living non-player actor; bleedout counts as living (IsDead() is true for both).
		RE::Actor* NearestLivingActor(float a_radius)
		{
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto* cell   = player ? player->GetParentCell() : nullptr;
			if (!player || !cell) return nullptr;
			const auto origin = player->GetPosition();
			RE::Actor* best   = nullptr;
			float      bestSq = a_radius * a_radius;
			cell->ForEachReferenceInRange(origin, a_radius, [&](RE::TESObjectREFR* refr) -> RE::BSContainer::ForEachResult {
				auto* a = skyrim_cast<RE::Actor*>(refr);
				if (!Usable(a) || a->IsPlayerRef() || (a->IsDead() && !a->IsBleedingOut())) return RE::BSContainer::ForEachResult::kContinue;   // S378 Usable
				// S369 Y6: a follower / pet creature is never the fallback pick (a dog at your heels blocked the menu)
				if (a->IsPlayerTeammate() && !DeD::IsPerson(a)) return RE::BSContainer::ForEachResult::kContinue;   // S458
				const auto  p  = a->GetPosition();
				const float dx = p.x - origin.x, dy = p.y - origin.y, dz = p.z - origin.z;
				const float sq = dx * dx + dy * dy + dz * dz;
				if (sq < bestSq) { bestSq = sq; best = a; }
				return RE::BSContainer::ForEachResult::kContinue;
			});
			return best;
		}

		std::string Hex(std::uint32_t a_id) { return fmt::format("0x{:08X}", a_id); }

		// S369 W2 (user: the header target is a dropdown of the people nearby, with the player one click away): the
		// living, loaded actors within about 30 m, nearest first, at most 12 (the current target always included).
		constexpr float       kPickRadius = 2048.0f;
		constexpr std::size_t kPickMax    = 12;

		std::vector<RE::Actor*> NearbyActors(RE::Actor* a_target)
		{
			std::vector<std::pair<float, RE::Actor*>> v;
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto* pl     = RE::ProcessLists::GetSingleton();
			if (!player || !pl) return {};
			const auto origin = player->GetPosition();
			for (auto& h : pl->highActorHandles) {
				auto  ptr = h.get();
				auto* a   = ptr.get();
				if (!a || a->IsPlayerRef() || a->IsDisabled() || !a->Is3DLoaded() || (a->IsDead() && !a->IsBleedingOut())) continue;
				const float d = a->GetPosition().GetDistance(origin);
				if (d > kPickRadius && a != a_target) continue;
				v.emplace_back(a == a_target ? -1.0f : d, a);   // the target sorts first, so the cap never drops it
			}
			std::sort(v.begin(), v.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
			if (v.size() > kPickMax) v.resize(kPickMax);
			std::vector<RE::Actor*> out;
			for (const auto& [d, a] : v) out.push_back(a);
			if (a_target && out.size() > 1) {   // back in distance order, the target where it belongs
				std::sort(out.begin(), out.end(), [&](RE::Actor* x, RE::Actor* y) {
					return x->GetPosition().GetDistance(origin) < y->GetPosition().GetDistance(origin);
				});
			}
			return out;
		}

		// PanelFlags + the flags DeDService reads natively.
		std::vector<std::string> FlagsFor(RE::Actor* a_actor)
		{
			if (!a_actor) return {};
			auto flags = PanelFlags::GetSingleton().FlagsOf(a_actor->GetFormID());
			if (!DeD::IsPerson(a_actor)) flags.emplace_back("creature");   // S458 the skeleton rule
			if (a_actor->IsInCombat()) flags.emplace_back("in_combat");
			std::sort(flags.begin(), flags.end());
			flags.erase(std::unique(flags.begin(), flags.end()), flags.end());
			return flags;
		}

		bool HasFlag(const std::vector<std::string>& a_flags, std::string_view a_flag)
		{
			return std::find(a_flags.begin(), a_flags.end(), a_flag) != a_flags.end();
		}

		json ActorJson(RE::Actor* a_actor, const std::vector<std::string>& a_flags)
		{
			if (!a_actor) return nullptr;
			return json{ { "formId", Hex(a_actor->GetFormID()) }, { "name", a_actor->GetDisplayFullName() }, { "flags", a_flags } };
		}

		json ModuleJson(const ModuleSpec& a_m)
		{
			json out{ { "id", a_m.id }, { "name", a_m.name }, { "tagline", a_m.tagline }, { "order", a_m.order } };
			if (!a_m.home.empty()) out["home"] = json::parse(a_m.home, nullptr, false);   // S536: the start page
			if (!a_m.tour.empty()) out["tour"] = json::parse(a_m.tour, nullptr, false);         // S544: its guided tour
			if (!a_m.gender.empty()) out["gender"] = json::parse(a_m.gender, nullptr, false);   // S544: its gender settings
			return out;
		}

		// Parse a page payload; a non-object or unparsable payload becomes {} (logged by the caller).
		// S321 (REV-194 dogfood): Papyrus pools strings case-insensitively, so a JSON literal true / false built in
		// Papyrus can come back as True / False (a module's "main" arrived as "Main"). Outside string values,
		// lower-case the bare words true / false / null (None -> null) before parsing. Returns the repair count.
		int RepairBareWords(std::string& a_text)
		{
			int fixes = 0;
			bool inStr = false;
			for (std::size_t i = 0; i < a_text.size(); ++i) {
				const char c = a_text[i];
				if (inStr) {
					if (c == '\\') { ++i; continue; }
					if (c == '"') inStr = false;
					continue;
				}
				if (c == '"') { inStr = true; continue; }
				if (!std::isalpha(static_cast<unsigned char>(c))) continue;
				std::size_t k = i;
				while (k < a_text.size() && std::isalpha(static_cast<unsigned char>(a_text[k]))) ++k;
				std::string w = a_text.substr(i, k - i), low = w;
				for (auto& ch : low) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
				if (low == "none") low = "null";
				if ((low == "true" || low == "false" || low == "null") && w != low) {
					a_text.replace(i, k - i, low);
					++fixes;
					k = i + low.size();
				}
				i = k - 1;
			}
			return fixes;
		}

		json ParseObject(const std::string& a_text, bool& a_ok)
		{
			a_ok = false;
			std::string text = a_text;
			const int fixes = RepairBareWords(text);
			try {
				auto j = json::parse(text);
				if (j.is_object()) {
					a_ok = true;
					if (fixes) SKSE::log::info("[DeDService][PANEL] repaired {} Papyrus-cased true/false/null word(s) in a module message.", fixes);
					return j;
				}
				SKSE::log::warn("[DeDService][PANEL] JSON is valid but not an object.");
			} catch (const std::exception& e) {
				SKSE::log::warn("[DeDService][PANEL] JSON parse error: {}", e.what());
			}
			return json::object();
		}

		std::string Join(const std::vector<std::string>& a_v)
		{
			std::string out;
			for (const auto& x : a_v) { if (!out.empty()) out += ','; out += x; }
			return out;
		}

		std::string Short(const std::string& a_s) { return a_s.size() > 200 ? a_s.substr(0, 200) + "..." : a_s; }
	}

	PanelHost& PanelHost::GetSingleton()
	{
		static PanelHost s;
		return s;
	}

	namespace
	{
		std::atomic<std::int64_t> g_powerOpenMs{ 0 };   // S363 F10: the last native power open (steady clock, ms)

		std::int64_t NowMs()
		{
			return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
		}
	}

	void PanelHost::NotePowerOpen() { g_powerOpenMs = NowMs(); }

	bool PanelHost::PowerOpenedRecently(float a_seconds)
	{
		const auto at = g_powerOpenMs.load();
		return at != 0 && NowMs() - at < static_cast<std::int64_t>(a_seconds * 1000.0f);
	}

	const std::vector<std::string>& PanelHost::Listeners()
	{
		static const std::vector<std::string> l{ "ded_req", "ded_act", "ded_set", "ded_close", "ded_view", "ded_retarget",   // S369 W2
			"ded_ready",     // S373 Z3
			"ded_director" };   // S457 Director Mode
		return l;
	}

	RE::Actor* PanelHost::PickTarget()
	{
		auto*      player = RE::PlayerCharacter::GetSingleton();
		RE::Actor* t      = CrosshairActor();
		if (!t || t == player) t = NearestLivingActor(kInteractRadius);
		if (t == player) t = nullptr;
		return t;
	}

	bool PanelHost::Open(RE::Actor* a_caster, RE::Actor* a_target, std::uint32_t a_flags)
	{
		if (!UIHost::GetSingleton().HasView(kModule, kView)) {
			SKSE::log::warn("[DeDService][PANEL] open refused -- the panel view is not available (page missing or Magelight unavailable).");
			return false;
		}
		auto* player = RE::PlayerCharacter::GetSingleton();
		RE::Actor* caster = a_caster ? a_caster : player;
		RE::Actor* target = (a_flags & DeDUI::kPanelTargetGiven) ? a_target : PickTarget();
		const bool skipClaims = (a_flags & DeDUI::kPanelSkipClaims) != 0;
		const auto tFlags = FlagsFor(target);
		const auto cFlags = FlagsFor(caster);

		// Every installed module's rules, highest priority first (ties: rail order).
		struct Cand { const ModuleSpec* m; const PanelRule* r; };
		const auto& reg = ModuleRegistry::GetSingleton();
		const auto  mods = reg.Modules();   // copy; pointers below point into it
		std::vector<Cand> cands;
		for (const auto& m : mods) {
			if (!m.hasPanel) continue;
			for (const auto& r : m.rules) {
				if (skipClaims && r.action == "claim") continue;
				cands.push_back({ &m, &r });
			}
		}
		std::stable_sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) { return a.r->priority > b.r->priority; });

		const Cand* hit = nullptr;
		for (const auto& c : cands) {
			const auto& r = *c.r;
			if (r.target == "any" && !target) continue;
			if (r.target == "none" && target) continue;
			bool ok = true;
			for (const auto& [key, want] : r.conds) {
				const bool isTarget = key.rfind("target.", 0) == 0;
				const auto flag     = key.substr(7);
				const bool have     = isTarget ? (target && HasFlag(tFlags, flag)) : HasFlag(cFlags, flag);
				if (have != want) { ok = false; break; }
			}
			if (ok) { hit = &c; break; }
		}

		const std::string cls = target ? "target" : "notarget";
		std::string module, tab, mode, ruleDesc;
		bool pause = true;
		if (hit) {
			const auto& r = *hit->r;
			ruleDesc = fmt::format("{} rule {} ({})", hit->m->id, r.priority, r.action);
			if (r.action == "claim") {
				SKSE::log::info("[DeDService][PANEL] open: {} -> CLAIM '{}' (target {}).", ruleDesc, r.event, target ? Hex(target->GetFormID()) : "none");
				{
					std::lock_guard lk(m_mx);
					m_target = target ? target->GetFormID() : 0;
					m_tab.clear(); m_mode = "claim";
				}
				Dispatch(hit->m->id, "claim", utf8safe::Dump(json{ { "event", r.event }, { "caster", Hex(caster->GetFormID()) } }));
				return false;
			}
			if (r.action == "refuse") {
				SKSE::log::info("[DeDService][PANEL] open: {} -> REFUSED '{}' (target {}, flags [{}]).", ruleDesc, r.event,
					target ? Hex(target->GetFormID()) : "none", Join(tFlags));
				return false;
			}
			module = hit->m->id; tab = r.tab; mode = r.mode; pause = r.pause;
			if (r.priority <= kGenericMax) {
				std::lock_guard lk(m_mx);
				const auto it = m_last.find(cls);
				if (it != m_last.end() && reg.IsInstalled(it->second.module)) {
					if (it->second.module != module || !it->second.tab.empty()) tab = it->second.tab;
					module = it->second.module;
					ruleDesc += fmt::format(" -> last place {}/{}", module, tab);
				}
			}
		} else {
			// No rule matched: the last place for this context class (D-P1), else the first module in the rail.
			std::lock_guard lk(m_mx);
			const auto it = m_last.find(cls);
			if (it != m_last.end() && reg.IsInstalled(it->second.module)) {
				module = it->second.module; tab = it->second.tab; ruleDesc = "no rule -> last place";
			} else {
				for (const auto& m : mods) {
					if (m.hasPanel) { module = m.id; break; }
				}
				ruleDesc = "no rule -> first module";
			}
			mode = target ? "interact" : "notarget";
		}
		if (module.empty()) {
			SKSE::log::warn("[DeDService][PANEL] open refused -- no installed module has a panel section.");
			return false;
		}
		if (skipClaims) ruleDesc += " (claims skipped)";
		return Show(module, tab, mode, pause, ruleDesc, caster, target);
	}

	bool PanelHost::OpenAt(const std::string& a_module, const std::string& a_tab, const std::string& a_mode,
		RE::Actor* a_caster, RE::Actor* a_target, bool a_pause)
	{
		if (!UIHost::GetSingleton().HasView(kModule, kView) || !ModuleRegistry::GetSingleton().IsInstalled(a_module)) {
			SKSE::log::warn("[DeDService][PANEL] open-at {}/{} refused -- panel or module unavailable.", a_module, a_mode);
			return false;
		}
		auto* caster = a_caster ? a_caster : RE::PlayerCharacter::GetSingleton();
		return Show(a_module, a_tab, a_mode, a_pause, "opened by " + a_module, caster, a_target);
	}

	bool PanelHost::Show(const std::string& a_module, const std::string& a_tab, const std::string& a_mode, bool a_pause,
		const std::string& a_why, RE::Actor* a_caster, RE::Actor* a_target)
	{
		const auto& reg  = ModuleRegistry::GetSingleton();
		const auto  mods = reg.Modules();
		const auto tFlags = FlagsFor(a_target);
		const auto cFlags = FlagsFor(a_caster);
		json ctx;
		ctx["v"]      = 1;
		{
			std::lock_guard lk(m_mx);
			ctx["session"] = ++m_session;   // S373 Z2: a context sent again carries the same number
		}
		ctx["route"]  = { { "module", a_module }, { "tab", a_tab }, { "mode", a_mode }, { "pause", a_pause }, { "why", a_why } };
		ctx["target"] = ActorJson(a_target, tFlags);
		ctx["caster"] = ActorJson(a_caster, cFlags);
		ctx["isVR"]   = REL::Module::IsVR();
		{   // S369 W2: the header's target picker
			json nearby = json::array();
			for (auto* a : NearbyActors(a_target)) nearby.push_back(ActorJson(a, FlagsFor(a)));
			ctx["nearby"] = nearby;
			auto* player  = RE::PlayerCharacter::GetSingleton();
			ctx["player"] = ActorJson(player, FlagsFor(player));
		}
		json installed = json::array(), absent = json::array();
		for (const auto& m : mods) {
			if (m.hasPanel) installed.push_back(ModuleJson(m));
		}
		for (const auto& m : reg.Absent()) absent.push_back(ModuleJson(m));
		ctx["modules"] = installed;
		ctx["absent"]  = absent;
		ctx["director"] = Director::CtxBlock();   // S457: {"on"} = the Director button shows
		{   // S544: the gender filter's choice (-1 = never used) and the installed modules it has not reached yet (added later)
			auto& store = Downed::GetSingleton();
			json fresh = json::array();
			const int choice = static_cast<int>(std::lround(store.GetSetting("gender.choice", -1.0f)));
			if (choice >= 0)
				for (const auto& m : mods)
					if (m.hasPanel && !m.gender.empty() && store.GetSetting("gender.seen." + m.id, 0.0f) < 0.5f) fresh.push_back(m.id);
			ctx["gender"] = { { "choice", choice }, { "fresh", fresh } };
		}

		bool wasOpen = false;   // S514
		{
			std::lock_guard lk(m_mx);
			wasOpen = m_open;
			if (m_open) SKSE::log::info("[DeDService][PANEL] re-open while open -- the page takes the new context.");
			m_module = a_module; m_tab = a_tab; m_mode = a_mode;
			m_target = a_target ? a_target->GetFormID() : 0;
			m_pause  = a_pause;
			m_visited.clear();
			m_ctxJson = utf8safe::Dump(ctx);
		}
		if (!UIHost::GetSingleton().OpenPanelView(a_pause, utf8safe::Dump(ctx))) {
			const bool stillOpen = wasOpen && UIHost::GetSingleton().IsOpen(kModule, kView);   // S514 (outside m_mx)
			std::lock_guard lk(m_mx);
			if (stillOpen) {   // S514: never mark an open panel closed
				SKSE::log::warn("[DeDService][PANEL] open: {} -> refused as a re-open; the panel stays open and can be closed (S514).", a_why);
				return true;
			}
			SKSE::log::warn("[DeDService][PANEL] open: {} -> UI mode not granted (another menu holds the cursor) -- nothing opened.", a_why);
			m_open = false;
			return false;
		}
		{
			std::lock_guard lk(m_mx);
			m_open = true;
		}
		SKSE::log::info("[DeDService][PANEL] OPEN {}/{} mode {} pause {} -- {}; target {} [{}], caster [{}].", a_module, a_tab, a_mode, a_pause,
			a_why, a_target ? fmt::format("{} {}", a_target->GetDisplayFullName(), Hex(a_target->GetFormID())) : "none",
			Join(tFlags), Join(cFlags));
		return true;
	}

	// S373 Z2 / Z3: the page lost (or never got) this opening's context - send it again. The page keeps its state
	// when the session number is the one it already shows, and asks for its section if it has nothing yet.
	void PanelHost::ResendContext(const char* a_why)
	{
		std::string   ctx;
		std::uint32_t session = 0;
		{
			std::lock_guard lk(m_mx);
			if (!m_open || m_ctxJson.empty()) return;
			ctx     = m_ctxJson;
			session = m_session;
		}
		SKSE::log::info("[DeDService][PANEL] context sent again ({}) -- session {} (S373 Z2).", a_why, session);
		UIHost::GetSingleton().Interop(kModule, kView, "dedOpen", ctx);
	}

	bool PanelHost::IsOpen() const
	{
		std::lock_guard lk(m_mx);
		return m_open;
	}

	bool PanelHost::Close(const char* a_module)
	{
		if (!a_module || !IsOpen()) return false;
		EndSession("closed by module", a_module, true, utf8safe::Dump(json{ { "reason", "module" } }));
		return true;
	}

	bool PanelHost::SetHandler(const char* a_module, DeDUI::PanelFn a_fn, void* a_user)
	{
		if (!a_module || !ModuleRegistry::GetSingleton().IsInstalled(a_module)) return false;
		if (ModuleBridge::Serves(a_module)) {
			SKSE::log::info("[DeDService][PANEL] panel handler for '{}' from another DLL refused -- the framework bridge serves "
				"this module (descriptor panelScript) (S457 L4).", a_module);
			return false;
		}
		return SetHandlerOwn(a_module, a_fn, a_user);
	}

	bool PanelHost::SetHandlerOwn(const char* a_module, DeDUI::PanelFn a_fn, void* a_user)
	{
		if (!a_module || !ModuleRegistry::GetSingleton().IsInstalled(a_module)) return false;
		std::lock_guard lk(m_mx);
		m_handlers[a_module] = Handler{ a_fn, a_user };
		SKSE::log::info("[DeDService][PANEL] panel handler set for module '{}'.", a_module);
		return true;
	}

	bool PanelHost::Push(const char* a_module, const char* a_json)
	{
		if (!a_module || !a_json || !ModuleRegistry::GetSingleton().IsInstalled(a_module)) return false;
		bool ok = false;
		auto j = ParseObject(a_json, ok);
		if (!ok) {
			SKSE::log::warn("[DeDService][PANEL] push from '{}' refused -- not a JSON object: {}", a_module, Short(a_json));
			return false;
		}
		if (!j.contains("module")) j["module"] = a_module;
		SKSE::log::info("[DeDService][PANEL] push {} -> page ({} B).", a_module, std::string(a_json).size());
		return UIHost::GetSingleton().Interop(kModule, kView, "dedData", utf8safe::Dump(j));
	}

	bool PanelHost::SettingResult(const char* a_module, const char* a_json)
	{
		if (!a_module || !a_json || !ModuleRegistry::GetSingleton().IsInstalled(a_module)) return false;
		bool ok = false;
		auto j = ParseObject(a_json, ok);
		if (!ok) {
			SKSE::log::warn("[DeDService][PANEL] setting result from '{}' refused -- not a JSON object.", a_module);
			return false;
		}
		if (!j.contains("module")) j["module"] = a_module;
		SKSE::log::info("[DeDService][PANEL] setting result {} key {} ok {}.", a_module, j.value("key", std::string{ "?" }), j.value("ok", false));
		return UIHost::GetSingleton().Interop(kModule, kView, "dedSetting", utf8safe::Dump(j));
	}

	void PanelHost::Dispatch(const std::string& a_module, const std::string& a_kind, const std::string& a_dataJson)
	{
		Handler h;
		std::uint32_t target = 0;
		json route;
		{
			std::lock_guard lk(m_mx);
			const auto it = m_handlers.find(a_module);
			if (it != m_handlers.end()) h = it->second;
			target = m_target;
			route  = { { "tab", m_tab }, { "mode", m_mode } };
		}
		bool ok = false;
		json data = ParseObject(a_dataJson, ok);
		json msg{ { "type", a_kind }, { "module", a_module }, { "target", Hex(target) }, { "data", data }, { "route", route } };
		const auto text = utf8safe::Dump(msg);
		if (h.fn) {
			SKSE::log::info("[DeDService][PANEL] {} -> {} (handler): {}", a_kind, a_module, Short(text));
			h.fn(a_module.c_str(), a_kind.c_str(), text.c_str(), target, h.user);
			return;
		}
		RE::TESForm* sender = target ? RE::TESForm::LookupByID(target) : nullptr;
		const auto   event  = "DeD_Panel_" + a_module;
		SKSE::log::info("[DeDService][PANEL] {} -> {} (ModEvent {}): {}", a_kind, a_module, event, Short(text));
		if (a_kind == "claim" || a_kind == "req") {
			// S320 (REV-193 dogfood): a module with no panel handler gets a ModEvent; if nothing in that module
			// listens, the press is silently lost. Say so, so the next silent failure is one grep away.
			SKSE::log::warn("[DeDService][PANEL] no panel handler is set for '{}' - the {} went out as a ModEvent only; if "
				"nothing happens, that module never registered its handler.", a_module, a_kind);
		}
		EventPump::Emit(event, sender, 0.0f, text);
	}

	// S519f My settings: a kept setting replayed through the page's own route - DeD_MCM for "settingsVia": "mcm" modules,
	// else the module's handler or its DeD_Panel_<module> ModEvent - as {"module", "key", "value"}.
	void PanelHost::ReplaySetting(const std::string& a_module, const std::string& a_key, const std::string& a_valueJson)
	{
		const auto* spec = ModuleRegistry::GetSingleton().FindUnsafe(a_module);
		if (spec && spec->settingsVia == "mcm") {
			DispatchToMcm(a_module, "set", a_key, a_valueJson);
			return;
		}
		json v = json::parse(a_valueJson, nullptr, false);
		if (v.is_discarded()) v = a_valueJson;
		Dispatch(a_module, "set", utf8safe::Dump(json{ { "module", a_module }, { "key", a_key }, { "value", v } }));
	}

	// Phase 3 (S323): DeD_MCM.PanelSettingsMsg(kind, module, key, value) on the MCM quest (DeD_Framework.esp 0x800).
	// value is the raw JSON text of the setting's new value ("" for a request). Answers come back through the
	// DeDService.PanelPush / PanelSettingResult natives.
	void PanelHost::DispatchToMcm(const std::string& a_module, const std::string& a_kind, const std::string& key, const std::string& value)
	{
		auto* vm   = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		auto* dh   = RE::TESDataHandler::GetSingleton();
		auto* mcm  = dh ? dh->LookupForm<RE::TESQuest>(0x800, "DeD_Framework.esp") : nullptr;
		SKSE::log::info("[DeDService][PANEL] settings {} -> {} (DeD_MCM) key '{}'.", a_kind, a_module, key);
		if (!vm || !mcm) { SKSE::log::error("[DeDService][PANEL] settings: VM or DeD_MCM quest unavailable."); return; }
		auto* policy = vm->GetObjectHandlePolicy();
		const RE::VMHandle handle = policy->GetHandleForObject(RE::FormType::Quest, mcm);
		if (handle == policy->EmptyHandle()) { SKSE::log::error("[DeDService][PANEL] settings: DeD_MCM handle invalid."); return; }
		auto* args = RE::MakeFunctionArguments(RE::BSFixedString(a_kind.c_str()), RE::BSFixedString(a_module.c_str()),
			RE::BSFixedString(key.c_str()), RE::BSFixedString(value.c_str()));
		RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
		vm->DispatchMethodCall(handle, RE::BSFixedString("DeD_MCM"), RE::BSFixedString("PanelSettingsMsg"), args, cb);
		delete args;
	}

	void PanelHost::EndSession(const char* a_why, const std::string& a_except, bool a_hide, const std::string& a_reasonJson)
	{
		std::set<std::string> visited;
		{
			std::lock_guard lk(m_mx);
			if (!m_open) return;
			m_open  = false;
			visited = m_visited;
			m_visited.clear();
		}
		Preview::GetSingleton().CloseAll(a_why);   // T2: a live view is closed before its page goes away
		if (a_hide) UIHost::GetSingleton().CloseView(kModule, kView);
		SKSE::log::info("[DeDService][PANEL] closed ({}); visited [{}].", a_why, Join(std::vector<std::string>(visited.begin(), visited.end())));
		for (const auto& m : visited) {
			if (m != a_except) Dispatch(m, "closed", a_reasonJson);
		}
	}

	void PanelHost::OnPage(const std::string& a_listener, const std::string& a_payload)
	{
		if (a_listener == "ded_view") {   // T2 (S330): the live preview pane talks to the Phantasm client directly
			Preview::GetSingleton().OnPage(a_payload);
			return;
		}
		if (a_listener == "ded_director") {   // S457 Director Mode: the engine has its own protocol (Director.cpp)
			Director::OnPage(a_payload);
			return;
		}
		if (a_listener == "ded_ready") {   // S373 Z3: the page's listeners are up (a fresh load or a reload)
			SKSE::log::info("[DeDService][PANEL] page ready (its listeners are up); panel open {} (S373 Z3).", IsOpen());
			ResendContext("the page says it is ready");
			return;
		}
		bool ok = false;
		const auto p = ParseObject(a_payload, ok);
		if (!ok && a_listener != "ded_close") {
			SKSE::log::warn("[DeDService][PANEL] page {} ignored -- payload is not a JSON object: {}", a_listener, Short(a_payload));
			return;
		}
		if (a_listener == "ded_close") {
			EndSession("page", std::string{}, true, utf8safe::Dump(json{ { "reason", "page" } }));
			return;
		}
		if (a_listener == "ded_retarget") {   // S369 W2: the menu on someone else, or on the player ("" = no target)
			Retarget(p.value("formId", std::string{}), p.value("module", std::string{}), p.value("tab", std::string{}));
			return;
		}
		const auto module = p.value("module", std::string{});
		if (module.empty() || !ModuleRegistry::GetSingleton().IsInstalled(module)) {
			SKSE::log::warn("[DeDService][PANEL] page {} ignored -- unknown module '{}'.", a_listener, module);
			return;
		}
		if (a_listener == "ded_req" && p.value("section", std::string{ "main" }) != "settings") {
			std::lock_guard lk(m_mx);
			m_module = module;
			m_tab    = p.value("tab", std::string{});
			m_visited.insert(module);
			m_last[m_target ? "target" : "notarget"] = Place{ m_module, m_tab };
		}
		const std::string kind = a_listener == "ded_req" ? "req" : a_listener == "ded_act" ? "act" : "set";
		// Phase 3 (S323): a module whose descriptor says "settingsVia": "mcm" has its Settings served by the framework's
		// DeD_MCM script (the MCM rows' own keys, ranges and side effects), not by the module's handler.
		const bool settingsMsg = (kind == "req" && p.value("section", std::string{}) == "settings") || kind == "set";
		if (settingsMsg && kind == "set") {
			// S519f My settings: the two framework rows are answered here; every other change is also kept in the file
			const auto key = p.value("key", std::string{});
			if (MySettings::HandleRow(module, key)) {
				SettingResult(module.c_str(), utf8safe::Dump(json{ { "key", key }, { "value", p.contains("value") ? p["value"] : json{} }, { "ok", true } }).c_str());
				return;
			}
			// S544: the modules the gender filter has reached (the page sends their ids after a change); not one of "my settings"
			if (module == "framework" && key == "fw.genderseen") {
				std::string ids;
				if (p.contains("value") && p["value"].is_array())
					for (const auto& id : p["value"])
						if (id.is_string() && ModuleRegistry::GetSingleton().IsInstalled(id.get<std::string>())) {
							Downed::GetSingleton().SetSetting("gender.seen." + id.get<std::string>(), 1.0f);
							ids += (ids.empty() ? "" : ", ") + id.get<std::string>();
						}
				SKSE::log::info("[DeD] gender: the choice for every module has reached {} -- S544", ids.empty() ? std::string("no module") : ids);
				return;
			}
			MySettings::Record(module, key, p.contains("value") ? utf8safe::Dump(p["value"]) : std::string{});
		}
		if (settingsMsg) {
			const auto* spec = ModuleRegistry::GetSingleton().FindUnsafe(module);
			if (spec && spec->settingsVia == "mcm") {
				DispatchToMcm(module, kind, p.value("key", std::string{}), p.contains("value") ? utf8safe::Dump(p["value"]) : std::string{});
				return;
			}
		}
		// An action that ends the panel: every OTHER visited module hears "closed" first, then the owner gets the act.
		if (a_listener == "ded_act" && !p.value("stay", false)) {
			EndSession("action", module, true, utf8safe::Dump(json{ { "reason", "other_module_action" } }));
		}
		Dispatch(module, kind, a_payload);
	}

	// S369 W2: re-open the panel on the picked actor in the module and tab the player is on. Every module visited this
	// opening hears "closed" (reason "retarget") first, so a module that captured the old target (GS Poses' session,
	// Baka's menu mode, a SlaveTats queue) lets it go; the live preview closes too. Runs on the game thread.
	void PanelHost::Retarget(const std::string& a_formId, const std::string& a_module, const std::string& a_tab)
	{
		SKSE::GetTaskInterface()->AddTask([this, a_formId, a_module, a_tab]() {
			RE::Actor* target = nullptr;
			if (!a_formId.empty()) {
				const auto id = static_cast<RE::FormID>(std::strtoul(a_formId.c_str(), nullptr, 16));
				target = id ? RE::TESForm::LookupByID<RE::Actor>(id) : nullptr;
				if (!target || target->IsDisabled() || !target->Is3DLoaded() || (target->IsDead() && !target->IsBleedingOut())) {
					SKSE::log::warn("[DeDService][PANEL] RETARGET refused -- {} is gone, dead or not loaded (S369 W2).", a_formId);
					return;
				}
			}
			std::string module;
			std::set<std::string> visited;
			bool pause = true;
			{
				std::lock_guard lk(m_mx);
				if (!m_open) {
					SKSE::log::info("[DeDService][PANEL] RETARGET ignored -- the panel is closed (S369 W2).");
					return;
				}
				module  = ModuleRegistry::GetSingleton().IsInstalled(a_module) ? a_module : m_module;
				visited = m_visited;
				pause   = m_pause;
			}
			Preview::GetSingleton().CloseAll("retarget");
			const auto reason = utf8safe::Dump(json{ { "reason", "retarget" } });
			for (const auto& m : visited) Dispatch(m, "closed", reason);
			SKSE::log::info("[DeDService][PANEL] RETARGET -> {} in {}/{} ({} module(s) told) (S369 W2).",
				target ? fmt::format("{} {}", target->GetDisplayFullName(), Hex(target->GetFormID())) : std::string("the player (no target)"),
				module, a_tab, visited.size());
			Show(module, a_tab, target ? "interact" : "notarget", pause, "retarget (the header picker)", RE::PlayerCharacter::GetSingleton(), target);
		});
	}

	void PanelHost::OnClosed(int a_reason)
	{
		EndSession("player/host", std::string{}, false, utf8safe::Dump(json{ { "reason", a_reason } }));
	}
}
