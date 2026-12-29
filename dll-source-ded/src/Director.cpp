// S457 Director Mode engine (see Director.h; spec docs/specs/ded-director-mode-spec.md). ASCII only.
#include "PCH.h"
#include "Skeleton.h"   // S458
#include "Director.h"
#include "ModuleRegistry.h"
#include "PanelFlags.h"
#include "PanelHost.h"
#include "UIHost.h"
#include "Utf8Safe.h"
#include "VmGuard.h"   // S574

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

#undef GetObject   // wingdi.h macro, hides BSScript::Variable::GetObject

namespace DeD::Director
{
	namespace
	{
		using json = nlohmann::json;

		// One directable action, from a module descriptor's "director" block.
		struct Entry
		{
			std::string              id;          // "<module>.<action>"
			std::string              module, group, label;
			std::string              action;      // the SkyrimNet action name (Lane A)
			std::string              fn, script, plugin;   // the executor (Lane B)
			std::uint32_t            quest = 0;   // the executor quest's local form id in plugin
			std::string              subject = "npc";      // "npc" | "npc_or_player"
			std::string              target  = "none";     // "none" | "required"
			std::string              targetArg = "akTarget";
			std::vector<std::string> subjectKinds{ "npc" };
			std::vector<std::string> targetKinds{ "player", "npc" };
			bool                     allowInScene = false;   // the target may be in a scene (rescue / stop actions)
			std::string              lane;        // "B" = always the executor (e.g. an action shipped disabled)
			// S468: the list's categories, the downed actions and the Director's own down
			bool                     downed = false;        // needs a downed target (the page hides it unless included)
			bool                     noDownFirst = false;   // a downed action that is never preceded by a down (Help Up)
			bool                     directorOnly = false;  // not a SkyrimNet action: no registry check, the executor only
			bool                     downer = false;        // the Director's down (subject = who goes down)
			std::string              event;                 // S486: a module with no quest: this ModEvent instead (lane B)
		};

		struct Cfg
		{
			bool                     on = true;
			float                    leadSec = 1.5f;
			std::vector<std::string> presets = std::vector<std::string>(6);
		};

		std::mutex                   g_mx;
		Cfg                          g_cfg;
		std::map<std::string, bool>  g_registered;   // action -> SkyrimNet has it (the last open's answers)
		std::deque<json>             g_last;         // the last five directions (memory only, never the cosave)

		// S467 (S466 D1 / D3): each executed direction, for the modules' action gates (DirectorDirected / DirectorHolds).
		struct Mark
		{
			std::uint32_t                         s = 0, t = 0;
			std::chrono::steady_clock::time_point at;
		};
		std::deque<Mark>          g_marks;
		constexpr auto            kDirectedFor = std::chrono::seconds(3);    // the directed action's own executor
		constexpr auto            kHoldFor     = std::chrono::seconds(15);   // nothing else starts on the pair (S467b: 15 s)
		void Prune(std::chrono::steady_clock::time_point a_now)
		{
			while (!g_marks.empty() && a_now - g_marks.front().at > kHoldFor) g_marks.pop_front();
		}
		std::string                  g_status;       // the last status line
		std::atomic<std::uint32_t>   g_session{ 0 }; // raised at each load: answers from before it are dropped
		std::atomic<std::uint32_t>   g_openSeq{ 0 };

		constexpr float       kRadius     = 2048.0f;   // about 30 m, the header picker's range
		constexpr std::size_t kMaxActors  = 20;
		constexpr float       kNameRadius = 4000.0f;   // SkyrimNet's FindActorByName range (Lane A resolves names)
		constexpr std::size_t kIntentMax  = 200;

		std::string Hex(std::uint32_t a_id) { return fmt::format("0x{:08X}", a_id); }

