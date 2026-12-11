// DeD Dirty Talk - custom kinks and elements (spec 4.9, leg DT-3b, S482).
// The player's own items live in Data/SKSE/Plugins/DeD/DirtyTalkCustom.json (all saves, written by the panel); packs are
// every Data/SKSE/Plugins/DeD/DirtyTalk/*.json, read-only, in name order. Every player-written string passes the text
// check (4.9 E): ASCII, { } neutralized, length cut, refused with an age word. Adults only (R0). ASCII only.
#include "PCH.h"
#include "Custom.h"
#include "Kinks.h"
#include "Module.h"
#include "Tags.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>

#include <nlohmann/json.hpp>

namespace DT
{
	namespace
	{
		constexpr const char* kOwnFile = "Data/SKSE/Plugins/DeD/DirtyTalkCustom.json";
		constexpr const char* kPackDir = "Data/SKSE/Plugins/DeD/DirtyTalk";
		constexpr std::size_t kName = 32, kText = 120;

		std::mutex                 g_mx;
		std::vector<CustomKink>    g_kinks;      // own first, then packs
		std::vector<CustomElement> g_elements;
		std::map<std::string, int> g_kinkIndex;  // id -> the kink's index in the kink set (Kinks.cpp)

		std::string Lower(std::string_view s)
		{
			std::string o(s);
			for (auto& c : o) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			return o;
		}

		std::string Slug(std::string_view s)
		{
			std::string o;
			for (char c : Lower(s)) {
				if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) o += c;
				else if (!o.empty() && o.back() != '-') o += '-';
			}
			while (!o.empty() && o.back() == '-') o.pop_back();
			if (o.size() > 40) o.resize(40);
			return o;
		}

		bool OneOf(const std::string& v, const char* list)
		{
			if (!list || !*list) return true;
			const std::string l = Lower(v);
			std::string_view s(list);
			while (!s.empty()) {
				const auto p = s.find(" / ");
				const auto w = s.substr(0, p);
				if (l == w) return true;
				if (p == std::string_view::npos) break;
				s.remove_prefix(p + 3);
			}
			return false;
		}

		const CondType* TypeOf(const std::string& k)
		{
			for (const auto& t : CondTypes())
				if (k == t.key) return &t;
			return nullptr;
		}

		// ---- the file shape (4.9 D) ----
		nlohmann::json KinkJson(const CustomKink& k)
		{
			return { { "id", k.id }, { "name", k.name }, { "description", k.desc }, { "cues", { k.cues[0], k.cues[1], k.cues[2] } } };
		}
		nlohmann::json ElementJson(const CustomElement& e)
		{
			nlohmann::json conds = nlohmann::json::array();
			for (const auto& c : e.conds) conds.push_back({ { "type", c.kind }, { "value", c.value }, { "not", c.neg }, { "partner", c.partner } });
			nlohmann::json cells = nlohmann::json::array();
			for (const auto& c : e.cells) cells.push_back(c);
			return { { "id", e.id }, { "name", e.name }, { "importance", e.weight }, { "everyday", e.everyday }, { "cells", cells }, { "kink", e.kink },
				{ "conditions", conds } };
		}

		std::string Str(const nlohmann::json& j, const char* k)
		{
			return j.contains(k) && j[k].is_string() ? j[k].get<std::string>() : std::string{};
		}

		// a checked string, or nullopt (the age word)
		std::optional<std::string> Checked(const std::string& a_raw, std::size_t a_most)
		{
			auto s = CleanText(a_raw, a_most);
			if (AgeWord(s)) return std::nullopt;
			return s;
		}

		struct Loaded { std::vector<CustomKink> kinks; std::vector<CustomElement> elements; int skipped = 0; };

