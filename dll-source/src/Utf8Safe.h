#pragma once
// S380 A2 (the full audit): game strings are not guaranteed UTF-8 - English and Western-language Skyrim data is
// Windows-1252 (an accented or sharp-s name, a curly apostrophe in a mod's NPC name). nlohmann's dump() throws on such
// bytes, and an exception inside an SKSE callback (the menu open, an encounter decision, the save) ends the game.
// utf8safe::Dump converts every string in the JSON that is not valid UTF-8 from Windows-1252 and never throws.
// The same file ships in each DeD DLL's src folder. ASCII only.
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

namespace utf8safe
{
	inline bool Valid(std::string_view a_s)
	{
		std::size_t i = 0;
		const std::size_t n = a_s.size();
		while (i < n) {
			const auto c = static_cast<unsigned char>(a_s[i]);
			std::size_t need = 0;
			if (c < 0x80) need = 0;
			else if (c >= 0xC2 && c <= 0xDF) need = 1;
			else if (c >= 0xE0 && c <= 0xEF) need = 2;
			else if (c >= 0xF0 && c <= 0xF4) need = 3;
			else return false;
			for (std::size_t k = 1; k <= need; ++k) {
				if (i + k >= n) return false;
				const auto d = static_cast<unsigned char>(a_s[i + k]);
				if ((d & 0xC0) != 0x80) return false;
			}
			if (need == 2) {
				const auto d = static_cast<unsigned char>(a_s[i + 1]);
				if (c == 0xE0 && d < 0xA0) return false;   // overlong
				if (c == 0xED && d > 0x9F) return false;   // surrogates
			} else if (need == 3) {
				const auto d = static_cast<unsigned char>(a_s[i + 1]);
				if (c == 0xF0 && d < 0x90) return false;
				if (c == 0xF4 && d > 0x8F) return false;
			}
			i += need + 1;
		}
		return true;
	}

	inline void Append(std::string& a_out, unsigned int a_cp)
	{
		if (a_cp < 0x80) {
			a_out += static_cast<char>(a_cp);
		} else if (a_cp < 0x800) {
			a_out += static_cast<char>(0xC0 | (a_cp >> 6));
			a_out += static_cast<char>(0x80 | (a_cp & 0x3F));
		} else {
			a_out += static_cast<char>(0xE0 | (a_cp >> 12));
			a_out += static_cast<char>(0x80 | ((a_cp >> 6) & 0x3F));
			a_out += static_cast<char>(0x80 | (a_cp & 0x3F));
		}
	}

	// Windows-1252 -> UTF-8 (0x80-0x9F through the code page's own table; an unassigned byte becomes '?')
	inline std::string From1252(std::string_view a_s)
	{
		static constexpr unsigned int k80[32] = { 0x20AC, 0x3F, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
			0x2039, 0x0152, 0x3F, 0x017D, 0x3F, 0x3F, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161,
			0x203A, 0x0153, 0x3F, 0x017E, 0x0178 };
		std::string out;
		out.reserve(a_s.size() + 8);
		for (const char ch : a_s) {
			const auto c = static_cast<unsigned char>(ch);
			if (c < 0x80) out += ch;
			else if (c < 0xA0) Append(out, k80[c - 0x80]);
			else Append(out, c);
		}
		return out;
	}

	// a game string as UTF-8: kept when it already is, else read as Windows-1252
	inline std::string Text(std::string_view a_s) { return Valid(a_s) ? std::string(a_s) : From1252(a_s); }
	inline std::string Text(const char* a_s) { return a_s ? Text(std::string_view(a_s)) : std::string(); }

	inline void Fix(nlohmann::json& a_j)
	{
		if (a_j.is_string()) {
			auto& s = a_j.get_ref<std::string&>();
			if (!Valid(s)) s = From1252(s);
		} else if (a_j.is_array()) {
			for (auto& x : a_j) Fix(x);
		} else if (a_j.is_object()) {
			bool badKey = false;
			for (auto it = a_j.begin(); it != a_j.end(); ++it) {
				Fix(it.value());
				if (!Valid(it.key())) badKey = true;
			}
			if (badKey) {
				nlohmann::json fixed = nlohmann::json::object();
				for (auto it = a_j.begin(); it != a_j.end(); ++it) fixed[Text(it.key())] = std::move(it.value());
				a_j = std::move(fixed);
			}
		}
	}

	// dump() that cannot throw on game text: non-UTF-8 strings are converted first, anything left is replaced
	inline std::string Dump(nlohmann::json a_j, int a_indent = -1)
	{
		Fix(a_j);
		return a_j.dump(a_indent, ' ', false, nlohmann::json::error_handler_t::replace);
	}
}