		std::string Lower(std::string a_s)
		{
			for (auto& c : a_s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			return a_s;
		}

		// Printable ASCII only, trimmed, at most a_max characters (the intention reaches the LLM, not the screen).
		std::string CleanText(const std::string& a_s, std::size_t a_max)
		{
			std::string o;
			for (const char c : a_s) {
				const auto u = static_cast<unsigned char>(c);
				if (u >= 0x20 && u < 0x7F) o += c;
			}
			const auto b = o.find_first_not_of(' ');
			if (b == std::string::npos) return {};
			o = o.substr(b, o.find_last_not_of(' ') - b + 1);
			if (o.size() > a_max) o.resize(a_max);
			return o;
		}

		std::string NameOf(RE::Actor* a_actor)
		{
			if (!a_actor) return "Someone";
			const char* n = a_actor->GetDisplayFullName();
			return n && *n ? std::string(n) : std::string("Someone");
		}

		// ---- script engine calls: the answer is copied on the VM thread and handled in a game-thread task ----
		struct Val
		{
			bool        b = false;
			int         i = 0;
			float       f = 0.0f;
			bool        isFloat = false;
			std::string s;
			bool        none = true;
		};
		using Done = std::function<void(const Val&)>;

		class Reply final : public RE::BSScript::IStackCallbackFunctor
		{
		public:
			explicit Reply(Done a_done) : m_done(std::move(a_done)), m_session(g_session.load()) {}
			void operator()(RE::BSScript::Variable a_r) override
			{
				Val v;
				if (a_r.IsBool()) { v.b = a_r.GetBool(); v.i = v.b ? 1 : 0; v.none = false; }
				else if (a_r.IsInt()) { v.i = a_r.GetSInt(); v.b = v.i != 0; v.none = false; }
				else if (a_r.IsFloat()) { v.f = a_r.GetFloat(); v.isFloat = true; v.none = false; }
				else if (a_r.IsString()) { v.s = std::string(a_r.GetString()); v.none = false; }
				auto fn = m_done;
				const auto s = m_session;
				if (auto* t = SKSE::GetTaskInterface()) t->AddTask([fn, v, s]() { if (s == g_session.load() && fn) fn(v); });
			}
			void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&) override {}

		private:
			Done          m_done;
			std::uint32_t m_session;
		};

		template <class... Args>
		bool CallStatic(const char* a_class, const char* a_fn, Done a_done, Args... a_args)
		{
			auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
			if (!vm || DeDVm::StaticMissing(a_class, a_fn)) return false;   // S574
			RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb{ new Reply(std::move(a_done)) };
			auto*      args = RE::MakeFunctionArguments(std::move(a_args)...);
			const bool ok   = vm->DispatchStaticCall(a_class, a_fn, args, cb);
			delete args;
			if (!ok) SKSE::log::warn("[DeDService][DIRECTOR] call {}.{} refused by the script engine.", a_class, a_fn);
			return ok;
		}

		// ---- the catalog (every installed module's "director" block) ----
		std::vector<Entry> Catalog()
		{
			std::vector<Entry> out;
			auto mods = ModuleRegistry::GetSingleton().Modules();
			std::stable_sort(mods.begin(), mods.end(), [](const ModuleSpec& a, const ModuleSpec& b) { return a.order < b.order; });
			for (const auto& m : mods) {
				if (m.director.empty()) continue;
				try {
					const auto d = json::parse(m.director);
					const auto group = d.value("group", m.name);
					const auto ex    = d.value("executor", json::object());
					for (const auto& a : d.value("actions", json::array())) {
						Entry e;
						e.action = a.value("action", std::string{});
						if (e.action.empty()) continue;
						e.module = m.id;
						e.group  = a.value("category", a.value("group", group));   // S468: the category heads the list (else the group)
						e.id     = m.id + "." + e.action;
						e.label  = a.value("label", e.action);
						e.fn     = a.value("fn", std::string{});
						e.script = a.value("script", ex.value("script", std::string{}));
						e.plugin = a.value("plugin", ex.value("plugin", std::string{}));
						e.quest  = static_cast<std::uint32_t>(std::strtoul(a.value("quest", ex.value("quest", std::string{ "0" })).c_str(), nullptr, 16));
						e.subject   = a.value("subject", std::string{ "npc" });
						e.target    = a.value("target", std::string{ "none" });
						e.targetArg = a.value("targetArg", std::string{ "akTarget" });
						if (a.contains("subjectKinds")) e.subjectKinds = a["subjectKinds"].get<std::vector<std::string>>();
						if (a.contains("targetKinds")) e.targetKinds = a["targetKinds"].get<std::vector<std::string>>();
						if (e.subject == "npc_or_player" && std::find(e.subjectKinds.begin(), e.subjectKinds.end(), "player") == e.subjectKinds.end())
							e.subjectKinds.push_back("player");
						e.allowInScene = a.value("allowInScene", false);
						e.lane         = a.value("lane", std::string{});
						e.downed       = a.value("downed", false);        // S468
						e.noDownFirst  = a.value("noDownFirst", false);
						e.directorOnly = a.value("directorOnly", false);
						e.downer       = a.value("downer", false);
						e.event        = a.value("event", std::string{});   // S486
						if (!e.event.empty()) e.directorOnly = true;
						if (e.directorOnly || e.downer) e.lane = "B";
						out.push_back(std::move(e));
					}
				} catch (const std::exception& ex) {
					SKSE::log::warn("[DeDService][DIRECTOR] module '{}': the director block is unreadable ({}) -- skipped.", m.id, ex.what());
				}
			}
			return out;
		}

