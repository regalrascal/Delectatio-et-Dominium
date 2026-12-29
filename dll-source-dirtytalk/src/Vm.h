// DeD Dirty Talk - calling Papyrus functions of other mods from the DLL (the DT-2 way, spec 5.7). The script engine
// returns the result on its own thread: it is copied there and handed on in a game-thread task. An answer from before a
// load is dropped (g_vmSession). ASCII only.
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "VmGuard.h"   // S574

#undef GetObject   // wingdi.h macro, hides BSScript::Variable::GetObject

namespace DT
{
	inline std::atomic<std::uint32_t> g_vmSession{ 0 };   // raised at each load

	struct Answer
	{
		bool                       truthy = false;   // Bool
		int                        number = 0;       // Int
		bool                       isInt = false;    // S534: the answer was an Int (an empty answer is not the number 0)
		float                      real = 0.0f;      // Float
		bool                       isReal = false;
		std::string                text;             // String
		bool                       isText = false;   // S534: the answer was a String (an empty one too)
		bool                       isArray = false;
		std::vector<std::string>   lines;            // String[]
		std::vector<int>           numbers;          // Int[]
		std::vector<std::uint32_t> forms;            // Form / Actor, or an array of them (FormIDs, 0 = None)
		RE::BSTSmartPointer<RE::BSScript::Object> object;
	};
	using Done = std::function<void(const Answer&)>;

	struct VmCallback : RE::BSScript::IStackCallbackFunctor
	{
		explicit VmCallback(Done a_done) : done(std::move(a_done)), session(g_vmSession) {}

		static std::uint32_t FormOf(const RE::BSScript::Variable& v)
		{
			auto obj = v.IsObject() ? v.GetObject() : nullptr;
			return obj ? static_cast<std::uint32_t>(obj->GetHandle() & 0xFFFFFFFF) : 0;
		}

		void operator()(RE::BSScript::Variable r) override
		{
			Answer ans;
			if (r.IsBool()) ans.truthy = r.GetBool();
			else if (r.IsInt()) { ans.number = r.GetSInt(); ans.isInt = true; }
			else if (r.IsFloat()) { ans.real = r.GetFloat(); ans.isReal = true; }
			else if (r.IsString()) { ans.text = std::string(r.GetString()); ans.isText = true; }
			else if (r.IsNoneArray()) ans.isArray = true;   // an empty array comes back like this
			else if (r.IsLiteralArray() || r.IsObjectArray()) {
				ans.isArray = true;
				if (auto arr = r.GetArray()) {
					for (std::uint32_t i = 0; i < arr->size(); ++i) {
						const auto& v = (*arr)[i];
						if (v.IsString()) ans.lines.emplace_back(v.GetString());
						else if (v.IsInt()) ans.numbers.push_back(v.GetSInt());
						else if (v.IsObject()) ans.forms.push_back(FormOf(v));
					}
				}
			} else if (r.IsObject()) {
				ans.object = r.GetObject();
				ans.forms.push_back(FormOf(r));
			}
			if (auto* tasks = SKSE::GetTaskInterface()) {
				tasks->AddTask([fn = done, s = session, ans = std::move(ans)]() {
					if (s == g_vmSession && fn) fn(ans);
				});
			}
		}
		void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&) override {}

		Done          done;
		std::uint32_t session;
	};

	template <class... Args>
	bool VmCall(const char* a_class, const char* a_fn, Done a_done, Args... a_args)
	{
		auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		if (!vm || DeDVm::StaticMissing(a_class, a_fn)) return false;   // S574
		RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb{ new VmCallback(std::move(a_done)) };
		auto* args = RE::MakeFunctionArguments(std::move(a_args)...);
		const bool ok = vm->DispatchStaticCall(a_class, a_fn, args, cb);
		delete args;
		if (!ok) SKSE::log::warn("[DT] call {}.{} refused by the script engine", a_class, a_fn);
		return ok;
	}

	template <class... Args>
	bool VmCallOn(RE::BSTSmartPointer<RE::BSScript::Object> a_object, const char* a_fn, Done a_done, Args... a_args)
	{
		auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		if (!vm || !a_object) return false;
		if (const auto* ti = a_object->GetTypeInfo(); ti && DeDVm::Missing(ti, ti->GetName(), a_fn, false)) return false;   // S574
		RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb{ new VmCallback(std::move(a_done)) };
		auto* args = RE::MakeFunctionArguments(std::move(a_args)...);
		const bool ok = vm->DispatchMethodCall1(a_object, a_fn, args, cb);
		delete args;
		return ok;
	}

	template <class... Args>
	bool VmCallForm(RE::TESForm* a_form, const char* a_script, const char* a_fn, Done a_done, Args... a_args)
	{
		auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
		if (!policy || !a_form || DeDVm::MethodMissing(a_script, a_fn)) return false;   // S574
		const auto handle = policy->GetHandleForObject(static_cast<RE::VMTypeID>(a_form->GetFormType()), a_form);
		RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb{ new VmCallback(std::move(a_done)) };
		auto* args = RE::MakeFunctionArguments(std::move(a_args)...);
		const bool ok = vm->DispatchMethodCall(handle, a_script, a_fn, args, cb);
		delete args;
		return ok;
	}
}
