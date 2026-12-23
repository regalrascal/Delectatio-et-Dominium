// S545 ([S538b] run: 41 s after her stomach was empty Sigrid was still told "67%, hugely swollen, it is coming out now",
// and said so). SkyrimNet answers a Papyrus decorator with the last value it holds and asks the script again for the next
// time, so the first line after a change is written from the old state. The Fill Her Up module now sends every person's
// state here when it changes (and with every level pass), and the native decorator get_ded_belly answers from it at once.
// Papyrus sends: DeD_BellyPass "begin" / "end" around a level pass, DeD_BellyFacts (sender = the person, strArg = the same
// JSON as get_ded_inflation's "own", or "" when they carry nothing).
// The wording is 0176_ded_fhu.prompt's own-body branch, word for word; that branch stays as the fallback.
#include "PCH.h"
#include "Belly.h"

#include <chrono>
#include <functional>
#include <map>
#include <mutex>
#include <string>

#include <nlohmann/json.hpp>

namespace DeD::Belly
{
	namespace
	{
		using Clock = std::chrono::steady_clock;

		struct Entry
		{
			std::string text;    // the finished lines
			std::string told;    // the last text a prompt got (for the log)
			int         pass{ 0 };
		};

		std::mutex                     g_mx;
		std::map<std::uint32_t, Entry> g_all;            // under g_mx
		int                            g_pass{ 0 };      // under g_mx
		Clock::time_point              g_lastPass{};     // under g_mx; default = no pass since the load
		bool                           g_native{ false };

		std::string Str(const nlohmann::json& j, const char* k)
		{
			const auto it = j.find(k);
			return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
		}
		int Num(const nlohmann::json& j, const char* k)
		{
			const auto it = j.find(k);
			return it != j.end() && it->is_number() ? it->get<int>() : 0;
		}

		std::string Render(const std::string& a_json)
		{
			const auto j = nlohmann::json::parse(a_json, nullptr, false);
			if (!j.is_object()) return "";
			const int level = Num(j, "level"), pct = Num(j, "pct");
			std::string t = "## Your Body\n";
			if (level == 4) t += "Your own belly is stretched past what it can hold, round, taut and aching with the cum inside you.\n";
			else if (level == 3) t += fmt::format("Your own belly is hugely swollen, heavy and taut with the cum inside you (about {}% of all you can hold). Nobody could miss it.\n", pct);
			else if (level == 2) t += fmt::format("Your own belly is visibly swollen with the cum inside you (about {}% of all you can hold). It shows, and you feel its weight when you move.\n", pct);
			else t += "You can feel cum inside you, though not enough to show.\n";
			if (const auto it = j.find("organs"); it != j.end() && it->is_array()) {
				for (const auto& o : *it) {
					if (!o.is_object()) continue;
					const auto id = Str(o, "id");
					const int  size = Num(o, "size"), hold = Num(o, "hold");
					t += std::string("- Your ") + (id == "colon" ? "bowels" : id == "stomach" ? "stomach" : "womb") + ": " +
					     (size == 4 ? "overfull" : size == 3 ? "nearly full" : size == 2 ? "heavy, about half full" : "a little");
					if (const auto f = o.find("from"); f != o.end() && f->is_object())
						if (const auto names = Str(*f, "names"); !names.empty())
							t += std::string(", ") + (Num(*f, "mixed") == 1 ? "some of it " : "") + "left by a creature (" + names + ")";
					t += ".";
					if (hold == 2) t += " It is coming out of you right now and you cannot stop it.";
					else if (hold == 1) t += " You cannot hold it much longer: it wants out soon.";
					else if (hold == 3) t += " It wants out, but your plug keeps it in.";
					t += "\n";
				}
			}
			if (level > 1)
				t += "This is your body, felt from the inside. When the swollen belly comes up, it is yours: say \"my belly\", and never remark on it as if you were looking at someone else.\n";
			return t;
		}