		const Entry* Find(const std::vector<Entry>& a_cat, const std::string& a_id)
		{
			for (const auto& e : a_cat) {
				if (e.id == a_id) return &e;
			}
			for (const auto& e : a_cat) {   // the test fire names the SkyrimNet action
				if (Lower(e.action) == Lower(a_id)) return &e;
			}
			return nullptr;
		}

		// ---- the people ----
		bool Present(RE::Actor* a)
		{
			if (!a || a->IsDisabled() || a->IsDeleted() || !a->Is3DLoaded()) return false;
			return !a->IsDead() || a->IsBleedingOut();   // bleedout counts as living (DeD Defeat's downed)
		}

		std::string KindOf(RE::Actor* a)
		{
			if (a->IsPlayerRef()) return "player";
			return DeD::IsPerson(a) ? "npc" : "creature";   // S458 the skeleton rule
		}

		std::vector<std::string> FlagsOf(RE::Actor* a)
		{
			auto f = PanelFlags::GetSingleton().FlagsOf(a->GetFormID());
			if (!DeD::IsPerson(a)) f.emplace_back("creature");   // S458
			if (a->IsInCombat()) f.emplace_back("in_combat");
			auto* base = a->GetActorBase();
			f.emplace_back(base && base->GetSex() == RE::SEX::kFemale ? "female" : "male");
			std::sort(f.begin(), f.end());
			f.erase(std::unique(f.begin(), f.end()), f.end());
			return f;
		}

		bool Has(const std::vector<std::string>& a_v, std::string_view a_x) { return std::find(a_v.begin(), a_v.end(), a_x) != a_v.end(); }

