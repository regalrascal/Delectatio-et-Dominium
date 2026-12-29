// DeDDirtyTalk.dll -- the DeD Dirty Talk module (spec docs/specs/ded-dirty-talk-spec.md). Legs DT-1 (S364) and DT-2
// (S410): kinks (Kinks.cpp), relationship tags (Tags.cpp) saved in the module's own cosave record, the game's relationships read live
// (Sources.cpp), the module's section of the DeD panel (Panel.cpp), and the DT-0 scene / speech log kept for the OStim
// test (Probe.cpp). Log: SKSE\DeDDirtyTalk.log. ASCII only.
//   Cosave 'DDTK': 'TAGS' v1 = u32 count, then per tag u32 holder, u32 target, u8 role, u8 source, f32 day;
//                  'SETS' v1 = u32 count, then per changed setting u16 key length, key bytes, f32 value;
//                  'KINK' v1 = u32 count, then per actor u32 actor, u8 rolled, u16 kinks, then per kink u16 key length,
//                  key bytes, u8 source, u8 in SeverActions, f32 day;
//                  'BIOT' v1 = u32 count, then per edited bio line u32 holder, u32 target, u8 role, u16 length, bytes (S479);
//                  'DYNT' v1 = u32 count, then per pair u32 a, u32 b, i32 scenes; u32 count, then per removed dynamic tag
//                  u32 holder, u32 target, u8 role (S480);
//                  'CHEK' v1 (S540) = u32 count, then per couple asked u32 base, u32 base, u8 answer, f32 day; u32 count, then per
//                  person asked u32 actor, u8 answer, f32 day; u32 count, then per spouse of the player u32 base, u8 state;
//                  u32 count, then per known person u32 reference, u32 base.
#include "PCH.h"
#include "Checks.h"
#include "Cues.h"
#include "Custom.h"
#include "Approach.h"
#include "Kinks.h"
#include "Module.h"
#include "Scene.h"

#include <spdlog/sinks/basic_file_sink.h>

namespace
{
	using namespace DT;
	constexpr std::uint32_t kCosaveId = 'DDTK';
	constexpr std::uint32_t kTagsRec = 'TAGS';
	constexpr std::uint32_t kSetsRec = 'SETS';
	constexpr std::uint32_t kKinkRec = 'KINK';
	constexpr std::uint32_t kBioRec = 'BIOT';   // S479
	constexpr std::uint32_t kDynRec = 'DYNT';   // S480
	constexpr std::uint32_t kCheckRec = 'CHEK';   // S540
	constexpr std::uint32_t kHideRec = 'HIDE';    // S575
	constexpr std::uint32_t kVersion = 1;

	void WriteKey(SKSE::SerializationInterface* a_intfc, const std::string& a_key)
	{
		const auto len = static_cast<std::uint16_t>(a_key.size());
		a_intfc->WriteRecordData(len);
		a_intfc->WriteRecordData(a_key.data(), len);
	}

	std::string ReadKey(SKSE::SerializationInterface* a_intfc)
	{
		std::uint16_t len = 0;
		a_intfc->ReadRecordData(len);
		std::string key(len, '\0');
		if (len) a_intfc->ReadRecordData(key.data(), len);
		return key;
	}

