#pragma once
// BodyChart -- the body charts' native side (docs/specs/ded-cum-fhu-body-charts-plan.md, leg 1b, S520).
// A per-actor ledger, saved in the cosave (BCHT): for each channel a module names ("cum", "fhu"), the zones marked
// and when, and who marked them (person or creature, its creature class, loads per zone). ChartJson turns the
// ledger plus the module's spec (zones, labels, palette, clock, texts) into the panel page's `chart` object, adding
// what only native code can read: the target's body shape (RaceMenu / SKEE body morphs, else NPC weight) and hair
// colour. Holds no module logic: zone ids, labels, colours and wording all come from the module (rule 16). ASCII only.

#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace RE
{
	class Actor;
	namespace BSScript { class IVirtualMachine; }
}
namespace SKSE { class SerializationInterface; }

namespace DeD
{
	class BodyChart
	{
	public:
		static BodyChart& GetSingleton();

		static constexpr std::uint32_t kRecordType = 'BCHT';
		static constexpr std::uint32_t kSchemaVersion = 1;

		// a_stamp: the module's own clock (seconds); a_source may be null (no contributor recorded).
		void Mark(RE::Actor* a_target, const std::string& a_channel, const std::string& a_zone, RE::Actor* a_source, float a_amount, double a_stamp);
		// a_zone "" = the whole channel; a_channel "" = everything held for the actor.
		void Clear(RE::Actor* a_target, const std::string& a_channel, const std::string& a_zone);
		// Zones whose last mark is at least a_lifetime old at a_now (zones without a stamp never expire here).
		std::vector<std::string> Expired(RE::Actor* a_target, const std::string& a_channel, double a_now, double a_lifetime);
		// S535: who left what is in a zone: {"names": "troll, wolf", "mixed": 1} -- names = the creature classes (lower case,
		// "" = none), mixed = 1 when people left some of it too. "" when the ledger holds nobody for the zone.
		std::string Sources(RE::Actor* a_target, const std::string& a_channel, const std::string& a_zone);
		// The page's `chart` object as JSON text; "" when the spec does not parse.
		std::string Json(RE::Actor* a_target, const std::string& a_channel, const std::string& a_spec);

		// RaceMenu's body morph interface, asked for once after all plugins loaded (soft dependency).
		void QuerySkee();

		std::vector<std::uint8_t> Save();
		bool Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_length, const std::uint8_t* a_data);
		void Revert();

	private:
		struct Person
		{
			std::uint32_t id = 0;
			std::string name, cls;
			bool creature = false;
			std::uint32_t loads = 0;
			double last = 0.0;
			std::map<std::string, float> zones;   // amount per zone
		};
		struct Zone
		{
			double stamp = 0.0;
			float amount = 0.0f;
		};
		struct Channel
		{
			std::map<std::string, Zone> zones;
			std::vector<Person> people;
		};

		mutable std::mutex m_mutex;
		std::map<std::uint32_t, std::map<std::string, Channel>> m_data;
		void* m_skee = nullptr;   // SKEE::IBodyMorphInterface*
	};

	void RegisterBodyChartNatives(RE::BSScript::IVirtualMachine* a_vm);
}