		// Living, loaded, non-child actors within about 30 m, nearest first, at most 20. Children are never listed.
		std::vector<RE::Actor*> Nearby()
		{
			std::vector<std::pair<float, RE::Actor*>> v;
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto* pl     = RE::ProcessLists::GetSingleton();
			if (!player || !pl) return {};
			const auto origin = player->GetPosition();
			for (auto& h : pl->highActorHandles) {
				auto  ptr = h.get();
				auto* a   = ptr.get();
				if (!a || a->IsPlayerRef() || !Present(a) || a->IsChild()) continue;
				const float d = a->GetPosition().GetDistance(origin);
				if (d <= kRadius) v.emplace_back(d, a);
			}
			std::sort(v.begin(), v.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
			if (v.size() > kMaxActors) v.resize(kMaxActors);
			std::vector<RE::Actor*> out;
			for (const auto& [d, a] : v) out.push_back(a);
			return out;
		}

		json ActorJson(RE::Actor* a)
		{
			return json{ { "formId", Hex(a->GetFormID()) }, { "name", NameOf(a) }, { "kind", KindOf(a) }, { "flags", FlagsOf(a) } };
		}

		// Lane A resolves the target by name: true when someone else in SkyrimNet's range has the same name.
		bool NameCollides(RE::Actor* a_target)
		{
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto* pl     = RE::ProcessLists::GetSingleton();
			if (!player || !pl || !a_target) return false;
			const auto want   = Lower(NameOf(a_target));
			const auto origin = player->GetPosition();
			if (a_target != player && Lower(NameOf(player)) == want) return true;
			for (auto& h : pl->highActorHandles) {
				auto  ptr = h.get();
				auto* a   = ptr.get();
				if (!a || a == a_target || a->IsDisabled() || !a->Is3DLoaded()) continue;
				if (a->GetPosition().GetDistance(origin) > kNameRadius) continue;
				if (Lower(NameOf(a)) == want) return true;
			}
			return false;
		}

		RE::Actor* ActorByHex(const std::string& a_hex)
		{
			if (a_hex.empty()) return nullptr;
			const auto id = static_cast<RE::FormID>(std::strtoul(a_hex.c_str(), nullptr, 16));
			return id ? RE::TESForm::LookupByID<RE::Actor>(id) : nullptr;
		}

		// The hard filters (spec section 6), never bypassed. "" = allowed; otherwise the refusal line (draft, register 143).
		std::string Refusal(const Entry& e, RE::Actor* a_subject, RE::Actor* a_target, bool a_registered, std::string& a_filter)
		{
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto  gone   = [&](RE::Actor* a) {
                if (!Present(a)) return true;
                return !a->IsPlayerRef() && player && a->GetPosition().GetDistance(player->GetPosition()) > kRadius * 1.5f;
			};
			if (!a_registered) { a_filter = "not registered"; return "That action isn't available right now."; }
			if (!a_subject || gone(a_subject)) { a_filter = "subject gone"; return NameOf(a_subject) + " is no longer nearby."; }
			if (a_subject->IsChild()) { a_filter = "subject child"; return NameOf(a_subject) + " can't be part of this."; }
			if (!Has(e.subjectKinds, KindOf(a_subject))) { a_filter = "subject kind " + KindOf(a_subject); return NameOf(a_subject) + " can't be part of this."; }
			if (Has(FlagsOf(a_subject), "in_scene")) { a_filter = "subject in a scene"; return NameOf(a_subject) + " can't be part of this."; }
			if (e.target == "none") return {};
			if (!a_target) { a_filter = "no target"; return "Pick someone to do it to."; }
			if (gone(a_target)) { a_filter = "target gone"; return NameOf(a_target) + " is no longer nearby."; }
			if (a_target == a_subject) { a_filter = "subject is target"; return NameOf(a_target) + " can't be part of this."; }
			if (a_target->IsChild()) { a_filter = "target child"; return NameOf(a_target) + " can't be part of this."; }
			if (!Has(e.targetKinds, KindOf(a_target))) { a_filter = "target kind " + KindOf(a_target); return NameOf(a_target) + " can't be part of this."; }
			if (!e.allowInScene && Has(FlagsOf(a_target), "in_scene")) { a_filter = "target in a scene"; return NameOf(a_target) + " can't be part of this."; }
			return {};
		}

		void Push(const json& a_j)
		{
			UIHost::GetSingleton().Interop(PanelHost::kModule, PanelHost::kView, "dedDirector", utf8safe::Dump(a_j));
		}

		std::string Who(RE::Actor* a) { return a ? fmt::format("{} {}", NameOf(a), Hex(a->GetFormID())) : std::string("-"); }

		// ---- Lane B: the action's executor, with the real actors (exact targeting, no name resolution) ----
		bool LaneB(const Entry& e, RE::Actor* a_subject, RE::Actor* a_target, const std::string& a_why)
		{
			if (!e.event.empty()) {   // S486: the module listens for a ModEvent (Dirty Talk has no quest)
				auto* src = SKSE::GetModCallbackEventSource();
				if (!src) return false;
				const auto tid = a_target ? std::to_string(static_cast<std::int32_t>(a_target->GetFormID())) : std::string("0");
				SKSE::ModCallbackEvent ev{ RE::BSFixedString(e.event.c_str()), RE::BSFixedString(tid.c_str()), 0.0f, a_subject };
				src->SendEvent(&ev);
				SKSE::log::info("[DeDService][DIRECTOR] fire {} subject={} target={} lane=B event {} ({}) -- S486", e.id, Who(a_subject), Who(a_target), e.event, a_why);
				return true;
			}
			auto* dh = RE::TESDataHandler::GetSingleton();
			auto* q  = dh && e.quest && !e.plugin.empty() ? dh->LookupForm<RE::TESQuest>(e.quest, e.plugin) : nullptr;
			auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
			if (!q || !vm || e.fn.empty() || e.script.empty()) {
				SKSE::log::error("[DeDService][DIRECTOR] lane B for {}: the executor quest {:X} in '{}' or its script/function is unavailable.", e.id, e.quest, e.plugin);
				return false;
			}
			auto*      policy = vm->GetObjectHandlePolicy();
			const auto handle = policy->GetHandleForObject(RE::FormType::Quest, q);
			if (handle == policy->EmptyHandle()) {
				SKSE::log::error("[DeDService][DIRECTOR] lane B for {}: the executor quest has no script handle.", e.id);
				return false;
			}
			const auto id = e.id;
			RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb{ new Reply([id](const Val&) {
				SKSE::log::info("[DeDService][DIRECTOR] lane B {} -- the executor returned.", id);
			}) };
			RE::BSScript::IFunctionArguments* args = nullptr;
			if (e.target != "none" && a_target) args = RE::MakeFunctionArguments(std::move(a_subject), std::move(a_target));
			else args = RE::MakeFunctionArguments(std::move(a_subject));
			const bool ok = vm->DispatchMethodCall(handle, RE::BSFixedString(e.script.c_str()), RE::BSFixedString(e.fn.c_str()), args, cb);
			delete args;
			SKSE::log::info("[DeDService][DIRECTOR] fire {} subject={} target={} lane=B ({}) dispatched={} -- S457", e.id, Who(a_subject),
				Who(a_target), a_why, ok);
			return ok;
		}

		// ---- Lane A: SkyrimNet's action lane (busy state, the action's own narration and events), by name ----
		void LaneA(const Entry& e, RE::Actor* a_subject, RE::Actor* a_target, const std::string& a_targetValue, const std::string& a_why)
		{
			json args = json::object();
			if (e.target != "none" && a_target) args[e.targetArg] = a_targetValue;
			const auto entry = e;
			const auto sid   = a_subject->GetFormID();
			const auto tid   = a_target ? a_target->GetFormID() : 0u;
			const auto argsText = args.dump();
			const bool ok = CallStatic("SkyrimNetApi", "ExecuteAction", [entry, sid, tid, argsText, a_why](const Val& v) {
				auto* s = RE::TESForm::LookupByID<RE::Actor>(sid);
				auto* t = tid ? RE::TESForm::LookupByID<RE::Actor>(tid) : nullptr;
				SKSE::log::info("[DeDService][DIRECTOR] fire {} subject={} target={} args={} lane=A ({}) rc={} -- S457", entry.id, Who(s), Who(t),
					argsText, a_why, v.none ? -1 : v.i);
				if (v.none || v.i != 0) {
					SKSE::log::warn("[DeDService][DIRECTOR] lane A refused {} (rc {}) -- the executor runs it instead (lane B).", entry.id, v.none ? -1 : v.i);
					if (s) LaneB(entry, s, t, "lane A refused");
				}
			}, RE::BSFixedString(e.action.c_str()), a_subject, RE::BSFixedString(argsText.c_str()));
			if (!ok) LaneB(e, a_subject, a_target, "lane A not dispatched");
		}

		void Execute(const Entry& e, std::uint32_t a_sid, std::uint32_t a_tid)
		{
			auto* s = RE::TESForm::LookupByID<RE::Actor>(a_sid);
			auto* t = a_tid ? RE::TESForm::LookupByID<RE::Actor>(a_tid) : nullptr;
			if (!Present(s) || (a_tid && !Present(t))) {
				const auto line = NameOf(!Present(s) ? s : t) + " is no longer nearby.";
				SKSE::log::info("[DeDService][DIRECTOR] fire {} dropped at execution: {} -- S457", e.id, line);
				RE::SendHUDMessage::ShowHUDMessage(line.c_str());
				return;
			}
			{   // S467: the modules' gates admit this direction (3 s) and hold the pair (S467b: 15 s)
				std::lock_guard lk(g_mx);
				const auto now = std::chrono::steady_clock::now();
				Prune(now);
				g_marks.push_back(Mark{ s->GetFormID(), t ? t->GetFormID() : 0u, now });
			}
			SKSE::log::info("[DeDService][DIRECTOR] mark {} subject={} target={}: directed 3 s, hold 15 s -- S467b", e.id, Who(s), Who(t));
			if (e.lane == "B" || s->IsPlayerRef()) { LaneB(e, s, t, e.lane == "B" ? "descriptor lane B" : "player subject"); return; }
			if (t && NameCollides(t)) { LaneB(e, s, t, "the target's name is not unique nearby"); return; }
			LaneA(e, s, t, t ? NameOf(t) : std::string{}, "unique name");
		}

		// ---- settings (StorageUtil, the Framework's DeD.fw.Director* keys; written by DeD_MCM's panel rows) ----
		void ReadCfg(std::function<void(const Cfg&)> a_done)
		{
			struct St { Cfg cfg; int pending = 8; bool fired = false; std::function<void(const Cfg&)> done; };
			auto st  = std::make_shared<St>();
			st->done = std::move(a_done);
			auto one = [st]() {
				if (--st->pending == 0 && !st->fired) { st->fired = true; if (st->done) st->done(st->cfg); }
			};
			RE::TESForm* none = nullptr;
			if (!CallStatic("StorageUtil", "GetIntValue", [st, one](const Val& v) { if (!v.none) st->cfg.on = v.i != 0; one(); },
				none, RE::BSFixedString("DeD.fw.Director"), static_cast<std::int32_t>(1))) one();
			if (!CallStatic("StorageUtil", "GetFloatValue", [st, one](const Val& v) {
				if (v.isFloat) st->cfg.leadSec = std::clamp(v.f, 0.0f, 5.0f);
				one();
			}, none, RE::BSFixedString("DeD.fw.DirectorLead"), 1.5f)) one();
			for (int i = 0; i < 6; ++i) {
				const auto key = fmt::format("DeD.fw.DirectorPreset{}", i + 1);
				if (!CallStatic("StorageUtil", "GetStringValue", [st, one, i](const Val& v) { st->cfg.presets[i] = CleanText(v.s, kIntentMax); one(); },
					none, RE::BSFixedString(key.c_str()), RE::BSFixedString(""))) one();
			}
		}

		void After(int a_ms, std::function<void()> a_fn)
		{
			const auto s = g_session.load();
			std::thread([a_ms, a_fn = std::move(a_fn), s]() {
				std::this_thread::sleep_for(std::chrono::milliseconds(a_ms));
				if (auto* t = SKSE::GetTaskInterface()) t->AddTask([a_fn, s]() { if (s == g_session.load()) a_fn(); });
			}).detach();
		}

		// ---- the page's "open": the catalog (checked against SkyrimNet), the people, the presets ----
		void Open(const json& a_p)
		{
			struct St
			{
				std::uint32_t               seq = 0;
				std::vector<Entry>          cat;
				std::map<std::string, bool> reg;
				int                         pending = 0;
				bool                        sent = false;
				Cfg                         cfg;
				bool                        cfgIn = false;
				std::string                 pre;   // the subject to preselect (the panel's target)
			};
			auto st  = std::make_shared<St>();
			st->seq  = ++g_openSeq;
			st->cat  = Catalog();
			st->pre  = a_p.value("target", std::string{});
			std::vector<std::string> names;
			for (const auto& e : st->cat) {
				if (e.directorOnly) continue;   // S468: not a SkyrimNet action
				if (std::find(names.begin(), names.end(), e.action) == names.end()) names.push_back(e.action);
			}
			st->pending = static_cast<int>(names.size()) + 1;   // + the settings read

			auto finish = [st]() {
				if (st->sent || st->seq != g_openSeq.load()) return;
				st->sent = true;
				std::vector<std::string> presets;
				{
					std::lock_guard lk(g_mx);
					for (const auto& [k, v] : st->reg) g_registered[k] = v;
					if (st->cfgIn) g_cfg = st->cfg;
					presets = g_cfg.presets;
				}
				json groups = json::array();
				int  shown = 0, dropped = 0;
				bool canDown = false;
				for (const auto& e : st->cat) {
					const auto it = st->reg.find(e.action);
					if (!e.directorOnly && it != st->reg.end() && !it->second) { ++dropped; continue; }   // SkyrimNet does not have it (unanswered = kept)
					std::size_t gi = groups.size();   // S468: one group per category name, wherever its actions stand
					for (std::size_t k = 0; k < groups.size(); ++k) {
						if (groups[k]["group"] == e.group) { gi = k; break; }
					}
					if (gi == groups.size()) groups.push_back(json{ { "group", e.group }, { "actions", json::array() } });
					groups[gi]["actions"].push_back(json{ { "id", e.id }, { "label", e.label }, { "target", e.target },
						{ "subjectKinds", e.subjectKinds }, { "targetKinds", e.targetKinds }, { "allowInScene", e.allowInScene },
						{ "downed", e.downed }, { "noDownFirst", e.noDownFirst }, { "downer", e.downer } });
					canDown = canDown || e.downer;
					++shown;
				}
				json people = json::array();
				for (auto* a : Nearby()) people.push_back(ActorJson(a));
				auto* player = RE::PlayerCharacter::GetSingleton();
				json  last   = json::array();
				std::string status;
				{
					std::lock_guard lk(g_mx);
					for (const auto& d : g_last) last.push_back(d);
					status = g_status;
				}
				json out{ { "op", "catalog" }, { "groups", groups }, { "people", people },
					{ "player", player ? ActorJson(player) : json(nullptr) }, { "presets", presets }, { "last", last }, { "status", status },
					{ "subject", st->pre }, { "canDown", canDown } };
				Push(out);
				SKSE::log::info("[DeDService][DIRECTOR] open: {} action(s) shown, {} not registered in SkyrimNet, {} people nearby -- S457",
					shown, dropped, people.size());
			};
			auto one = [st, finish]() { if (--st->pending <= 0) finish(); };
			for (const auto& n : names) {
				if (!CallStatic("SkyrimNetApi", "IsActionRegistered", [st, n, one](const Val& v) {
					if (!v.none) st->reg[n] = v.b;
					one();
				}, RE::BSFixedString(n.c_str()))) one();
			}
			ReadCfg([st, one](const Cfg& c) { st->cfg = c; st->cfgIn = true; one(); });
			After(2000, finish);   // SkyrimNet silent (missing or busy): show what answered
		}

		// ---- the page's "fire" ----
		void Fire(const json& a_p)
		{
			const auto cat = Catalog();
			const auto id  = a_p.value("action", std::string{});
			const auto* e  = Find(cat, id);
			auto* s = ActorByHex(a_p.value("subject", std::string{}));
			auto* t = ActorByHex(a_p.value("target", std::string{}));
			if (!e) {
				SKSE::log::warn("[DeDService][DIRECTOR] fire refused: unknown action '{}' -- S457", id);
				Push(json{ { "op", "result" }, { "ok", false }, { "text", "That action isn't available right now." } });
				return;
			}
			if (e->target == "none") t = nullptr;
			bool registered = true;
			if (!e->directorOnly) {   // S468: a Director-only action has no SkyrimNet entry
				std::lock_guard lk(g_mx);
				const auto it = g_registered.find(e->action);
				if (it != g_registered.end()) registered = it->second;
			}
			std::string filter;
			const auto  why = Refusal(*e, s, t, registered, filter);
			if (!why.empty()) {
				SKSE::log::info("[DeDService][DIRECTOR] fire {} REFUSED ({}): subject={} target={} -- S457", e->id, filter, Who(s), Who(t));
				Push(json{ { "op", "result" }, { "ok", false }, { "text", why } });
				return;
			}
			// S468: Down first - a downed action on a target who is not down: the downer knocks them down, the action follows.
			const Entry* dn = nullptr;
			if (a_p.value("downFirst", false) && e->downed && !e->noDownFirst && t) {
				for (const auto& c : cat) {
					if (c.downer) { dn = &c; break; }
				}
				if (!dn) {
					SKSE::log::info("[DeDService][DIRECTOR] fire {} REFUSED (down first: no installed module can knock someone down) -- S468", e->id);
					Push(json{ { "op", "result" }, { "ok", false }, { "text", "Nothing installed can knock them down first." } });
					return;
				}
			}
			const auto intent = CleanText(a_p.value("intent", std::string{}), kIntentMax);
			const bool thought = !intent.empty() && !s->IsPlayerRef() && !e->downer;
			// S467: "Directing", not "Done" - the action's own executor decides (S466: a refused action read as done). Draft text.
			const auto status = t ? fmt::format("Directing: {} - {} - {}.", NameOf(s), e->label, NameOf(t)) : fmt::format("Directing: {} - {}.", NameOf(s), e->label);
			float lead = 0.0f;
			{
				std::lock_guard lk(g_mx);
				g_status = status;
				g_last.push_front(json{ { "action", e->id }, { "label", e->label }, { "subject", Hex(s->GetFormID()) }, { "subjectName", NameOf(s) },
					{ "target", t ? Hex(t->GetFormID()) : std::string{} }, { "targetName", t ? NameOf(t) : std::string{} }, { "intent", intent } });
				while (g_last.size() > 5) g_last.pop_back();
				lead = g_cfg.leadSec;
			}
			SKSE::log::info("[DeDService][DIRECTOR] fire {} subject={} target={} intent={} chars thought={} lead={}s -- S457", e->id, Who(s), Who(t),
				intent.size(), thought, thought ? lead : 0.0f);
			PanelHost::GetSingleton().Close("director");   // the act plays with the game running
			if (thought) {
				// The hint (LLM-facing, draft, register 143): the intention becomes the subject's private SkyrimNet thought.
				std::string act = Lower(e->label);
				const auto hint = t ? fmt::format("You are about to {} to {}. Why: {}. Think it through in your own voice.", act, NameOf(t), intent)
				                    : fmt::format("You are about to {}. Why: {}. Think it through in your own voice.", act, intent);
				const auto sid = s->GetFormID();
				CallStatic("SkyrimNetApi", "GenerateNPCThought", [sid](const Val& v) {
					SKSE::log::info("[DeDService][DIRECTOR] thought requested for {} rc={} (SkyrimNet may skip it on its thought cooldown) -- S457",
						Who(RE::TESForm::LookupByID<RE::Actor>(sid)), v.none ? -1 : v.i);
				}, s, RE::BSFixedString(hint.c_str()));
			}
			const Entry copy = *e;
			const auto  sid  = s->GetFormID();
			const auto  tid  = t ? t->GetFormID() : 0u;
			int         waitMs = thought && lead > 0.0f ? static_cast<int>(lead * 1000.0f) : 0;
			if (dn) {
				const Entry down = *dn;
				SKSE::log::info("[DeDService][DIRECTOR] fire {} down first: {} goes down ({}), the action follows in 2.5 s -- S468", e->id, Who(t), down.id);
				if (auto* tasks = SKSE::GetTaskInterface()) tasks->AddTask([down, tid]() {
					auto* v = RE::TESForm::LookupByID<RE::Actor>(tid);
					if (Present(v)) LaneB(down, v, nullptr, "down first");
				});
				waitMs += 2500;
			}
			if (waitMs > 0) After(waitMs, [copy, sid, tid]() { Execute(copy, sid, tid); });
			else if (auto* tasks = SKSE::GetTaskInterface()) tasks->AddTask([copy, sid, tid]() { Execute(copy, sid, tid); });
			RE::SendHUDMessage::ShowHUDMessage(status.c_str());
		}
	}