	void OnSave(SKSE::SerializationInterface* a_intfc)
	{
		const auto tags = Store::Get().All();
		if (a_intfc->OpenRecord(kTagsRec, kVersion)) {
			const auto n = static_cast<std::uint32_t>(tags.size());
			a_intfc->WriteRecordData(n);
			for (const auto& t : tags) {
				a_intfc->WriteRecordData(t.holder);
				a_intfc->WriteRecordData(t.target);
				a_intfc->WriteRecordData(static_cast<std::uint8_t>(t.role));
				a_intfc->WriteRecordData(static_cast<std::uint8_t>(t.source));
				a_intfc->WriteRecordData(t.day);
			}
		}
		const auto sets = AllSettings();
		if (a_intfc->OpenRecord(kSetsRec, kVersion)) {
			const auto n = static_cast<std::uint32_t>(sets.size());
			a_intfc->WriteRecordData(n);
			for (const auto& [k, v] : sets) {
				WriteKey(a_intfc, k);
				a_intfc->WriteRecordData(v);
			}
		}
		const auto kinks = KinkStore::All();
		if (a_intfc->OpenRecord(kKinkRec, kVersion)) {
			a_intfc->WriteRecordData(static_cast<std::uint32_t>(kinks.size()));
			for (const auto& r : kinks) {
				a_intfc->WriteRecordData(r.actor);
				a_intfc->WriteRecordData(static_cast<std::uint8_t>(r.rolled));
				a_intfc->WriteRecordData(static_cast<std::uint16_t>(r.kinks.size()));
				for (const auto& k : r.kinks) {
					WriteKey(a_intfc, KinkAt(k.kink).key);
					a_intfc->WriteRecordData(static_cast<std::uint8_t>(k.source));
					a_intfc->WriteRecordData(static_cast<std::uint8_t>(k.inSa));
					a_intfc->WriteRecordData(k.day);
				}
			}
		}
		const auto bios = BioPairs();
		if (a_intfc->OpenRecord(kBioRec, kVersion)) {
			a_intfc->WriteRecordData(static_cast<std::uint32_t>(bios.size()));
			for (const auto& b : bios) {
				a_intfc->WriteRecordData(b.holder);
				a_intfc->WriteRecordData(b.target);
				a_intfc->WriteRecordData(static_cast<std::uint8_t>(b.role));
				WriteKey(a_intfc, b.text);
			}
		}
		const auto dyn = DynSave();
		if (a_intfc->OpenRecord(kDynRec, kVersion)) {
			a_intfc->WriteRecordData(static_cast<std::uint32_t>(dyn.counts.size()));
			for (const auto& c : dyn.counts) {
				a_intfc->WriteRecordData(c.a);
				a_intfc->WriteRecordData(c.b);
				a_intfc->WriteRecordData(static_cast<std::int32_t>(c.n));
			}
			a_intfc->WriteRecordData(static_cast<std::uint32_t>(dyn.blocked.size()));
			for (const auto& b : dyn.blocked) {
				a_intfc->WriteRecordData(b.holder);
				a_intfc->WriteRecordData(b.target);
				a_intfc->WriteRecordData(static_cast<std::uint8_t>(b.role));
			}
		}
		const auto chk = ChecksSave();   // S540
		if (a_intfc->OpenRecord(kCheckRec, kVersion)) {
			a_intfc->WriteRecordData(static_cast<std::uint32_t>(chk.spouses.size()));
			for (const auto& x : chk.spouses) {
				a_intfc->WriteRecordData(x.a);
				a_intfc->WriteRecordData(x.b);
				a_intfc->WriteRecordData(x.says);
				a_intfc->WriteRecordData(x.day);
			}
			a_intfc->WriteRecordData(static_cast<std::uint32_t>(chk.babies.size()));
			for (const auto& x : chk.babies) {
				a_intfc->WriteRecordData(x.id);
				a_intfc->WriteRecordData(x.says);
				a_intfc->WriteRecordData(x.day);
			}
			a_intfc->WriteRecordData(static_cast<std::uint32_t>(chk.married.size()));
			for (const auto& x : chk.married) {
				a_intfc->WriteRecordData(x.id);
				a_intfc->WriteRecordData(x.says);
			}
			a_intfc->WriteRecordData(static_cast<std::uint32_t>(chk.bases.size()));
			for (const auto& x : chk.bases) {
				a_intfc->WriteRecordData(x.a);
				a_intfc->WriteRecordData(x.b);
			}
		}
		const auto hidden = HiddenPairs();   // S575
		if (a_intfc->OpenRecord(kHideRec, kVersion)) {
			a_intfc->WriteRecordData(static_cast<std::uint32_t>(hidden.size()));
			for (const auto& p : hidden) {
				a_intfc->WriteRecordData(p.a);
				a_intfc->WriteRecordData(p.b);
			}
		}
		SKSE::log::info("{} cosave: saved {} tag(s), {} changed setting(s), {} kink record(s), {} edited bio line(s), {} pair count(s), {} removed dynamic tag(s)", kTag,
			tags.size(), sets.size(), kinks.size(), bios.size(), dyn.counts.size(), dyn.blocked.size());
	}