		// "" = not known (no level pass since the load, or none for 90 s: the prompt falls back to the script's answer);
		// "none" = known, and they carry nothing.
		std::string Answer(RE::Actor* a)
		{
			if (!a) return "";
			const auto id = a->GetFormID();
			std::lock_guard lk(g_mx);
			if (g_lastPass == Clock::time_point{} || Clock::now() - g_lastPass > std::chrono::seconds(90)) return "";
			const auto it = g_all.find(id);
			if (it == g_all.end() || it->second.text.empty()) return "none";
			auto& e = it->second;
			if (e.told != e.text) {
				e.told = e.text;
				std::string one = e.text;
				for (auto& c : one)
					if (c == '\n') c = '|';
				SKSE::log::info("[DeDService] BELLY-TOLD {:08X}: {} -- S545", id, one);
			}
			return e.text;
		}

		struct Sink : RE::BSTEventSink<SKSE::ModCallbackEvent>
		{
			RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent* e, RE::BSTEventSource<SKSE::ModCallbackEvent>*) override
			{
				if (!e) return RE::BSEventNotifyControl::kContinue;
				const std::string_view name(e->eventName.c_str() ? e->eventName.c_str() : "");
				if (_stricmp(name.data(), "DeD_BellyFacts") == 0) {
					if (e->sender) {
						const std::string json(e->strArg.c_str() ? e->strArg.c_str() : "");
						auto text = json.empty() ? std::string() : Render(json);
						std::lock_guard lk(g_mx);
						auto& en = g_all[e->sender->GetFormID()];
						if (en.text != text) SKSE::log::info("[DeDService] BELLY-SET {:08X}: {} -- S545", e->sender->GetFormID(), json.empty() ? "nothing" : json);
						en.text = std::move(text);
						en.pass = g_pass;
					}
				} else if (_stricmp(name.data(), "DeD_BellyPass") == 0) {
					const bool begin = e->strArg.c_str() && _stricmp(e->strArg.c_str(), "begin") == 0;
					bool       ask = false;
					{
						std::lock_guard lk(g_mx);
						if (begin) {
							++g_pass;
							ask = !g_native;
						} else {
							// everyone this pass did not name is off FHU's list: they carry nothing
							for (auto it = g_all.begin(); it != g_all.end();) {
								if (it->second.pass != g_pass) {
									SKSE::log::info("[DeDService] BELLY-SET {:08X}: off the list -- S545", it->first);
									it = g_all.erase(it);
								} else {
									++it;
								}
							}
							g_lastPass = Clock::now();
						}
					}
					if (ask) {   // the prompt calls get_ded_belly either way: the script registers an empty one
						if (auto* t = SKSE::GetTaskInterface())
							t->AddTask([]() {
								SKSE::ModCallbackEvent ev{ "DeD_BellyNoNative", "", 0.0f, nullptr };
								if (auto* s = SKSE::GetModCallbackEventSource()) s->SendEvent(&ev);
							});
					}
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};
		Sink g_sink;
	}

	void Init(HMODULE a_skyrimNet, int a_version)
	{
		using Fn = bool (*)(const char*, const char*, std::function<std::string(RE::Actor*)>);
		const auto reg = a_skyrimNet && a_version >= 5 ? reinterpret_cast<Fn>(GetProcAddress(a_skyrimNet, "PublicRegisterDecorator")) : nullptr;
		g_native = reg && reg("get_ded_belly", "DeD Fill Her Up: the actor's own body, as finished lines; none when they carry nothing, empty when not known",
			[](RE::Actor* a) -> std::string { return Answer(a); });
		if (auto* src = SKSE::GetModCallbackEventSource()) src->AddEventSink(&g_sink);
		SKSE::log::info("[DeDService] decorator get_ded_belly {} (S545).", g_native ? "registered natively" : "not registered natively - the script registers an empty one");
	}

	void OnPreLoad()
	{
		std::lock_guard lk(g_mx);
		g_all.clear();
		g_lastPass = {};
	}
}