	json CtxBlock()
	{
		bool on = true;
		{
			std::lock_guard lk(g_mx);
			on = g_cfg.on;
		}
		return json{ { "on", on && !Catalog().empty() } };
	}

	void OnPage(const std::string& a_payload)
	{
		const auto p = json::parse(a_payload, nullptr, false);
		if (p.is_discarded() || !p.is_object()) {
			SKSE::log::warn("[DeDService][DIRECTOR] page message ignored -- not a JSON object.");
			return;
		}
		const auto op = p.value("op", std::string{});
		SKSE::GetTaskInterface()->AddTask([p, op]() {
			if (op == "open") Open(p);
			else if (op == "fire") Fire(p);
			else SKSE::log::warn("[DeDService][DIRECTOR] page message ignored -- unknown op '{}'.", op);
		});
	}

	void OnGameLoaded()
	{
		++g_session;
		{
			std::lock_guard lk(g_mx);
			g_last.clear();
			g_status.clear();
			g_registered.clear();
			g_marks.clear();   // S467
		}
		ReadCfg([](const Cfg& c) {
			std::lock_guard lk(g_mx);
			g_cfg = c;
			SKSE::log::info("[DeDService][DIRECTOR] settings: on={} thought lead={}s -- S457", c.on, c.leadSec);
		});
		SKSE::log::info("[DeDService][DIRECTOR] Director Mode ready: {} directable action(s) from the installed modules -- S457", Catalog().size());
	}

