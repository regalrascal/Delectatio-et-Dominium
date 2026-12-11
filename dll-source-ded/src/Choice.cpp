// Choice -- S491, the Framework's shared choice popup. See Choice.h. ASCII only.
#include "Choice.h"

#include "EventPump.h"
#include "UIHost.h"

#include <atomic>
#include <deque>
#include <mutex>
#include <unordered_map>

namespace DeD::Choice
{
	namespace
	{
		constexpr const char* kModule = "framework";
		constexpr const char* kView   = "choice";

		struct Pending
		{
			std::string         tag, title, body;
			std::vector<Button> buttons;
			int                 cancel = -1;
		};

		std::mutex                           g_mx;
		std::unordered_map<std::string, int> g_answers;   // by tag, read once (Answer)
		std::deque<Pending>                  g_queue;     // asks waiting for the page
		std::string                          g_openTag;   // the ask the page shows now ("" = none)
		int                                  g_openCancel = 0;
		std::atomic<bool>                    g_handlerSet{ false };

		void Store(const std::string& a_tag, int a_button)
		{
			{
				std::lock_guard lk(g_mx);
				if (g_answers.size() > 64) g_answers.clear();
				g_answers[a_tag] = a_button;
			}
			EventPump::Emit("DeD_Ask", nullptr, static_cast<float>(a_button), a_tag);
		}

		std::string Esc(const std::string& a_s)
		{
			std::string out;
			out.reserve(a_s.size() + 8);
			for (const char c : a_s) {
				switch (c) {
				case '"': out += "\\\""; break;
				case '\\': out += "\\\\"; break;
				case '\n': out += "\\n"; break;
				case '\r': break;
				case '\t': out += "\\t"; break;
				case '<': out += "\\u003c"; break;
				default:
					if (static_cast<unsigned char>(c) < 0x20) {
						char buf[8];
						std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(static_cast<unsigned char>(c)));
						out += buf;
					} else {
						out += c;
					}
				}
			}
			return out;
		}

		std::string OpenCall(const Pending& a_p)
		{
			std::string j = "window.dedChoiceOpen({\"tag\":\"" + Esc(a_p.tag) + "\",\"title\":\"" + Esc(a_p.title) +
			                "\",\"body\":\"" + Esc(a_p.body) + "\",\"cancel\":" + std::to_string(a_p.cancel) + ",\"buttons\":[";
			for (std::size_t i = 0; i < a_p.buttons.size(); ++i) {
				if (i) j += ",";
				j += "{\"label\":\"" + Esc(a_p.buttons[i].label) + "\",\"sub\":\"" + Esc(a_p.buttons[i].sub) + "\"}";
			}
			j += "]})";
			return j;
		}

		struct BoxAnswer : RE::IMessageBoxCallback
		{
			std::string tag;
			explicit BoxAnswer(std::string a_tag) : tag(std::move(a_tag)) {}
			void Run(std::uint8_t a_button) override
			{
				SKSE::log::info("[DeDService][ASK] answer tag={} button={} (the message box) -- S467 / S491", tag, a_button);
				const std::string t = tag;
				const int b = a_button;
				SKSE::GetTaskInterface()->AddTask([t, b]() { Store(t, b); });
			}
		};

		// The S467 path: the game's own message box (Magelight, the page or UI mode not available).
		void ShowBox(Pending a_p, const char* a_why)
		{
			SKSE::log::info("[DeDService][ASK] tag={} -> the game's message box ({}) -- S491", a_p.tag, a_why);
			SKSE::GetTaskInterface()->AddUITask([p = std::move(a_p)]() {
				auto* fm = RE::MessageDataFactoryManager::GetSingleton();
				auto* is = RE::InterfaceStrings::GetSingleton();
				const auto* cr = fm && is ? fm->GetCreator<RE::MessageBoxData>(is->messageBoxData) : nullptr;
				auto* mb = cr ? cr->Create() : nullptr;
				if (!mb) {
					SKSE::log::warn("[DeDService][ASK] no message box for tag={} -- S467", p.tag);
					const std::string t = p.tag;
					SKSE::GetTaskInterface()->AddTask([t]() { Store(t, -1); });
					return;
				}
				mb->callback = RE::BSTSmartPointer<RE::IMessageBoxCallback>(new BoxAnswer(p.tag));
				const std::string text = p.title.empty() ? p.body : (p.body.empty() ? p.title : p.title + "\n\n" + p.body);
				mb->bodyText = text.c_str();
				for (const auto& b : p.buttons) mb->buttonText.push_back(b.label.c_str());
				RE::MessageBoxMenu::QueueMessage(mb);
				SKSE::log::info("[DeDService][ASK] shown tag={} buttons={} (the message box) -- S467", p.tag, p.buttons.size());
			});
		}

		// Game thread. Shows the next waiting ask on the page (or the box). a_reuse: the page is open and holds UI mode
		// (the previous ask was just answered): the next one replaces it in place.
		void ShowNext(bool a_reuse)
		{
			for (;;) {
				Pending p;
				{
					std::lock_guard lk(g_mx);
					if (!g_openTag.empty() && !a_reuse) return;   // one at a time; this one waits its turn
					if (g_queue.empty()) {
						g_openTag.clear();
						break;
					}
					p = std::move(g_queue.front());
					g_queue.pop_front();
					g_openTag = p.tag;
					g_openCancel = p.cancel;
				}
				auto& ui = UIHost::GetSingleton();
				const std::string call = OpenCall(p);
				if (a_reuse && ui.InvokeView(kModule, kView, call.c_str())) {
					SKSE::log::info("[DeDService][ASK] shown tag={} buttons={} on the DeD choice page (the next in line) -- S491",
						p.tag, p.buttons.size());
					return;
				}
				if (!a_reuse && g_handlerSet && ui.OpenView(kModule, kView, call.c_str(), DeDUI::kOpenFocus | DeDUI::kOpenPause)) {
					SKSE::log::info("[DeDService][ASK] shown tag={} buttons={} on the DeD choice page -- S491", p.tag, p.buttons.size());
					return;
				}
				if (a_reuse) {
					ui.CloseView(kModule, kView);
					a_reuse = false;
				}
				{
					std::lock_guard lk(g_mx);
					g_openTag.clear();
				}
				ShowBox(std::move(p), g_handlerSet ? "the page could not open (UI mode held elsewhere?)" : "no DeD choice page");
			}
			if (a_reuse) UIHost::GetSingleton().CloseView(kModule, kView);
		}

