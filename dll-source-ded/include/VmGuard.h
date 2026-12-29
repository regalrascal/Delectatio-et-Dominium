// S574: a guard for calls from a DeD DLL to script functions of other mods. The engine refuses a call to a script that is
// not installed, but a call to a function the installed script does not have crashes the game (an older OStimNet without
// GetThreadType, a SexLabRegistry without GetNodeType: a null function object inside DispatchStaticCall). So the function
// is looked up by name first. Answers are kept for the session: scripts do not change while the game runs. When the
// lookup cannot be trusted (it does not find functions that are always there) it blocks nothing. ASCII only.
#pragma once

#include <mutex>
#include <string>
#include <unordered_map>

namespace DeDVm
{
	using TypePtr = RE::BSTSmartPointer<RE::BSScript::ObjectTypeInfo>;

	inline bool HasStatic(const RE::BSScript::ObjectTypeInfo* a_type, const char* a_fn)
	{
		const auto* f = a_type->GetGlobalFuncIter();
		for (std::uint32_t i = 0; f && i < a_type->GetNumGlobalFuncs(); ++i)
			if (f[i].func && _stricmp(f[i].func->GetName().c_str(), a_fn) == 0) return true;
		return false;
	}

	// a method: the script itself or one it extends. An unlinked parent cannot be read: then the answer is "there"
	inline bool HasMethod(const RE::BSScript::ObjectTypeInfo* a_type, const char* a_fn)
	{
		for (auto* t = a_type; t; t = t->GetParent()) {
			if (!t->IsLinkedValid()) return true;
			const auto* f = t->GetMemberFuncIter();
			for (std::uint32_t i = 0; f && i < t->GetNumMemberFuncs(); ++i)
				if (f[i].func && _stricmp(f[i].func->GetName().c_str(), a_fn) == 0) return true;
		}
		return false;
	}

	inline TypePtr TypeOf(const char* a_class)
	{
		TypePtr t;
		auto*   vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		if (!vm || !vm->GetScriptObjectType(RE::BSFixedString(a_class), t) || !t || !t->IsLinkedValid()) return {};
		return t;
	}

	// 1 the lookup finds what is always there and nothing else, 0 it cannot be used, -1 the scripts are not ready yet
	inline int Trusted()
	{
		static std::mutex mx;
		static int        state = -1;
		std::lock_guard   lk(mx);
		if (state >= 0) return state;
		const auto game = TypeOf("Game");
		const auto actor = TypeOf("Actor");
		if (!game || !actor) return -1;
		state = HasStatic(game.get(), "GetPlayer") && !HasStatic(game.get(), "DeDNoSuchFunction") && HasMethod(actor.get(), "IsDead") &&
		                !HasMethod(actor.get(), "DeDNoSuchFunction") ?
		            1 : 0;
		SKSE::log::info("[DeD] VM-GUARD self-check: {} -- S574", state == 1 ? "OK, a missing script function is skipped instead of called" :
		                                                                      "FAILED, script calls go out unchecked as before");
		return state;
	}

	// true: the script is there and does not have the function - do not call it
	inline bool Missing(const RE::BSScript::ObjectTypeInfo* a_type, const std::string& a_class, const char* a_fn, bool a_static)
	{
		if (!a_type || !a_type->IsLinkedValid() || Trusted() != 1) return false;
		static std::mutex                            mx;
		static std::unordered_map<std::string, bool> known;
		const auto      key = a_class + (a_static ? "." : ":") + a_fn;
		std::lock_guard lk(mx);
		if (const auto it = known.find(key); it != known.end()) return it->second;
		const bool missing = !(a_static ? HasStatic(a_type, a_fn) : HasMethod(a_type, a_fn));
		known.emplace(key, missing);
		if (missing) SKSE::log::warn("[DeD] VM-GUARD: {}.{} is not in the installed version of that script - not called (the game would crash) -- S574", a_class, a_fn);
		return missing;
	}

	inline bool StaticMissing(const char* a_class, const char* a_fn)
	{
		const auto t = TypeOf(a_class);
		return t && Missing(t.get(), a_class, a_fn, true);
	}

	inline bool MethodMissing(const char* a_class, const char* a_fn)
	{
		const auto t = TypeOf(a_class);
		return t && Missing(t.get(), a_class, a_fn, false);
	}
}