	bool Directed(RE::Actor* a_subject)
	{
		if (!a_subject) return false;
		const auto id = a_subject->GetFormID();
		std::lock_guard lk(g_mx);
		if (g_marks.empty()) return false;
		const auto now = std::chrono::steady_clock::now();
		for (const auto& m : g_marks) {
			if (m.s == id && now - m.at <= kDirectedFor) return true;
		}
		return false;
	}

	bool Holds(RE::Actor* a_a, RE::Actor* a_b)
	{
		const auto ida = a_a ? a_a->GetFormID() : 0u;
		const auto idb = a_b ? a_b->GetFormID() : 0u;
		if (!ida && !idb) return false;
		std::lock_guard lk(g_mx);
		if (g_marks.empty()) return false;
		const auto now = std::chrono::steady_clock::now();
		Prune(now);
		for (const auto& m : g_marks) {
			const bool inA = ida && (m.s == ida || m.t == ida);
			const bool inB = idb && (m.s == idb || m.t == idb);
			if (!inA && !inB) continue;
			const bool samePair = ida && idb && m.t && ((m.s == ida && m.t == idb) || (m.s == idb && m.t == ida));
			if (!samePair) return true;
		}
		return false;
	}

	bool Test(const std::string& a_action, RE::Actor* a_subject, RE::Actor* a_target, int a_mode)
	{
		const auto cat = Catalog();
		Entry      e;
		if (const auto* f = Find(cat, a_action)) e = *f;
		else { e.id = "test." + a_action; e.action = a_action; e.target = a_target ? "required" : "none"; }
		if (!a_subject) {
			SKSE::log::warn("[DeDService][DIRECTOR][TEST] {}: no subject.", a_action);
			return false;
		}
		SKSE::log::info("[DeDService][DIRECTOR][TEST] {} mode {} subject={} target={} -- S457 spike", e.id, a_mode, Who(a_subject), Who(a_target));
		if (a_mode == 3) return LaneB(e, a_subject, a_target, "test");
		if (a_mode == 1 && a_target) {
			const auto entry = e;
			const auto sid   = a_subject->GetFormID();
			const auto tid   = a_target->GetFormID();
			return CallStatic("SkyrimNetApi", "GetEntityUUID", [entry, sid, tid](const Val& v) {
				auto* s = RE::TESForm::LookupByID<RE::Actor>(sid);
				auto* t = RE::TESForm::LookupByID<RE::Actor>(tid);
				SKSE::log::info("[DeDService][DIRECTOR][TEST] target UUID '{}'.", v.s);
				if (s) LaneA(entry, s, t, v.s, "test: by UUID");
			}, a_target);
		}
		LaneA(e, a_subject, a_target, a_mode == 2 && a_target ? Hex(a_target->GetFormID()) : (a_target ? NameOf(a_target) : std::string{}),
			a_mode == 2 ? "test: by FormID" : "test: by name");
		return true;
	}
}