		void ReadFile(const std::filesystem::path& a_path, bool a_own, Loaded& a_out, std::set<std::string>& a_kinkIds, std::set<std::string>& a_elIds)
		{
			std::ifstream in(a_path, std::ios::binary);
			if (!in) return;
			const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
			const auto j = nlohmann::json::parse(text, nullptr, false, true);
			const std::string file = a_path.filename().string();
			if (!j.is_object()) {
				SKSE::log::warn("{} custom skipped {}: not a JSON object", kTag, file);
				return;
			}
			std::string pack = a_own ? std::string{} : CleanText(Str(j, "pack"), kName);
			if (!a_own && pack.empty()) pack = a_path.stem().string();
			const auto skip = [&](const std::string& id, const std::string& why) {
				++a_out.skipped;
				SKSE::log::info("{} custom skipped {}/{}: {} -- S482", kTag, a_own ? "own" : pack, id, why);
			};
			if (j.contains("kinks") && j["kinks"].is_array()) {
				for (const auto& k : j["kinks"]) {
					if (!k.is_object()) continue;
					CustomKink c;
					const auto name = Checked(Str(k, "name"), kName);
					c.id = Slug(Str(k, "id").empty() ? Str(k, "name") : Str(k, "id"));
					if (c.id.empty() || !name || name->empty()) {
						skip(c.id, name ? "no name" : "age word in name");
						continue;
					}
					c.name = *name;
					bool bad = false;
					if (auto d = Checked(Str(k, "description"), kText)) c.desc = *d;
					else bad = true;
					if (k.contains("cues") && k["cues"].is_array())
						for (std::size_t i = 0; i < 3 && i < k["cues"].size(); ++i) {
							if (!k["cues"][i].is_string()) continue;
							if (auto t = Checked(k["cues"][i].get<std::string>(), kText)) c.cues[i] = *t;
							else bad = true;
						}
					if (bad) {
						skip(c.id, "age word");
						continue;
					}
					if (a_kinkIds.contains(c.id)) {
						skip(c.id, "the id is taken (the first loaded wins)");
						continue;
					}
					if (a_out.kinks.size() >= kCustomMaxKinks) {
						skip(c.id, "40 custom kinks already");
						continue;
					}
					c.pack = pack;
					a_kinkIds.insert(c.id);
					a_out.kinks.push_back(std::move(c));
				}
			}
			if (j.contains("elements") && j["elements"].is_array()) {
				for (const auto& k : j["elements"]) {
					if (!k.is_object()) continue;
					CustomElement e;
					const auto name = Checked(Str(k, "name"), kName);
					e.id = Slug(Str(k, "id").empty() ? Str(k, "name") : Str(k, "id"));
					if (e.id.empty() || !name || name->empty()) {
						skip(e.id, name ? "no name" : "age word in name");
						continue;
					}
					e.name = *name;
					bool bad = false;
					e.weight = k.contains("importance") && k["importance"].is_number() ? std::clamp(k["importance"].get<int>(), 0, 100) : 50;
					e.everyday = k.contains("everyday") && k["everyday"].is_boolean() && k["everyday"].get<bool>();
					if (k.contains("cells") && k["cells"].is_array())
						for (std::size_t i = 0; i < 6 && i < k["cells"].size(); ++i) {
							if (!k["cells"][i].is_string()) continue;
							if (auto t = Checked(k["cells"][i].get<std::string>(), kText)) e.cells[i] = *t;
							else bad = true;
						}
					e.kink = Lower(CleanText(Str(k, "kink"), 64));
					if (k.contains("conditions") && k["conditions"].is_array())
						for (const auto& c : k["conditions"]) {
							if (!c.is_object() || e.conds.size() >= kCustomMaxConds) continue;
							CustomCond cc;
							cc.kind = Lower(Str(c, "type"));
							const auto* t = TypeOf(cc.kind);
							if (!t) {
								skip(e.id, "unknown condition " + cc.kind);
								bad = true;
								break;
							}
							if (auto v = Checked(Str(c, "value"), 80)) cc.value = *v;
							else bad = true;
							cc.neg = c.contains("not") && c["not"].is_boolean() && c["not"].get<bool>();
							cc.partner = c.contains("partner") && c["partner"].is_boolean() && c["partner"].get<bool>();
							e.conds.push_back(std::move(cc));
						}
					if (bad) {
						skip(e.id, "age word or a bad condition");
						continue;
					}
					if (a_elIds.contains(e.id)) {
						skip(e.id, "the id is taken (the first loaded wins)");
						continue;
					}
					if (a_out.elements.size() >= kCustomMaxElements) {
						skip(e.id, "24 custom elements already");
						continue;
					}
					e.pack = pack;
					a_elIds.insert(e.id);
					a_out.elements.push_back(std::move(e));
				}
			}
		}