	void OnLoad(SKSE::SerializationInterface* a_intfc)
	{
		std::uint32_t type = 0, version = 0, length = 0;
		std::vector<Tag> tags;
		std::vector<KinkRecord> kinks;
		std::vector<BioPair> bios;
		DynState dyn;
		CheckState chk;   // S540
		std::vector<HiddenPair> hidden;   // S575
		int badKinks = 0;
		int dropped = 0;
		ResetSettings();
		while (a_intfc->GetNextRecordInfo(type, version, length)) {
			if (type == kTagsRec && version == kVersion) {
				std::uint32_t n = 0;
				a_intfc->ReadRecordData(n);
				for (std::uint32_t i = 0; i < n; ++i) {
					Tag t;
					std::uint8_t role = 0, source = 0;
					a_intfc->ReadRecordData(t.holder);
					a_intfc->ReadRecordData(t.target);
					a_intfc->ReadRecordData(role);
					a_intfc->ReadRecordData(source);
					a_intfc->ReadRecordData(t.day);
					std::uint32_t h = 0, g = 0;
					if (role >= static_cast<std::uint8_t>(Role::Count) || !a_intfc->ResolveFormID(t.holder, h) || !a_intfc->ResolveFormID(t.target, g)) {
						++dropped;   // a removed plugin's actor, or a bad record
						continue;
					}
					t.holder = h;
					t.target = g;
					t.role = static_cast<Role>(role);
					t.source = static_cast<Source>(source);
					tags.push_back(t);
				}
			} else if (type == kSetsRec && version == kVersion) {
				std::uint32_t n = 0;
				a_intfc->ReadRecordData(n);
				for (std::uint32_t i = 0; i < n; ++i) {
					const std::string key = ReadKey(a_intfc);
					float v = 0.0f;
					a_intfc->ReadRecordData(v);
					SetSetting(key, v);
				}
			} else if (type == kKinkRec && version == kVersion) {
				std::uint32_t n = 0;
				a_intfc->ReadRecordData(n);
				for (std::uint32_t i = 0; i < n; ++i) {
					KinkRecord r;
					std::uint8_t rolled = 0;
					std::uint16_t count = 0;
					a_intfc->ReadRecordData(r.actor);
					a_intfc->ReadRecordData(rolled);
					a_intfc->ReadRecordData(count);
					r.rolled = rolled != 0;
					for (std::uint16_t j = 0; j < count; ++j) {
						KinkEntry e;
						std::uint8_t source = 0, inSa = 0;
						e.kink = KinkFromKey(ReadKey(a_intfc));
						a_intfc->ReadRecordData(source);
						a_intfc->ReadRecordData(inSa);
						a_intfc->ReadRecordData(e.day);
						e.inSa = inSa != 0;
						e.source = static_cast<KinkSource>(source);
						if (e.kink < 0 || source >= static_cast<std::uint8_t>(KinkSource::Count)) ++badKinks;
						else r.kinks.push_back(e);
					}
					std::uint32_t id = 0;
					if (!a_intfc->ResolveFormID(r.actor, id)) {
						++badKinks;
						continue;
					}
					r.actor = id;
					kinks.push_back(std::move(r));
				}
			} else if (type == kBioRec && version == kVersion) {
				std::uint32_t n = 0;
				a_intfc->ReadRecordData(n);
				for (std::uint32_t i = 0; i < n; ++i) {
					BioPair b;
					std::uint8_t role = 0;
					a_intfc->ReadRecordData(b.holder);
					a_intfc->ReadRecordData(b.target);
					a_intfc->ReadRecordData(role);
					b.text = ReadKey(a_intfc);
					std::uint32_t h = 0, g = 0;
					if (role >= static_cast<std::uint8_t>(Role::Count) || !a_intfc->ResolveFormID(b.holder, h) || !a_intfc->ResolveFormID(b.target, g)) continue;
					b.holder = h;
					b.target = g;
					b.role = static_cast<Role>(role);
					bios.push_back(std::move(b));
				}
			} else if (type == kDynRec && version == kVersion) {
				std::uint32_t n = 0;
				a_intfc->ReadRecordData(n);
				for (std::uint32_t i = 0; i < n; ++i) {
					DynState::Count c;
					std::int32_t k = 0;
					a_intfc->ReadRecordData(c.a);
					a_intfc->ReadRecordData(c.b);
					a_intfc->ReadRecordData(k);
					c.n = k;
					if (a_intfc->ResolveFormID(c.a, c.a) && a_intfc->ResolveFormID(c.b, c.b)) dyn.counts.push_back(c);
				}
				a_intfc->ReadRecordData(n);
				for (std::uint32_t i = 0; i < n; ++i) {
					DynState::Block b;
					std::uint8_t role = 0;
					a_intfc->ReadRecordData(b.holder);
					a_intfc->ReadRecordData(b.target);
					a_intfc->ReadRecordData(role);
					b.role = static_cast<Role>(role);
					if (role < static_cast<std::uint8_t>(Role::Count) && a_intfc->ResolveFormID(b.holder, b.holder) && a_intfc->ResolveFormID(b.target, b.target))
						dyn.blocked.push_back(b);
				}
			} else if (type == kCheckRec && version == kVersion) {   // S540
				std::uint32_t n = 0;
				a_intfc->ReadRecordData(n);
				for (std::uint32_t i = 0; i < n; ++i) {
					CheckState::Pair x;
					a_intfc->ReadRecordData(x.a);
					a_intfc->ReadRecordData(x.b);
					a_intfc->ReadRecordData(x.says);
					a_intfc->ReadRecordData(x.day);
					if (a_intfc->ResolveFormID(x.a, x.a) && a_intfc->ResolveFormID(x.b, x.b)) chk.spouses.push_back(x);
				}
				n = 0;
				a_intfc->ReadRecordData(n);
				for (std::uint32_t i = 0; i < n; ++i) {
					CheckState::One x;
					a_intfc->ReadRecordData(x.id);
					a_intfc->ReadRecordData(x.says);
					a_intfc->ReadRecordData(x.day);
					if (a_intfc->ResolveFormID(x.id, x.id)) chk.babies.push_back(x);
				}
				n = 0;
				a_intfc->ReadRecordData(n);
				for (std::uint32_t i = 0; i < n; ++i) {
					CheckState::One x;
					a_intfc->ReadRecordData(x.id);
					a_intfc->ReadRecordData(x.says);
					if (a_intfc->ResolveFormID(x.id, x.id)) chk.married.push_back(x);
				}
				n = 0;
				a_intfc->ReadRecordData(n);
				for (std::uint32_t i = 0; i < n; ++i) {
					CheckState::Pair x;
					a_intfc->ReadRecordData(x.a);
					a_intfc->ReadRecordData(x.b);
					if (a_intfc->ResolveFormID(x.a, x.a) && a_intfc->ResolveFormID(x.b, x.b)) chk.bases.push_back(x);
				}
			} else if (type == kHideRec && version == kVersion) {   // S575
				std::uint32_t n = 0;
				a_intfc->ReadRecordData(n);
				for (std::uint32_t i = 0; i < n; ++i) {
					HiddenPair p;
					a_intfc->ReadRecordData(p.a);
					a_intfc->ReadRecordData(p.b);
					if (a_intfc->ResolveFormID(p.a, p.a) && a_intfc->ResolveFormID(p.b, p.b)) hidden.push_back(p);
				}
			} else {
				SKSE::log::warn("{} cosave: unknown record {:08X} v{} skipped", kTag, type, version);
			}
		}
		// S544: the version of the gender settings in this save; each step runs once, in order. A later step carries over what
		// has a row and resets only what has none. (A new game never had the old value: its step changes nothing.)
		if (Setting("appr.genderver") < 1.0f) {
			const int was = std::clamp(static_cast<int>(Setting("appr.pair") + 0.5f), 0, 4);
			static constexpr int kNow[] = { 0, 7, 8, 1, 3 };   // anything goes, opposite, same, only women approached, only men approach
			if (was != 0) SetSetting("appr.pairing", static_cast<float>(kNow[was]));
			SetSetting("appr.genderver", 1.0f);
			SKSE::log::info("{} gender settings 0 -> 1: who with whom {} is now pairing {} -- S544", kTag, was, static_cast<int>(Setting("appr.pairing")));
		}
		const auto n = tags.size();
		Store::Get().Load(std::move(tags));
		SKSE::log::info("{} cosave: loaded {} kink record(s), dropped {}", kTag, kinks.size(), badKinks);
		KinkStore::Load(std::move(kinks));
		SKSE::log::info("{} cosave: loaded {} edited bio line(s)", kTag, bios.size());
		BioLoad(std::move(bios));
		DynLoad(std::move(dyn));
		ChecksLoad(std::move(chk));   // S540
		SKSE::log::info("{} cosave: loaded {} hidden game relationship(s) -- S575", kTag, hidden.size());
		HiddenLoad(std::move(hidden));
		SKSE::log::info("{} cosave: loaded {} tag(s){}, game relationships {}", kTag, n,
			dropped ? std::format(", dropped {} (actor no longer in the load order)", dropped) : std::string{}, Setting("rel.game") >= 0.5f ? "read" : "off");
	}

