#pragma once
// DeDChoice_API.h -- the Framework's shared choice popup for module DLLs (DeDService.dll, S491). Header-only; nothing
// to link. The ask opens the DeD choice page (Magelight/DeD/views/framework/choice), or the game's message box when the
// page cannot show; the answer is read by tag:
//
//   if (DeDChoice::Ask("mymod.question", "", "Body text.", "Yes|No~a smaller line", 1)) { ... poll Answer ... }
//   const int a = DeDChoice::Answer("mymod.question");   // -9 = not yet, else the button index (-1 = no box)
//
// Both return false / -9 when DeDService.dll is not loaded (or is older): the caller keeps its own fallback.
// buttons: "A|B|C", each "Label" or "Label~subtext". cancel: the button Escape picks (-1 = the last).
// Threading: any thread. ASCII only.

#ifndef DEDCHOICE_API_NO_LOADER
#	include <windows.h>

namespace DeDChoice
{
	using AskFn    = bool (*)(const char* tag, const char* title, const char* body, const char* buttons, int cancel);
	using AnswerFn = int (*)(const char* tag);

	inline AskFn AskProc()
	{
		const HMODULE mod = ::GetModuleHandleW(L"DeDService.dll");
		return mod ? reinterpret_cast<AskFn>(::GetProcAddress(mod, "DeDChoice_Ask")) : nullptr;
	}

	inline AnswerFn AnswerProc()
	{
		const HMODULE mod = ::GetModuleHandleW(L"DeDService.dll");
		return mod ? reinterpret_cast<AnswerFn>(::GetProcAddress(mod, "DeDChoice_Answer")) : nullptr;
	}

	inline bool Available() { return AskProc() && AnswerProc(); }

	inline bool Ask(const char* tag, const char* title, const char* body, const char* buttons, int cancel)
	{
		const auto fn = AskProc();
		return fn && AnswerProc() && fn(tag, title, body, buttons, cancel);
	}

	inline int Answer(const char* tag)
	{
		const auto fn = AnswerProc();
		return fn ? fn(tag) : -9;
	}
}
#endif