		bool SaveOwn()   // under g_mx
		{
			nlohmann::json kinks = nlohmann::json::array(), els = nlohmann::json::array();
			for (const auto& k : g_kinks)
				if (k.pack.empty()) kinks.push_back(KinkJson(k));
			for (const auto& e : g_elements)
				if (e.pack.empty()) els.push_back(ElementJson(e));
			std::error_code ec;
			std::filesystem::create_directories(std::filesystem::path(kOwnFile).parent_path(), ec);
			std::ofstream out(kOwnFile, std::ios::binary | std::ios::trunc);
			if (!out) {
				SKSE::log::error("{} cannot write {}", kTag, kOwnFile);
				return false;
			}
			out << nlohmann::json{ { "version", 1 }, { "pack", "My own" }, { "author", "" }, { "kinks", kinks }, { "elements", els } }
					   .dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
			return true;
		}

		CustomKink* OwnKink(const std::string& id)
		{
			for (auto& k : g_kinks)
				if (k.id == id && k.pack.empty()) return &k;
			return nullptr;
		}
		CustomElement* OwnElement(const std::string& id)
		{
			for (auto& e : g_elements)
				if (e.id == id && e.pack.empty()) return &e;
			return nullptr;
		}

		std::string FreeId(const std::string& a_base, bool a_kink)
		{
			const auto taken = [&](const std::string& id) {
				if (a_kink) return std::any_of(g_kinks.begin(), g_kinks.end(), [&](const CustomKink& k) { return k.id == id; });
				return std::any_of(g_elements.begin(), g_elements.end(), [&](const CustomElement& e) { return e.id == id; });
			};
			if (!taken(a_base)) return a_base;
			for (int n = 2; n < 100; ++n)
				if (const auto id = std::format("{}-{}", a_base, n); !taken(id)) return id;
			return {};
		}

