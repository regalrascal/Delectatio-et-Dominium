// BodyChart -- see BodyChart.h. S520 (body charts leg 1b). ASCII only.
#include "PCH.h"
#include "BodyChart.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <nlohmann/json.hpp>

#include "Skeleton.h"
#include "Utf8Safe.h"

// RaceMenu / SKEE public plugin interface (external/skee, unchanged copy); its forward declarations stay in SKEE::.
namespace SKEE
{
#include "../external/skee/IPluginInterface.h"
}

namespace DeD
{
	namespace
	{
		using json = nlohmann::json;

		constexpr std::size_t kMaxActors = 256;    // per save: the oldest-touched actor is dropped past this
		constexpr std::size_t kMaxPeople = 8;      // per actor and channel: the longest-quiet contributor is dropped
		constexpr std::size_t kMaxShown  = 6;      // contributor cards on the page

		std::string Name(RE::Actor* a_actor)
		{
			const char* n = a_actor ? a_actor->GetDisplayFullName() : nullptr;
			return utf8safe::Text(n ? n : "");
		}

		// The creature classes FHU gives effects to, told by the race's skeleton (the Skeleton.h approach); any other
		// creature is named by its race. "" for a person.
		std::string CreatureClass(RE::Actor* a_actor, bool& a_creature)
		{
			a_creature = a_actor && !IsPerson(a_actor);
			if (!a_creature) return {};
			if (auto* race = a_actor->GetRace()) {
				static const std::pair<const char*, const char*> kClasses[] = {
					{ "actors\\dragon\\", "Dragon" }, { "actors\\frostbitespider\\", "Spider" }, { "actors\\troll\\", "Troll" },
					{ "actors\\draugr\\", "Draugr" }, { "actors\\chaurusflyer\\", "Chaurus" }, { "actors\\chaurus\\", "Chaurus" },
					{ "actors\\bear\\", "Bear" },
				};
				for (auto& m : race->skeletonModels) {
					const char* p = m.GetModel();
					if (!p || !*p) continue;
					if (SkelPathIs(p, "meshes\\", true)) p += 7;
					for (auto& c : kClasses)
						if (SkelPathIs(p, c.first, true)) return c.second;
				}
				const char* rn = race->GetFullName();
				if (rn && *rn) return utf8safe::Text(rn);
			}
			return "Creature";
		}

		// --- the cosave buffer --------------------------------------------------------------------------------
		struct Writer
		{
			std::vector<std::uint8_t> b;
			template <class T> void Put(T v) { const auto* p = reinterpret_cast<const std::uint8_t*>(&v); b.insert(b.end(), p, p + sizeof(T)); }
			void Str(const std::string& s)
			{
				const auto n = static_cast<std::uint16_t>(std::min<std::size_t>(s.size(), 0xFFFF));
				Put(n);
				b.insert(b.end(), s.begin(), s.begin() + n);
			}
		};
		struct Reader
		{
			const std::uint8_t* p;
			const std::uint8_t* e;
			bool ok = true;
			template <class T> T Get()
			{
				T v{};
				if (!ok || e - p < static_cast<std::ptrdiff_t>(sizeof(T))) { ok = false; return v; }
				std::memcpy(&v, p, sizeof(T));
				p += sizeof(T);
				return v;
			}
			std::string Str()
			{
				const auto n = Get<std::uint16_t>();
				if (!ok || e - p < n) { ok = false; return {}; }
				std::string s(reinterpret_cast<const char*>(p), n);
				p += n;
				return s;
			}
		};

