#include "PCH.h"
#include "ModuleSignals.h"
#include "EventPump.h"

#include <mutex>
#include <unordered_map>

namespace DeD
{
	namespace
	{
		constexpr const char* kScript = "DeDService";

		struct Watch
		{
			std::string event;
			float       num = 0.0f;
		};
		std::mutex                              g_mx;
		std::unordered_map<RE::FormID, Watch>   g_items;   // item -> the mod event to send when an actor is given it

		// An item created into an actor's inventory (no old container): the watched ones only.
		struct GivenSink : RE::BSTEventSink<RE::TESContainerChangedEvent>
		{
			RE::BSEventNotifyControl ProcessEvent(const RE::TESContainerChangedEvent* a_ev,
				RE::BSTEventSource<RE::TESContainerChangedEvent>*) override
			{
				if (!a_ev || a_ev->oldContainer || !a_ev->newContainer || a_ev->itemCount <= 0)
					return RE::BSEventNotifyControl::kContinue;
				Watch w;
				{
					std::lock_guard lk(g_mx);
					const auto      it = g_items.find(a_ev->baseObj);
					if (it == g_items.end()) return RE::BSEventNotifyControl::kContinue;
					w = it->second;
				}
				if (auto* task = SKSE::GetTaskInterface())   // this event can come from any thread
					task->AddTask([w, who = a_ev->newContainer, item = a_ev->baseObj]() {
						auto* a = RE::TESForm::LookupByID<RE::Actor>(who);
						if (!a) return;
						SKSE::log::info("[DeDService] ITEM-GIVEN {:08X} to {} ({:08X}) -> {} (S523).", item, a->GetDisplayFullName(), who, w.event);
						EventPump::Emit(w.event, a, w.num, "");
					});
				return RE::BSEventNotifyControl::kContinue;
			}
		};

		void DeD_WatchItemGiven(RE::StaticFunctionTag*, RE::TESForm* a_item, std::string a_event, float a_num)
		{
			if (!a_item || a_event.empty()) return;
			std::lock_guard lk(g_mx);
			g_items[a_item->GetFormID()] = { a_event, a_num };
			static bool sunk = false;   // no module asked = no sink
			if (!sunk) {
				static GivenSink sink;
				RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESContainerChangedEvent>(&sink);
				sunk = true;
				SKSE::log::info("[DeDService] item watch on, asked for by a module (S523).");
			}
		}

		// Every filled reference alias of the quest that carries the script: its named true / false variables as bits
		// (the first name = 1, the second = 2, ...), one mod event each (sender = the actor, numArg = the bits).
		std::int32_t DeD_AliasJobs(RE::StaticFunctionTag*, RE::TESQuest* a_quest, std::string a_script, std::string a_vars, std::string a_event)
		{
			auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
			auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
			if (!a_quest || !policy || a_script.empty() || a_event.empty()) return -1;
			std::vector<std::string> names;
			for (std::size_t at = 0; at <= a_vars.size();) {
				const auto to = a_vars.find(',', at);
				names.push_back(a_vars.substr(at, to == std::string::npos ? std::string::npos : to - at));
				if (to == std::string::npos) break;
				at = to + 1;
			}
			std::vector<std::pair<RE::Actor*, std::int32_t>> jobs;
			int unread = 0;
			{
				RE::BSReadLockGuard lk(a_quest->aliasAccessLock);
				for (auto* base : a_quest->aliases) {
					auto* alias = skyrim_cast<RE::BGSRefAlias*>(base);
					auto* who = alias ? alias->GetActorReference() : nullptr;
					if (!who) continue;
					const auto handle = policy->GetHandleForObject(alias->GetVMTypeID(), alias);
					RE::BSTSmartPointer<RE::BSScript::Object> obj;
					if (!vm->FindBoundObject(handle, a_script.c_str(), obj) || !obj) continue;   // another script's alias
					std::int32_t bits = 0;
					bool         ok = true;
					for (std::size_t i = 0; i < names.size() && i < 24; ++i) {
						const auto* v = std::as_const(*obj).GetVariable(RE::BSFixedString(names[i].c_str()));
						if (!v || !v->IsBool()) ok = false;
						else if (v->GetBool()) bits |= 1 << i;
					}
					if (ok) jobs.emplace_back(who, bits);
					else ++unread;
				}
			}
			SKSE::log::info("[DeDService] ALIAS-JOBS {} on {:08X}: {} read, {} unreadable -> {} (S523).", a_script, a_quest->GetFormID(),
				jobs.size(), unread, a_event);
			for (const auto& [who, bits] : jobs) EventPump::Emit(a_event, who, static_cast<float>(bits), "");
			return static_cast<std::int32_t>(jobs.size());
		}
	}

	void RegisterModuleSignalNatives(RE::BSScript::IVirtualMachine* a_vm)
	{
		a_vm->RegisterFunction("WatchItemGiven", kScript, DeD_WatchItemGiven);
		a_vm->RegisterFunction("AliasJobs", kScript, DeD_AliasJobs);
	}
}