		std::string Saved(bool a_replaced, bool a_cut, std::size_t a_most)
		{
			if (!SaveOwn()) return "Not saved: the file could not be written.";
			if (a_cut) return std::format("Saved, cut to {} characters.", a_most);
			return a_replaced ? "Saved; special characters were replaced." : "Saved.";
		}
	}

	// ---- the text check ----
	bool AgeWord(std::string_view a_text)
	{
		static const std::set<std::string> kWords = { "child", "children", "kid", "kids", "minor", "minors", "underage", "teen", "teens", "teenage",
			"teenager", "preteen", "loli", "lolita", "shota", "schoolgirl", "schoolboy", "toddler", "infant", "pubescent", "prepubescent", "ageplay" };
		static const std::set<std::pair<std::string, std::string>> kPairs = { { "age", "play" }, { "little", "girl" }, { "little", "boy" } };
		std::vector<std::string> w;
		std::string cur;
		for (char c : a_text) {
			const auto u = static_cast<unsigned char>(c);
			if (std::isalnum(u)) cur += static_cast<char>(std::tolower(u));
			else if (!cur.empty()) {
				w.push_back(cur);
				cur.clear();
			}
		}
		if (!cur.empty()) w.push_back(cur);
		const auto under18 = [](const std::string& s) {
			return !s.empty() && s.size() <= 2 && std::all_of(s.begin(), s.end(), [](char c) { return c >= '0' && c <= '9'; }) && std::stoi(s) < 18;
		};
		for (std::size_t i = 0; i < w.size(); ++i) {
			if (kWords.contains(w[i])) return true;
			if (i + 1 < w.size() && kPairs.contains({ w[i], w[i + 1] })) return true;
			// "16yo", "16 yo", "16 years old", "16 year old", "16-year-old"
			if (w[i].size() > 2 && w[i].ends_with("yo") && under18(w[i].substr(0, w[i].size() - 2))) return true;
			if (under18(w[i]) && i + 1 < w.size()) {
				if (w[i + 1] == "yo" || w[i + 1] == "yrs" || w[i + 1] == "yr") return true;
				if ((w[i + 1] == "year" || w[i + 1] == "years") && i + 2 < w.size() && w[i + 2] == "old") return true;
			}
		}
		return false;
	}

	std::string CleanText(std::string_view t, std::size_t a_most, bool* a_replaced, bool* a_cut)
	{
		bool replaced = false;
		std::string s;
		for (std::size_t i = 0; i < t.size(); ++i) {
			const auto u = static_cast<unsigned char>(t[i]);
			if (u == 0xE2 && i + 2 < t.size() && static_cast<unsigned char>(t[i + 1]) == 0x80) {   // curly quotes, dashes, ellipsis
				const auto k = static_cast<unsigned char>(t[i + 2]);
				s += k == 0x98 || k == 0x99 ? "'" : k == 0x9C || k == 0x9D ? "\"" : k == 0x93 || k == 0x94 ? "-" : k == 0xA6 ? "..." : "?";
				i += 2;
				replaced = true;
			} else if (u < 32 || u == 127) {
				s += ' ';
			} else if (u > 127) {
				if ((u & 0xC0) != 0x80) s += '?';
				replaced = true;
			} else {
				s += t[i] == '{' ? '(' : t[i] == '}' ? ')' : t[i];   // SkyrimNet reads { as a template
			}
		}
		const auto a = s.find_first_not_of(' ');
		s = a == std::string::npos ? std::string{} : s.substr(a, s.find_last_not_of(' ') - a + 1);
		const bool cut = s.size() > a_most;
		if (cut) s.resize(a_most);
		if (a_replaced) *a_replaced = replaced;
		if (a_cut) *a_cut = cut;
		return s;
	}

	// ---- condition types (4.9 C; labels are draft text) ----
	const std::vector<CondType>& CondTypes()
	{
		static const std::vector<CondType> k = {
			{ "words", "Scene words", "" },
			{ "kind", "Partner kind", "creature / humanoid / male / female" },
			{ "race", "Partner race", "" },
			{ "rel", "Relationship", "" },
			{ "state", "DeD state", "cum / inflation / bound / downed / spanked / tattooed / tears" },
			{ "count", "Headcount at least", "2 / 3 / 4 / 5 / 6 / 7 / 8 / 9 / 10" },
			{ "watched", "Watched", "" },
			{ "place", "Place", "public / exterior / interior" },
			{ "scene", "Scene kind", "forced / consensual" },
			{ "speaker", "Speaker", "male / female" },
		};
		return k;
	}

	std::string CondText(const CustomCond& c)
	{
		const auto* t = TypeOf(c.kind);
		std::string s = std::format("{}{}", c.neg ? "Not " : "", t ? t->label : c.kind.c_str());
		if (c.kind != "watched") s += ": " + (c.value.empty() ? std::string("(no value)") : c.value);
		if (c.kind == "state" && c.partner) s += " (on a partner)";
		return s;
	}

	// ---- the store ----
	void CustomInit()
	{
		Loaded out;
		std::set<std::string> kinkIds, elIds;
		ReadFile(kOwnFile, true, out, kinkIds, elIds);
		const auto own = std::make_pair(out.kinks.size(), out.elements.size());
		std::vector<std::filesystem::path> packs;
		std::error_code ec;
		for (const auto& f : std::filesystem::directory_iterator(kPackDir, ec))
			if (f.is_regular_file() && Lower(f.path().extension().string()) == ".json") packs.push_back(f.path());
		std::sort(packs.begin(), packs.end());
		for (const auto& p : packs) ReadFile(p, false, out, kinkIds, elIds);
		std::lock_guard lk(g_mx);
		g_kinks = std::move(out.kinks);
		g_elements = std::move(out.elements);
		g_kinkIndex.clear();
		for (const auto& k : g_kinks) {
			const int i = KinksAddCustom(k.id, k.name, k.desc);
			if (i >= 0) g_kinkIndex[k.id] = i;
		}
		SKSE::log::info("{} custom loaded: {} kinks, {} elements (own {}, packs {}), skipped {} -- S482", kTag, g_kinks.size(), g_elements.size(),
			own.first + own.second, g_kinks.size() + g_elements.size() - own.first - own.second, out.skipped);
	}

	std::vector<CustomKink> CustomKinks()
	{
		std::lock_guard lk(g_mx);
		return g_kinks;
	}

	std::vector<CustomElement> CustomElements()
	{
		std::lock_guard lk(g_mx);
		return g_elements;
	}

	std::optional<CustomKink> CustomKinkOf(std::string_view a_key)
	{
		if (!a_key.starts_with("custom:")) return std::nullopt;
		const std::string id(a_key.substr(7));
		std::lock_guard lk(g_mx);
		for (const auto& k : g_kinks)
			if (k.id == id) return k;
		return std::nullopt;
	}

	std::optional<CustomElement> CustomElementOf(const std::string& a_id)
	{
		std::lock_guard lk(g_mx);
		for (const auto& e : g_elements)
			if (e.id == a_id) return e;
		return std::nullopt;
	}

	// ---- panel edits ----
	std::string CustomNew(bool a_kink, const std::string& a_name, std::string& a_id)
	{
		a_id.clear();
		const auto name = CleanText(a_name, kName);
		if (name.empty()) return "Give it a name first.";
		if (AgeWord(name)) {
			SKSE::log::info("{} custom refused name: age word -- S482", kTag);
			return kAdultsOnly;
		}
		std::lock_guard lk(g_mx);
		const auto base = Slug(name);
		if (base.empty()) return "The name needs a letter or a number.";
		const auto id = FreeId(base, a_kink);
		if (id.empty()) return "That name is taken too many times.";
		if (a_kink) {
			if (g_kinks.size() >= kCustomMaxKinks) return "There are 40 custom kinks already.";
			const int i = KinksAddCustom(id, name, "");
			if (i < 0) return "There are 40 custom kinks already.";
			CustomKink k;
			k.id = id;
			k.name = name;
			const auto own = std::count_if(g_kinks.begin(), g_kinks.end(), [](const CustomKink& x) { return x.pack.empty(); });
			g_kinks.insert(g_kinks.begin() + own, std::move(k));   // own items first
			g_kinkIndex[id] = i;
		} else {
			if (g_elements.size() >= kCustomMaxElements) return "There are 24 custom elements already.";
			CustomElement e;
			e.id = id;
			e.name = name;
			const auto own = std::count_if(g_elements.begin(), g_elements.end(), [](const CustomElement& x) { return x.pack.empty(); });
			g_elements.insert(g_elements.begin() + own, std::move(e));
		}
		a_id = id;
		SKSE::log::info("{} custom {} created: {} ({}) -- S482", kTag, a_kink ? "kink" : "element", id, name);
		return SaveOwn() ? "Created." : "Not saved: the file could not be written.";
	}

	std::string CustomSet(bool a_kink, const std::string& a_id, const std::string& a_field, const std::string& a_text)
	{
		std::lock_guard lk(g_mx);
		bool replaced = false, cut = false;
		const std::size_t most = a_field == "name" ? kName : a_field.ends_with(".value") ? 80 : kText;
		const auto text = CleanText(a_text, most, &replaced, &cut);
		if (AgeWord(text)) {
			SKSE::log::info("{} custom refused {}: age word -- S482", kTag, a_field);
			return kAdultsOnly;
		}
		SKSE::log::info("{} custom {} {} {}: {} -- S482", kTag, a_kink ? "kink" : "element", a_id, a_field, text);
		if (a_kink) {
			auto* k = OwnKink(a_id);
			if (!k) return "Only your own items can be changed.";
			if (a_field == "name") {
				if (text.empty()) return "The name cannot be empty.";
				k->name = text;
			} else if (a_field == "desc") {
				k->desc = text;
			} else if (a_field.starts_with("cue") && a_field.size() == 4 && a_field[3] >= '0' && a_field[3] <= '2') {
				k->cues[a_field[3] - '0'] = text;
			} else {
				return "Unknown field.";
			}
			if (auto it = g_kinkIndex.find(a_id); it != g_kinkIndex.end()) KinksUpdateCustom(it->second, k->name, k->desc);
			return Saved(replaced, cut, most);
		}
		auto* e = OwnElement(a_id);
		if (!e) return "Only your own items can be changed.";
		if (a_field == "name") {
			if (text.empty()) return "The name cannot be empty.";
			e->name = text;
		} else if (a_field == "weight") {
			try {
				e->weight = std::clamp(std::stoi(text), 0, 100);
			} catch (...) {
				return "Importance is a number from 0 to 100.";
			}
		} else if (a_field == "everyday") {
			e->everyday = !e->everyday;
		} else if (a_field == "kink") {
			e->kink = Lower(text);
		} else if (a_field.starts_with("cell") && a_field.size() == 5 && a_field[4] >= '0' && a_field[4] <= '5') {
			e->cells[a_field[4] - '0'] = text;
		} else if (a_field == "c.add") {
			if (e->conds.size() >= kCustomMaxConds) return "Three conditions at most.";
			e->conds.push_back({ "words", "", false, false });
		} else if (a_field.size() > 3 && a_field[0] == 'c' && a_field[1] >= '0' && a_field[1] <= '2' && a_field[2] == '.') {
			const auto i = static_cast<std::size_t>(a_field[1] - '0');
			if (i >= e->conds.size()) return "No such condition.";
			auto& c = e->conds[i];
			const auto what = a_field.substr(3);
			if (what == "remove") e->conds.erase(e->conds.begin() + static_cast<std::ptrdiff_t>(i));
			else if (what == "not") c.neg = !c.neg;
			else if (what == "partner") c.partner = !c.partner;
			else if (what == "kind") {
				if (!TypeOf(text)) return "Unknown condition.";
				if (c.kind != text) c.value.clear();
				c.kind = text;
			} else if (what == "value") {
				const auto* t = TypeOf(c.kind);
				if (t && *t->values && !OneOf(text, t->values)) return std::format("Not saved: use one of {}.", t->values);
				c.value = t && *t->values ? Lower(text) : text;
			} else {
				return "Unknown field.";
			}
		} else {
			return "Unknown field.";
		}
		return Saved(replaced, cut, most);
	}

	std::string CustomDelete(bool a_kink, const std::string& a_id)
	{
		std::lock_guard lk(g_mx);
		if (a_kink) {
			const auto it = std::find_if(g_kinks.begin(), g_kinks.end(), [&](const CustomKink& k) { return k.id == a_id && k.pack.empty(); });
			if (it == g_kinks.end()) return "Only your own items can be deleted.";
			if (auto x = g_kinkIndex.find(a_id); x != g_kinkIndex.end()) {
				KinksGoneCustom(x->second);   // characters keep it this session; it is dropped at the next game start
				g_kinkIndex.erase(x);
			}
			g_kinks.erase(it);
		} else {
			const auto it = std::find_if(g_elements.begin(), g_elements.end(), [&](const CustomElement& e) { return e.id == a_id && e.pack.empty(); });
			if (it == g_elements.end()) return "Only your own items can be deleted.";
			g_elements.erase(it);
		}
		SKSE::log::info("{} custom {} deleted: {} -- S482", kTag, a_kink ? "kink" : "element", a_id);
		return SaveOwn() ? "Deleted." : "Not saved: the file could not be written.";
	}

	std::string CustomCopy(bool a_kink, const std::string& a_id, std::string& a_newId)
	{
		a_newId.clear();
		std::unique_lock lk(g_mx);
		if (a_kink) {
			const auto it = std::find_if(g_kinks.begin(), g_kinks.end(), [&](const CustomKink& k) { return k.id == a_id && !k.pack.empty(); });
			if (it == g_kinks.end()) return "Nothing to copy.";
			if (g_kinks.size() >= kCustomMaxKinks) return "There are 40 custom kinks already.";
			CustomKink k = *it;
			k.pack.clear();
			k.id = FreeId(k.id + "-mine", true);
			const int i = KinksAddCustom(k.id, k.name, k.desc);
			if (k.id.empty() || i < 0) return "Could not copy it.";
			g_kinkIndex[k.id] = i;
			a_newId = k.id;
			const auto own = std::count_if(g_kinks.begin(), g_kinks.end(), [](const CustomKink& x) { return x.pack.empty(); });
			g_kinks.insert(g_kinks.begin() + own, std::move(k));
		} else {
			const auto it = std::find_if(g_elements.begin(), g_elements.end(), [&](const CustomElement& e) { return e.id == a_id && !e.pack.empty(); });
			if (it == g_elements.end()) return "Nothing to copy.";
			if (g_elements.size() >= kCustomMaxElements) return "There are 24 custom elements already.";
			CustomElement e = *it;
			e.pack.clear();
			e.id = FreeId(e.id + "-mine", false);
			if (e.id.empty()) return "Could not copy it.";
			a_newId = e.id;
			const auto own = std::count_if(g_elements.begin(), g_elements.end(), [](const CustomElement& x) { return x.pack.empty(); });
			g_elements.insert(g_elements.begin() + own, std::move(e));
		}
		SKSE::log::info("{} custom {} copied: {} -> {} -- S482", kTag, a_kink ? "kink" : "element", a_id, a_newId);
		return SaveOwn() ? "Copied to your own; change it there." : "Not saved: the file could not be written.";
	}
}