	void OnRevert(SKSE::SerializationInterface*)
	{
		Store::Get().Clear();
		KinkStore::Clear();
		BioClear();
		DynClear();
		ChecksClear();   // S540
		HiddenLoad({});   // S575
		ResetSettings();
	}

	// A created reference (FFxxxxxx) is gone and its id can be given to someone else: forget the kinks with it.
	void OnFormDelete(RE::VMHandle a_handle)
	{
		const auto id = static_cast<std::uint32_t>(a_handle & 0xFFFFFFFF);
		if ((id >> 24) == 0xFF) KinkStore::Forget(id);
	}

	void SetupLog()
	{
		auto dir = SKSE::log::log_directory();
		if (!dir) return;
		auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>((*dir / "DeDDirtyTalk.log").string(), true);
		auto logger = std::make_shared<spdlog::logger>("DeDDirtyTalk", std::move(sink));
		logger->set_level(spdlog::level::trace);
		logger->flush_on(spdlog::level::trace);
		spdlog::set_default_logger(std::move(logger));
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse);
	SetupLog();
	const auto ver = REL::Module::get().version();
	SKSE::log::info("{} DeDDirtyTalk loaded on runtime {}.{}.{}{} (legs DT-1 relationship tags, DT-2 kinks, DT-3 cue card, S416; test fixes S441; DT-5 turns; S517: approaches held near a defeat, a fight or a quest scene; S516: the old self-test removed; S511: the approach popup waits while a text box holds the cursor; S506: the approach answer waits for the voice).", kTag, ver.major(), ver.minor(),
		ver.patch(), REL::Module::IsVR() ? " VR" : "");
	if (auto* ser = SKSE::GetSerializationInterface()) {
		ser->SetUniqueID(kCosaveId);
		ser->SetSaveCallback(OnSave);
		ser->SetLoadCallback(OnLoad);
		ser->SetRevertCallback(OnRevert);
		ser->SetFormDeleteCallback(OnFormDelete);
	}
	SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* a_msg) {
		switch (a_msg->type) {
		case SKSE::MessagingInterface::kDataLoaded:
			PanelInit();
			CustomInit();   // S482 (DT-3b): before the cosave names a custom kink
			KinksInit();
			CardInit();
			CuesInit();   // S543
			ProbeInit();
			TurnsInit();
			BioInit();
			ChecksInit();   // S540: after BioInit (SkyrimNet's functions), before any save is loaded
			ApproachInit();   // S485 (DT-6b): the approach method events
			InputAuditInit();   // S493: the input audit (log only)
			MarasInit();   // S494m: the MARAS probe (DT-M0, log only) and the bridge (DT-M1)
			break;
		case SKSE::MessagingInterface::kPostLoadGame:
		case SKSE::MessagingInterface::kNewGame:
			PanelAttach();   // lesson 50: before the first press
			KinksOnLoad();
			SceneOnLoad();   // after KinksOnLoad: it raises the session that drops old answers
			ApproachOnLoad();   // S484 (DT-6a)
			InputAuditOnLoad();   // S493
			TurnsOnLoad();
			MarasOnLoad();   // S494m (DT-M1)
			ChecksOnLoad();   // S540
			BioOnLoad();
			ProbeOnLoad(a_msg->type == SKSE::MessagingInterface::kNewGame ? "new game" : "save loaded");
			SKSE::log::info("{} {}: {} tag(s) in the store", kTag, a_msg->type == SKSE::MessagingInterface::kNewGame ? "new game" : "save loaded",
				Store::Get().All().size());
			break;
		default:
			break;
		}
	});
	return true;
}