		void Finish(const std::string& a_tag, int a_button, const char* a_how)
		{
			bool current = false;
			{
				std::lock_guard lk(g_mx);
				current = !g_openTag.empty() && g_openTag == a_tag;
			}
			if (!current) {
				SKSE::log::warn("[DeDService][ASK] {} for tag={} ignored: not the ask showing -- S491", a_how, a_tag);
				return;
			}
			SKSE::log::info("[DeDService][ASK] answer tag={} button={} ({}) -- S491", a_tag, a_button, a_how);
			Store(a_tag, a_button);
			ShowNext(true);
		}

		// Game thread (UIHost). payload "<index>|<tag>".
		void OnPick(const char*, const char*, const char*, const char* a_payload, void*)
		{
			const std::string s = a_payload ? a_payload : "";
			const auto bar = s.find('|');
			int ix = -1;
			if (bar != std::string::npos) {
				try { ix = std::stoi(s.substr(0, bar)); } catch (...) { ix = -1; }
			}
			if (bar == std::string::npos || ix < 0) {
				SKSE::log::warn("[DeDService][ASK] bad pick payload '{}' -- S491", s);
				return;
			}
			Finish(s.substr(bar + 1), ix, "the page");
		}

		// Game thread: the view left UI mode without a pick (Escape past the page, a load, the renderer): the cancel button.
		void OnClosed(const char*, const char*, DeDUI::CloseReason a_reason, void*)
		{
			std::string tag;
			int cancel = 0;
			{
				std::lock_guard lk(g_mx);
				tag = g_openTag;
				cancel = g_openCancel;
			}
			if (tag.empty()) return;
			SKSE::log::info("[DeDService][ASK] the choice page closed (reason {}) -> tag={} gets the cancel button {} -- S491",
				static_cast<int>(a_reason), tag, cancel);
			{
				std::lock_guard lk(g_mx);
				g_openTag.clear();
			}
			Store(tag, cancel);
			ShowNext(false);
		}
	}

	std::vector<Button> ParseButtons(const std::string& a_all)
	{
		std::vector<Button> out;
		std::size_t from = 0;
		while (from <= a_all.size()) {
			const auto bar = a_all.find('|', from);
			const auto one = a_all.substr(from, bar == std::string::npos ? std::string::npos : bar - from);
			if (!one.empty()) {
				const auto t = one.find('~');
				out.push_back(t == std::string::npos ? Button{ one, {} } : Button{ one.substr(0, t), one.substr(t + 1) });
			}
			if (bar == std::string::npos) break;
			from = bar + 1;
		}
		return out;
	}

	bool Ask(const std::string& a_tag, const std::string& a_title, const std::string& a_body, std::vector<Button> a_buttons,
		int a_cancel)
	{
		if (a_tag.empty() || (a_body.empty() && a_title.empty()) || a_buttons.empty()) {
			SKSE::log::warn("[DeDService][ASK] refused: tag / text / buttons empty -- S467");
			return false;
		}
		auto* tasks = SKSE::GetTaskInterface();
		if (!tasks) return false;
		Pending p{ a_tag, a_title, a_body, std::move(a_buttons), a_cancel };
		if (p.cancel < 0 || p.cancel >= static_cast<int>(p.buttons.size())) p.cancel = static_cast<int>(p.buttons.size()) - 1;
		{
			std::lock_guard lk(g_mx);
			g_answers.erase(p.tag);
			g_queue.push_back(std::move(p));
		}
		tasks->AddTask([]() { ShowNext(false); });
		return true;
	}

	int Answer(const std::string& a_tag)
	{
		std::lock_guard lk(g_mx);
		const auto it = g_answers.find(a_tag);
		if (it == g_answers.end()) return -9;
		const int v = it->second;
		g_answers.erase(it);
		return v;
	}

	void Init()
	{
		auto& ui = UIHost::GetSingleton();
		g_handlerSet = ui.HasView(kModule, kView) && ui.SetHandlerOwn(kModule, &OnPick, &OnClosed, nullptr);
		SKSE::log::info("[DeDService][ASK] the DeD choice page {} -- S491",
			g_handlerSet ? "is ready: every DeD popup choice opens there" : "is not installed (or Magelight is missing): the game's message box serves");
	}
}

// S491: the choice popup for other DLLs (DeD Downed), resolved with GetProcAddress (include/DeDChoice_API.h).
extern "C" __declspec(dllexport) bool DeDChoice_Ask(const char* a_tag, const char* a_title, const char* a_body,
	const char* a_buttons, int a_cancel)
{
	return DeD::Choice::Ask(a_tag ? a_tag : "", a_title ? a_title : "", a_body ? a_body : "",
		DeD::Choice::ParseButtons(a_buttons ? a_buttons : ""), a_cancel);
}

extern "C" __declspec(dllexport) int DeDChoice_Answer(const char* a_tag)
{
	return DeD::Choice::Answer(a_tag ? a_tag : "");
}