		// "{m}" / "{n}" / "{zones}" in a module's text
		std::string Fill(std::string a_fmt, const std::string& a_key, const std::string& a_val)
		{
			for (std::size_t at = a_fmt.find(a_key); at != std::string::npos; at = a_fmt.find(a_key, at + a_val.size()))
				a_fmt.replace(at, a_key.size(), a_val);
			return a_fmt;
		}
		std::string Hex(std::uint32_t a_id)
		{
			char buf[16];
			std::snprintf(buf, sizeof(buf), "%08X", a_id);
			return buf;
		}
		double Clamp01(double v) { return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v); }
	}

	BodyChart& BodyChart::GetSingleton()
	{
		static BodyChart s;
		return s;
	}

	void BodyChart::QuerySkee()
	{
		SKEE::InterfaceExchangeMessage msg;
		auto* messaging = SKSE::GetMessagingInterface();
		if (messaging)
			messaging->Dispatch(SKEE::InterfaceExchangeMessage::kMessage_ExchangeInterface, &msg, sizeof(SKEE::InterfaceExchangeMessage*), "SKEE");
		SKEE::IBodyMorphInterface* bm = nullptr;
		if (msg.interfaceMap)
			bm = static_cast<SKEE::IBodyMorphInterface*>(msg.interfaceMap->QueryInterface("BodyMorph"));
		std::lock_guard lock(m_mutex);
		m_skee = bm;
		if (bm)
			SKSE::log::info("[DeD.Chart] RaceMenu body morphs available (SKEE BodyMorph v{}) -- shapes from morphs + weight (S520).", bm->GetVersion());
		else
			SKSE::log::info("[DeD.Chart] RaceMenu body morphs absent -- shapes from NPC weight only (S520).");
	}

	void BodyChart::Mark(RE::Actor* a_target, const std::string& a_channel, const std::string& a_zone, RE::Actor* a_source, float a_amount, double a_stamp)
	{
		if (!a_target || a_channel.empty() || a_zone.empty()) return;
		bool creature = false;
		std::string cls, name;
		if (a_source) {
			cls = CreatureClass(a_source, creature);
			name = Name(a_source);
		}
		std::lock_guard lock(m_mutex);
		if (!m_data.contains(a_target->GetFormID()) && m_data.size() >= kMaxActors) {
			// drop the actor touched longest ago
			auto oldest = m_data.end();
			double best = 1e300;
			for (auto it = m_data.begin(); it != m_data.end(); ++it)
				for (auto& [c, ch] : it->second)
					for (auto& [z, zn] : ch.zones)
						if (zn.stamp < best) { best = zn.stamp; oldest = it; }
			if (oldest != m_data.end()) m_data.erase(oldest);
		}
		auto& ch = m_data[a_target->GetFormID()][a_channel];
		auto& z = ch.zones[a_zone];
		z.stamp = a_stamp;
		z.amount += a_amount;
		if (a_source) {
			const auto id = a_source->GetFormID();
			auto it = std::find_if(ch.people.begin(), ch.people.end(), [&](const Person& p) { return p.id == id; });
			if (it == ch.people.end()) {
				if (ch.people.size() >= kMaxPeople) {
					auto q = std::min_element(ch.people.begin(), ch.people.end(), [](const Person& a, const Person& b) { return a.last < b.last; });
					ch.people.erase(q);
				}
				ch.people.push_back(Person{});
				it = ch.people.end() - 1;
				it->id = id;
			}
			it->name = name;
			it->cls = cls;
			it->creature = creature;
			it->loads += 1;
			it->last = a_stamp;
			it->zones[a_zone] += a_amount;
		}
		SKSE::log::info("[DeD.Chart] mark {:08X} {}:{} by {} ({}) at {:.0f} (S520)", a_target->GetFormID(), a_channel, a_zone,
			a_source ? name : std::string("-"), creature ? cls : std::string("person"), a_stamp);
	}

	void BodyChart::Clear(RE::Actor* a_target, const std::string& a_channel, const std::string& a_zone)
	{
		if (!a_target) return;
		std::lock_guard lock(m_mutex);
		auto it = m_data.find(a_target->GetFormID());
		if (it == m_data.end()) return;
		if (a_channel.empty()) {
			m_data.erase(it);
		} else if (a_zone.empty()) {
			it->second.erase(a_channel);
		} else if (auto c = it->second.find(a_channel); c != it->second.end()) {
			c->second.zones.erase(a_zone);
			auto& ppl = c->second.people;
			for (auto& p : ppl) p.zones.erase(a_zone);
			ppl.erase(std::remove_if(ppl.begin(), ppl.end(), [](const Person& p) { return p.zones.empty(); }), ppl.end());
			if (c->second.zones.empty()) it->second.erase(c);
		}
		if (it->second.empty()) m_data.erase(it);
		SKSE::log::info("[DeD.Chart] clear {:08X} {}:{} (S520)", a_target->GetFormID(), a_channel.empty() ? "*" : a_channel, a_zone.empty() ? "*" : a_zone);
	}

	std::vector<std::string> BodyChart::Expired(RE::Actor* a_target, const std::string& a_channel, double a_now, double a_lifetime)
	{
		std::vector<std::string> out;
		if (!a_target || a_lifetime <= 0.0) return out;
		std::lock_guard lock(m_mutex);
		auto it = m_data.find(a_target->GetFormID());
		if (it == m_data.end()) return out;
		auto c = it->second.find(a_channel);
		if (c == it->second.end()) return out;
		for (auto& [z, zn] : c->second.zones)
			if (zn.stamp > 0.0 && a_now - zn.stamp >= a_lifetime) out.push_back(z);
		return out;
	}

	std::string BodyChart::Sources(RE::Actor* a_target, const std::string& a_channel, const std::string& a_zone)
	{
		if (!a_target) return {};
		std::string names;
		bool person = false, any = false;
		{
			std::lock_guard lock(m_mutex);
			auto it = m_data.find(a_target->GetFormID());
			if (it == m_data.end()) return {};
			auto c = it->second.find(a_channel);
			if (c == it->second.end()) return {};
			std::vector<std::string> seen;
			for (auto& p : c->second.people) {
				if (!p.zones.contains(a_zone)) continue;
				any = true;
				if (!p.creature) { person = true; continue; }
				std::string n = p.cls.empty() ? "creature" : p.cls;
				for (auto& ch : n)
					if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
				if (std::find(seen.begin(), seen.end(), n) != seen.end()) continue;
				seen.push_back(n);
				names += (names.empty() ? "" : ", ") + n;
			}
		}
		if (!any) return {};
		return utf8safe::Dump(json{ { "names", names }, { "mixed", person && !names.empty() ? 1 : 0 } });
	}

	std::string BodyChart::Json(RE::Actor* a_target, const std::string& a_channel, const std::string& a_spec)
	{
		if (!a_target) return {};
		json spec = json::parse(a_spec, nullptr, false);
		if (spec.is_discarded() || !spec.is_object()) {
			SKSE::log::warn("[DeD.Chart] json: the spec for {} does not parse -- no chart (S520).", a_channel);
			return {};
		}
		const double now = spec.value("now", 0.0), life = spec.value("lifetime", 0.0);
		const std::string body = spec.value("body", std::string("female"));
		const json palette = spec.contains("palette") && spec["palette"].is_object() ? spec["palette"] : json::object();
		const json noFmt = "";

		json out = json::object();
		for (const char* k : { "kind", "body", "title", "caption", "swell" })
			if (spec.contains(k)) out[k] = spec[k];

		Channel ch;
		void* skee = nullptr;
		{
			std::lock_guard lock(m_mutex);
			skee = m_skee;
			if (auto it = m_data.find(a_target->GetFormID()); it != m_data.end())
				if (auto c = it->second.find(a_channel); c != it->second.end()) ch = c->second;
		}

		// the zones: the module's list, with time left from the ledger and creature colour by share
		std::map<std::string, std::string> labels;
		json zones = json::array();
		if (spec.contains("zones") && spec["zones"].is_array()) {
			for (auto z : spec["zones"]) {
				if (!z.is_object() || !z.contains("id")) continue;
				const std::string id = z.value("id", std::string());
				labels[id] = z.value("label", id);
				auto zn = ch.zones.find(id);
				if (zn != ch.zones.end() && life > 0.0 && !z.contains("level")) {
					const double left = zn->second.stamp + life - now;
					z["level"] = Clamp01(left / life);
					if (!z.contains("value") && spec.contains("valueFmt"))
						z["value"] = Fill(spec.value("valueFmt", std::string()), "{m}", std::to_string(std::max(1, static_cast<int>(std::ceil(left / 60.0)))));
				}
				if (!z.contains("level")) z["level"] = 1.0;
				// creature share in this zone: the strongest class with a colour
				float total = 0.0f;
				std::map<std::string, float> byCls;
				for (auto& p : ch.people)
					if (auto a = p.zones.find(id); a != p.zones.end()) {
						total += a->second;
						if (p.creature && palette.contains(p.cls)) byCls[p.cls] += a->second;
					}
				if (total > 0.0f && !byCls.empty()) {
					auto best = std::max_element(byCls.begin(), byCls.end(), [](auto& a, auto& b) { return a.second < b.second; });
					z["tint"] = { { "color", palette[best->first] }, { "share", best->second / total }, { "label", best->first } };
				}
				zones.push_back(z);
			}
		}
		out["zones"] = zones;

		// the contributors, newest first
		std::vector<Person> ppl = ch.people;
		std::sort(ppl.begin(), ppl.end(), [](const Person& a, const Person& b) { return a.last > b.last; });
		json people = json::array();
		for (auto& p : ppl) {
			if (people.size() >= kMaxShown) break;
			json z = json::array();
			std::string zl;
			for (auto& [id, amt] : p.zones)
				if (labels.contains(id)) {
					z.push_back(id);
					zl += (zl.empty() ? "" : ", ") + labels[id];
				}
			if (z.empty()) continue;
			json card = { { "id", "p" + Hex(p.id) }, { "name", p.name }, { "zones", z } };
			if (p.creature) {
				card["kind"] = "creature";
				card["creature"] = p.cls;
				if (palette.contains(p.cls)) card["tint"] = palette[p.cls];
			}
			const std::string fmt = spec.value(p.loads == 1 ? "note1" : "noteN", std::string());
			if (!fmt.empty()) {
				const int mins = std::max(0, static_cast<int>((now - p.last) / 60.0));
				card["note"] = Fill(Fill(Fill(fmt, "{n}", std::to_string(p.loads)), "{m}", std::to_string(mins)), "{zones}", zl);
			}
			people.push_back(card);
		}
		if (!people.empty()) out["people"] = people;

		// the target's own look: shape (body morphs + weight) and hair colour
		float weight = 50.0f;
		auto* npc = a_target->GetActorBase();
		if (npc) weight = npc->weight;
		const double w = Clamp01(weight / 100.0);
		double bust = 0.0, hips = 0.35 + 0.35 * w;
		std::string shapeFrom = "weight";
		if (body != "male") {
			bust = 0.3 + 0.45 * w;
			if (skee) {
				auto* bm = static_cast<SKEE::IBodyMorphInterface*>(skee);
				auto* ref = reinterpret_cast<SKEE::TESObjectREFR*>(static_cast<RE::TESObjectREFR*>(a_target));
				if (bm->HasMorphs(ref)) {
					const double b = bm->GetBodyMorphs(ref, "Breasts") + 0.5 * bm->GetBodyMorphs(ref, "BreastsFantasy") + 0.5 * bm->GetBodyMorphs(ref, "DoubleMelon");
					const double h = bm->GetBodyMorphs(ref, "Hips") + 0.5 * bm->GetBodyMorphs(ref, "Butt");
					bust += 0.4 * b;
					hips += 0.4 * h;
					shapeFrom = "morphs";
				}
			}
		}
		out["shape"] = { { "bust", Clamp01(bust) }, { "hips", Clamp01(hips) } };
		if (body != "male" && npc && npc->headRelatedData && npc->headRelatedData->hairColor) {
			const auto& c = npc->headRelatedData->hairColor->color;
			char buf[8];
			std::snprintf(buf, sizeof(buf), "#%02x%02x%02x", c.red, c.green, c.blue);
			out["hair"] = buf;
		}
		SKSE::log::info("[DeD.Chart] json {:08X} {}: {} zones, {} cards, shape from {} (S520)", a_target->GetFormID(), a_channel, zones.size(), people.size(), shapeFrom);
		return utf8safe::Dump(out);
	}

	std::vector<std::uint8_t> BodyChart::Save()
	{
		std::lock_guard lock(m_mutex);
		Writer w;
		w.Put(static_cast<std::uint32_t>(m_data.size()));
		for (auto& [id, chans] : m_data) {
			w.Put(id);
			w.Put(static_cast<std::uint32_t>(chans.size()));
			for (auto& [name, ch] : chans) {
				w.Str(name);
				w.Put(static_cast<std::uint32_t>(ch.zones.size()));
				for (auto& [z, zn] : ch.zones) { w.Str(z); w.Put(zn.stamp); w.Put(zn.amount); }
				w.Put(static_cast<std::uint32_t>(ch.people.size()));
				for (auto& p : ch.people) {
					w.Put(p.id); w.Str(p.name); w.Str(p.cls);
					w.Put(static_cast<std::uint8_t>(p.creature ? 1 : 0)); w.Put(p.loads); w.Put(p.last);
					w.Put(static_cast<std::uint32_t>(p.zones.size()));
					for (auto& [z, a] : p.zones) { w.Str(z); w.Put(a); }
				}
			}
		}
		return w.b;
	}

	bool BodyChart::Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_length, const std::uint8_t* a_data)
	{
		Reader r{ a_data, a_data + a_length };
		std::map<std::uint32_t, std::map<std::string, Channel>> data;
		const auto na = r.Get<std::uint32_t>();
		for (std::uint32_t i = 0; r.ok && i < na; ++i) {
			auto id = r.Get<std::uint32_t>();
			const bool keep = a_intfc->ResolveFormID(id, id);
			std::map<std::string, Channel> chans;
			const auto nc = r.Get<std::uint32_t>();
			for (std::uint32_t c = 0; r.ok && c < nc; ++c) {
				const auto name = r.Str();
				Channel ch;
				const auto nz = r.Get<std::uint32_t>();
				for (std::uint32_t z = 0; r.ok && z < nz; ++z) {
					const auto zn = r.Str();
					Zone v;
					v.stamp = r.Get<double>();
					v.amount = r.Get<float>();
					ch.zones[zn] = v;
				}
				const auto np = r.Get<std::uint32_t>();
				for (std::uint32_t k = 0; r.ok && k < np; ++k) {
					Person p;
					p.id = r.Get<std::uint32_t>();
					const bool pk = a_intfc->ResolveFormID(p.id, p.id);
					p.name = r.Str();
					p.cls = r.Str();
					p.creature = r.Get<std::uint8_t>() != 0;
					p.loads = r.Get<std::uint32_t>();
					p.last = r.Get<double>();
					const auto pz = r.Get<std::uint32_t>();
					for (std::uint32_t q = 0; r.ok && q < pz; ++q) {
						const auto zn = r.Str();
						p.zones[zn] = r.Get<float>();
					}
					if (pk) ch.people.push_back(std::move(p));
				}
				chans[name] = std::move(ch);
			}
			if (keep) data[id] = std::move(chans);
		}
		if (!r.ok) return false;
		std::lock_guard lock(m_mutex);
		m_data = std::move(data);
		SKSE::log::info("[DeD.Chart] BCHT loaded: {} actor(s) (S520).", m_data.size());
		return true;
	}

	void BodyChart::Revert()
	{
		std::lock_guard lock(m_mutex);
		m_data.clear();
	}

	// --- Papyrus natives (DeDService) -----------------------------------------------------------------------------
	namespace
	{
		void ChartMark(RE::StaticFunctionTag*, RE::Actor* a_target, RE::BSFixedString a_channel, RE::BSFixedString a_zone, RE::Actor* a_source, float a_amount, float a_stamp)
		{
			BodyChart::GetSingleton().Mark(a_target, a_channel.c_str(), a_zone.c_str(), a_source, a_amount, a_stamp);
		}
		void ChartClear(RE::StaticFunctionTag*, RE::Actor* a_target, RE::BSFixedString a_channel, RE::BSFixedString a_zone)
		{
			BodyChart::GetSingleton().Clear(a_target, a_channel.c_str(), a_zone.c_str());
		}
		std::vector<std::string> ChartExpired(RE::StaticFunctionTag*, RE::Actor* a_target, RE::BSFixedString a_channel, float a_now, float a_lifetime)
		{
			return BodyChart::GetSingleton().Expired(a_target, a_channel.c_str(), a_now, a_lifetime);
		}
		std::string ChartJson(RE::StaticFunctionTag*, RE::Actor* a_target, RE::BSFixedString a_channel, RE::BSFixedString a_spec)
		{
			return BodyChart::GetSingleton().Json(a_target, a_channel.c_str(), a_spec.c_str());
		}
	}

	// S535: asked from prompt decorators, several per prompt. Reads only the ledger (locked), so no frame sync (the last true).
	static std::string ChartSources(RE::StaticFunctionTag*, RE::Actor* a_target, RE::BSFixedString a_channel, RE::BSFixedString a_zone)
	{
		return BodyChart::GetSingleton().Sources(a_target, a_channel.c_str(), a_zone.c_str());
	}

	void RegisterBodyChartNatives(RE::BSScript::IVirtualMachine* a_vm)
	{
		a_vm->RegisterFunction("ChartSources", "DeDService", ChartSources, true);
		a_vm->RegisterFunction("ChartMark", "DeDService", ChartMark);
		a_vm->RegisterFunction("ChartClear", "DeDService", ChartClear);
		a_vm->RegisterFunction("ChartExpired", "DeDService", ChartExpired);
		a_vm->RegisterFunction("ChartJson", "DeDService", ChartJson);
		SKSE::log::info("[DeD.Chart] body chart natives registered on DeDService (5) -- S520 / S535.");
	}
}
