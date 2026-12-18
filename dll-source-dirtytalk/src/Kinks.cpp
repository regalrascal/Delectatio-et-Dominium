// DeD Dirty Talk - kinks (spec section 5, leg DT-2). Three parts: the set and the per-actor store; the SeverActions
// Bio Blocks link (API v4, called from here through the Papyrus VM, so no script of ours ever names SeverActions'
// class); the random roll (5.6). Labels and descriptions are draft text (register Entry 92). ASCII only.
//
// Loop rule (SeverActions API): a BioBlockChanged event is only ever answered by a READ (BioApi_ListApplied), never by
// an Apply / Unapply. Writes come from the panel and the random roll alone.
#include "PCH.h"
#include "Kinks.h"
#include "Module.h"
#include "Scene.h"
#include "Vm.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <random>
#include <set>
#include <unordered_map>
#include <unordered_set>

#include "PublicAPI.h"   // SkyrimNet public API (MIT, external/skyrimnet)

namespace DT
{
	namespace
	{
#define SAK "severause.severactions:sexual-kinks."
#define SAB "severause.severactions:sexual-behavior."
#define DEDK "regalrascal.ded:kinks."
#define DEDB "regalrascal.ded:sexual-behavior."   // S494k: DeD's own blocks in SeverActions' Sexual Behavior tab
		// SeverActions' Sexual Kinks tab without "age play" (left out on purpose: the module keeps clear of anything
		// childlike, R0), plus Submissive / Dominant from its Sexual Behavior tab and DeD's own three.
		constexpr KinkDef kKinks[] = {
			// scene kinks: they change an element's reactions or an approach
			{ "incest", SAK "incest", "Incest", "is drawn to the idea of sex with an adult relative", 1, true, false },
			{ "bestiality", SAK "bestiality", "Bestiality", "is drawn to sex with beasts", 1, true, false },
			{ "cnc", DEDK "cnc", "Consensual non-consent", "enjoys agreed play in which a partner takes them by force", 2, true, true },
			{ "cuckolding", DEDK "cuckolding", "Cuckolding (cheats on partner)", "enjoys cheating on their partner, and the partner knowing", 2, true, true },
			{ "cuckold-cuckquean", SAK "cuckold-cuckquean", "Cuckold / Cuckquean (partner cheats)", "is aroused when their partner sleeps with others", 2, true, false },
			// S494k (the user): Submissive / Dominant are Sexual Behavior traits (SeverActions' tab), keys and weights unchanged
			{ "submissive", SAB "submissive", "Submissive", "likes to be led and to obey in bed", 6, true, false, false, false, 1 },
			{ "dominant", SAB "dominant", "Dominant", "likes to lead and to be obeyed in bed", 6, true, false, false, false, 1 },
			{ "breeding", DEDK "breeding", "Breeding", "is aroused by the thought of making a child together", 4, true, true },
			// the other SeverActions kinks
			{ "using-toys", SAK "using-toys", "Using toys", "likes toys in bed", 8, false, false },
			{ "bdsm", SAK "bdsm", "BDSM", "likes play with power, pain and restraint", 5, false, false },
			{ "bondage", SAK "bondage", "Bondage", "likes ropes and restraints", 7, false, false },
			{ "service", SAK "service", "Service", "likes to serve a partner's pleasure first", 8, false, false },
			{ "praise", SAK "praise", "Praise", "melts when praised", 10, false, false },
			{ "degradation", SAK "degradation", "Degradation", "likes being talked down to, or doing so", 5, false, false },
			{ "rough", SAK "rough", "Rough", "likes it rough", 9, false, false },
			{ "oral", SAK "oral", "Oral", "loves oral sex", 10, false, false },
			{ "anal", SAK "anal", "Anal", "loves anal sex", 7, false, false },
			{ "exhibitionism", SAK "exhibitionism", "Exhibitionism", "likes to be watched", 7, false, false },
			{ "voyeurism", DEDK "voyeurism", "Voyeurism", "likes to watch others have sex", 6, false, true },   // S452 (the user): SeverActions has none
			{ "public-risk", SAK "public-risk", "Public risk", "likes the risk of being caught", 7, false, false },
			{ "poligamy", SAK "poligamy", "Poligamy", "wants more than one partner", 5, false, false },
			{ "master-slave", SAK "master-slave", "Master / slave", "likes playing master and slave", 4, false, false },
			{ "pet-play", SAK "pet-play", "Pet play", "likes playing pet and owner", 4, false, false },
			{ "objectification", SAK "objectification", "Objectification", "likes being used, or using a partner, like a thing", 4, false, false },
			{ "chastity", SAK "chastity", "Chastity", "likes enforced denial", 4, false, false },
			{ "orgasm-control", SAK "orgasm-control", "Orgasm control", "likes having release held back or commanded", 6, false, false },
			{ "sensory-deprivation", SAK "sensory-deprivation", "Sensory deprivation", "likes blindfolds and lost senses", 5, false, false },
			{ "teasing", SAK "teasing", "Teasing", "likes long teasing", 10, false, false },
			{ "mutual-exploration", SAK "mutual-exploration", "Mutual exploration", "likes trying new things together", 9, false, false },
			{ "slow-and-sensual", SAK "slow-and-sensual", "Slow and sensual", "likes it slow and tender", 10, false, false },
			{ "fantasy-sharing", SAK "fantasy-sharing", "Fantasy sharing", "likes telling and hearing fantasies", 9, false, false },
			{ "feet", SAK "feet", "Feet", "has a thing for feet", 5, false, false },
			{ "pissing", SAK "pissing", "Pissing", "is aroused by piss play", 2, false, false },
			{ "gangbang", SAK "gangbang", "Gangbang", "is aroused by many partners at once", 4, false, false },
			{ "cum-fetish", SAK "cum-fetish", "Cum fetish", "has a thing for cum", 7, false, false },
			{ "pussy-worship", SAK "pussy-worship", "Pussy worship", "adores a partner's pussy", 6, false, false },
			{ "boob-worship", SAK "boob-worship", "Boob worship", "adores a partner's breasts", 7, false, false },
			{ "ass-worship", SAK "ass-worship", "Ass worship", "adores a partner's ass", 7, false, false },
			{ "penis-worship", SAK "penis-worship", "Penis worship", "adores a partner's cock", 6, false, false },
			{ "threesome", SAK "threesome", "Threesome", "likes three in a bed", 6, false, false },
			{ "bloody-sex", SAK "bloody-sex", "Bloody sex", "is aroused by blood", 1, false, false },
			{ "necrophilia", SAK "necrophilia", "Necrophilia", "is drawn to the dead", 0, false, false },
			{ "sex-with-dunmer", SAK "sex-with-dunmer", "Sex with Dunmer", "has a thing for Dunmer", 5, false, false },
			// S494k (the user): SeverActions' other Sexual Behavior traits (draft text); rolled by behav.random
			{ "playful", SAB "playful", "Playful", "is playful and teasing in bed", 6, false, false, false, false, 1 },
			{ "romantic", SAB "romantic", "Romantic", "wants feeling and closeness with sex", 6, false, false, false, false, 1 },
			{ "reserved", SAB "reserved", "Reserved", "is slow to open up about sex", 4, false, false, false, false, 1 },
			{ "passionate", SAB "passionate", "Passionate", "gives themselves to it with heat", 6, false, false, false, false, 1 },
			{ "curious", SAB "curious", "Curious", "is eager to try what is new to them", 5, false, false, false, false, 1 },
			{ "bold", SAB "bold", "Bold", "goes after what they want", 4, false, false, false, false, 1 },
			{ "sensual", SAB "sensual", "Sensual", "savors touch, scent and taste", 5, false, false, false, false, 1 },
			{ "flirtatious", SAB "flirtatious", "Flirtatious", "flirts easily and often", 5, false, false, false, false, 1 },
			{ "patient", SAB "patient", "Patient", "takes their time", 3, false, false, false, false, 1 },
			{ "shy", SAB "shy", "Shy", "is bashful about sex", 4, false, false, false, false, 1 },
			{ "switch", SAB "switch", "Switch", "leads or follows as the mood takes them", 3, false, false, false, false, 1 },
			{ "independent", SAB "independent", "Independent", "keeps their own lead and terms", 3, false, false, false, false, 1 },
			{ "innocent", SAB "innocent", "Innocent", "knows little of sex", 2, false, false, false, false, 1 },
			{ "very-high-libido", SAB "very-high-libido", "Very high libido", "wants sex often and hungrily", 2, false, false, false, false, 1 },
			{ "devoted", SAB "devoted", "Devoted", "gives themselves wholly to a partner", 4, false, false, false, false, 1 },
			{ "gentle", SAB "gentle", "Gentle", "is tender and careful", 4, false, false, false, false, 1 },
			{ "adventurous", SAB "adventurous", "Adventurous", "likes sex in new places and ways", 4, false, false, false, false, 1 },
			{ "protective", SAB "protective", "Protective", "looks after a partner", 3, false, false, false, false, 1 },
			{ "depraved", SAB "depraved", "Depraved", "has few limits left", 1, false, false, false, false, 1 },
			{ "violent", SAB "violent", "Violent", "brings violence into sex", 1, false, false, false, false, 1 },
			{ "celibate", SAB "celibate", "Celibate", "has sworn a vow to have no sex", 1, false, false, false, false, 1 },
			{ "traumatized", SAB "traumatized", "Traumatized", "carries old hurt around sex", 1, false, false, false, false, 1 },
			// S494k (the user): orientations (exclusive; none set = straight). Gay / lesbian syncs with SeverActions' Homosexual
			// block; bisexual and asexual are DeD's own blocks in its Sexual Behavior tab; straight is DeD-only
			{ "homosexual", SAB "homosexual", "Gay / Lesbian", "is drawn to their own sex", 0, false, false, false, false, 2 },
			{ "bisexual", DEDB "bisexual", "Bisexual", "is drawn to both men and women", 0, false, true, false, false, 2 },
			{ "asexual", DEDB "asexual", "Asexual", "feels little pull toward sex by nature", 0, false, true, false, false, 2 },
			{ "heterosexual", DEDB "heterosexual", "Straight", "is drawn to the other sex", 0, false, false, false, false, 2 },
		};
#undef SAK
#undef DEDK
#undef DEDB
		constexpr int kCount = static_cast<int>(std::size(kKinks));
		constexpr std::string_view kBehavior = SAB;
#undef SAB
		constexpr auto kSaTab = "Sexual Kinks";   // D-DT14
		constexpr auto kSaClass = "SeverActionsNativeExt2";

		bool SameText(std::string_view a, std::string_view b) { return a.size() == b.size() && _strnicmp(a.data(), b.data(), a.size()) == 0; }

		// ---- the store ----
		std::mutex g_mx;
		std::unordered_map<std::uint32_t, KinkRecord> g_records;
	}

	// ---- S482 (DT-3b): custom kinks after the built-in set ----
	namespace
	{
		std::array<KinkDef, 40>  g_custom{};       // constant-initialized: readable before data load
		std::atomic<int>         g_nCustom{ 0 };
		std::mutex               g_poolMx;
		std::deque<std::string>  g_pool;           // never shrinks: the KinkDef pointers stay valid
		const char* Intern(std::string a_s)
		{
			std::lock_guard lk(g_poolMx);
			return g_pool.emplace_back(std::move(a_s)).c_str();
		}
		void DefineInSa(int k);
	}

	int            KinkCount() { return kCount + g_nCustom.load(); }
	const KinkDef& KinkAt(int a_kink) { return a_kink < kCount ? kKinks[a_kink] : g_custom[static_cast<std::size_t>(a_kink - kCount)]; }

	int KinksAddCustom(const std::string& a_id, const std::string& a_name, const std::string& a_desc)
	{
		const int n = g_nCustom.load();
		if (n >= static_cast<int>(g_custom.size())) return -1;
		auto& d = g_custom[static_cast<std::size_t>(n)];
		d.key = Intern("custom:" + a_id);
		d.saKey = Intern("regalrascal.ded:kinks.custom." + a_id);   // 4.9 A (D-DT66)
		d.name = Intern(a_name);
		d.desc = Intern(a_desc);
		d.weight = 0.0f;   // never rolled until the player raises kw.custom:<id>
		d.scene = false;
		d.dedBlock = true;
		d.custom = true;
		d.gone = false;
		g_nCustom.store(n + 1);
		if (SaReady()) DefineInSa(kCount + n);
		return kCount + n;
	}

	void KinksUpdateCustom(int a_kink, const std::string& a_name, const std::string& a_desc)
	{
		if (a_kink < kCount || a_kink >= KinkCount()) return;
		auto& d = g_custom[static_cast<std::size_t>(a_kink - kCount)];
		d.name = Intern(a_name);
		d.desc = Intern(a_desc);
		if (SaReady()) DefineInSa(a_kink);
	}

	void KinksGoneCustom(int a_kink)
	{
		if (a_kink >= kCount && a_kink < KinkCount()) g_custom[static_cast<std::size_t>(a_kink - kCount)].gone = true;
	}

	int KinkFromKey(std::string_view a_key)
	{
		for (int i = 0; i < KinkCount(); ++i)
			if (SameText(a_key, KinkAt(i).key)) return i;
		return -1;
	}

	int KinkFromSaKey(std::string_view a_key)   // Papyrus' string pool may re-case a key
	{
		for (int i = 0; i < KinkCount(); ++i)
			if (SameText(a_key, KinkAt(i).saKey)) return i;
		return -1;
	}

	// S478 (D-DT77, ded-dominance-spec 4.1): the Dominant / Submissive kinks are the dominance score's traits. DeDService
	// reads them from the mod event DeD_DomTrait (strArg dominant | submissive | none, sender = the actor); both = none
	// (a switch). No DLL link between the two: without DeDService nobody listens.
	void DomPush(std::uint32_t a_actor)
	{
		if (auto* q = SKSE::GetTaskInterface())
			q->AddTask([a_actor]() {
				auto* a = RE::TESForm::LookupByID<RE::Actor>(a_actor);
				auto* src = SKSE::GetModCallbackEventSource();
				if (!a || !src) return;
				const int sub = KinkFromKey("submissive"), dom = KinkFromKey("dominant");
				bool d = false, u = false;
				for (const auto& e : KinkStore::Of(a_actor)) {
					d = d || e.kink == dom;
					u = u || e.kink == sub;
				}
				const char* k = d && !u ? "dominant" : u && !d ? "submissive" : "none";
				SKSE::ModCallbackEvent ev{ "DeD_DomTrait", k, 0.0f, a };
				src->SendEvent(&ev);
				SKSE::log::info("[DirtyTalk] dominance trait {} -> {} sent -- S478", a->GetName(), k);
			});
	}

	namespace
	{
		bool IsDomKink(int a_kink) { return a_kink >= 0 && (a_kink == KinkFromKey("dominant") || a_kink == KinkFromKey("submissive")); }
	}

	namespace KinkStore
	{
		std::vector<KinkEntry> Of(std::uint32_t a_actor)
		{
			std::lock_guard lk(g_mx);
			auto it = g_records.find(a_actor);
			return it != g_records.end() ? it->second.kinks : std::vector<KinkEntry>{};
		}

		bool Add(std::uint32_t a_actor, int a_kink, KinkSource a_source, bool a_inSa)
		{
			if (a_kink < 0 || a_kink >= KinkCount()) return false;
			const float day = DaysPassed();
			{
				std::lock_guard lk(g_mx);
				auto& r = g_records[a_actor];
				r.actor = a_actor;
				for (auto& k : r.kinks) {
					if (k.kink == a_kink) {
						k.inSa = k.inSa || a_inSa;
						return false;
					}
				}
				r.kinks.push_back({ a_kink, a_source, a_inSa, day });
			}
			if (IsDomKink(a_kink)) DomPush(a_actor);   // S478
			return true;
		}

		bool Remove(std::uint32_t a_actor, int a_kink)
		{
			bool gone = false;
			{
				std::lock_guard lk(g_mx);
				auto it = g_records.find(a_actor);
				gone = it != g_records.end() && std::erase_if(it->second.kinks, [&](const KinkEntry& k) { return k.kink == a_kink; }) > 0;
			}
			if (gone && IsDomKink(a_kink)) DomPush(a_actor);   // S478
			return gone;
		}

		void SetInSa(std::uint32_t a_actor, int a_kink, bool a_inSa)
		{
			std::lock_guard lk(g_mx);
			auto it = g_records.find(a_actor);
			if (it == g_records.end()) return;
			for (auto& k : it->second.kinks)
				if (k.kink == a_kink) k.inSa = a_inSa;
		}

		int DropSaEverywhere(int a_kink)
		{
			std::lock_guard lk(g_mx);
			int n = 0;
			for (auto& [id, r] : g_records) n += static_cast<int>(std::erase_if(r.kinks, [&](const KinkEntry& k) { return k.kink == a_kink && k.inSa; }));
			return n;
		}

		void ForgetSa()
		{
			std::lock_guard lk(g_mx);
			for (auto& [id, r] : g_records)
				for (auto& k : r.kinks) k.inSa = false;
		}

		bool Rolled(std::uint32_t a_actor)
		{
			std::lock_guard lk(g_mx);
			auto it = g_records.find(a_actor);
			return it != g_records.end() && it->second.rolled;
		}

		void SetRolled(std::uint32_t a_actor)
		{
			std::lock_guard lk(g_mx);
			auto& r = g_records[a_actor];
			r.actor = a_actor;
			r.rolled = true;
		}

		void Forget(std::uint32_t a_actor)
		{
			std::lock_guard lk(g_mx);
			g_records.erase(a_actor);
		}

		std::vector<KinkRecord> All()
		{
			std::lock_guard lk(g_mx);
			std::vector<KinkRecord> out;
			for (auto& [id, r] : g_records)
				if (r.rolled || !r.kinks.empty()) out.push_back(r);
			return out;
		}

		void Load(std::vector<KinkRecord> a_records)
		{
			std::lock_guard lk(g_mx);
			g_records.clear();
			for (auto& r : a_records) {
				const auto id = r.actor;
				g_records[id] = std::move(r);
			}
		}

		void Clear()
		{
			std::lock_guard lk(g_mx);
			g_records.clear();
		}
	}

	// ---- SeverActions Bio Blocks (API v4) ----
	namespace
	{
		enum class Sa : int { Absent, Asking, Old, Ready };
		std::atomic<int> g_sa{ static_cast<int>(Sa::Absent) };
		std::unordered_set<std::uint32_t> g_readOnce;           // game thread, per load
		std::unordered_map<std::uint32_t, std::uint32_t> g_writes;   // game thread: bumped at each write's start and end

		// S501 (a user's 0.7.0 log, OStim and no SexLab): SexLabStatistics is SexLab's script; with it missing the call was refused
		// and the Dirty Talk page stopped answering after the next one ("did not answer"). Asked only with SexLab.esm loaded,
		// and never again in this game after one refusal. False: not asked (the caller goes on without SexLab's answer).
		std::atomic<bool> g_slOff{ false };
		bool AskSexLabSexuality(RE::Actor* a_actor, Done a_done)
		{
			if (g_slOff.load()) return false;
			auto* d = RE::TESDataHandler::GetSingleton();
			if (!d || (!d->LookupLoadedModByName("SexLab.esm") && !d->LookupLoadedLightModByName("SexLab.esm"))) {
				g_slOff = true;
				SKSE::log::info("{} orientation: SexLab.esm not loaded - SexLab's sexuality is not asked (S501)", kTag);
				return false;
			}
			if (VmCall("SexLabStatistics", "GetSexuality", std::move(a_done), a_actor)) return true;
			g_slOff = true;
			SKSE::log::info("{} orientation: SexLabStatistics.GetSexuality refused - not asked again this game (S501)", kTag);
			return false;
		}

		template <class... Args>
		bool Call(const char* a_fn, Done a_done, Args... a_args)
		{
			return VmCall(kSaClass, a_fn, std::move(a_done), std::move(a_args)...);
		}

			void ApplyInSa(std::uint32_t a_actor, int a_kink)
		{
			auto* a = RE::TESForm::LookupByID<RE::Actor>(a_actor);
			if (!SaReady() || !a || a->IsChild()) return;   // R0
			if (std::string_view(KinkAt(a_kink).key) == "heterosexual") return;   // S494k: DeD-only
			++g_writes[a_actor];
			Call("BioApi_Apply", [a_actor, a_kink](const Answer& r) {
				++g_writes[a_actor];
				if (r.truthy) KinkStore::SetInSa(a_actor, a_kink, true);
				SKSE::log::info("{} SA sync {} +{}: {}", kTag, NameOf(a_actor), KinkAt(a_kink).key,
					r.truthy ? "applied" : "refused (the block is not in this player's library); kept on the card only");
				PanelRefresh(a_actor);
			}, static_cast<RE::Actor*>(a), RE::BSFixedString(KinkAt(a_kink).saKey));
		}

		void UnapplyInSa(std::uint32_t a_actor, int a_kink)
		{
			auto* a = RE::TESForm::LookupByID<RE::Actor>(a_actor);
			if (!SaReady() || !a) return;
			++g_writes[a_actor];
			Call("BioApi_Unapply", [a_actor, a_kink](const Answer& r) {
				++g_writes[a_actor];
				SKSE::log::info("{} SA sync {} -{}: {}", kTag, NameOf(a_actor), KinkAt(a_kink).key, r.truthy ? "removed" : "not applied in this save");
				KinksRead(a_actor, "after a removal");   // an every-save or faction block stays: it comes back here
			}, static_cast<RE::Actor*>(a), RE::BSFixedString(KinkAt(a_kink).saKey));
		}

		// Mirror what SeverActions shows for the actor into the store; the traits are its Sexual Behavior blocks.
		using ReadDone = std::function<void(const std::set<std::string>& a_traits)>;
		void Read(std::uint32_t a_actor, const char* a_why, ReadDone a_then, int a_try = 0)
		{
			auto* a = RE::TESForm::LookupByID<RE::Actor>(a_actor);
			if (!SaReady() || !a || a->IsChild()) return;   // R0
			const std::string why = a_why;
			const auto writes = g_writes[a_actor];
			Call("BioApi_ListApplied", [a_actor, why, then = std::move(a_then), writes, a_try](const Answer& r) {
				if (!r.isArray) {
					SKSE::log::warn("{} SA read {} ({}): no list came back; nothing changed", kTag, NameOf(a_actor), why);
					return;
				}
				if (writes != g_writes[a_actor]) {   // a write crossed this read: the list may be stale
					if (a_try < 3) Read(a_actor, why.c_str(), then, a_try + 1);
					return;
				}
				std::set<int> there;
				std::set<std::string> traits;
				for (const auto& line : r.lines) {   // kind TAB tab TAB title TAB key (the key last, may be missing)
					const auto p1 = line.find('\t');
					const auto p2 = p1 == std::string::npos ? p1 : line.find('\t', p1 + 1);
					const auto p3 = p2 == std::string::npos ? p2 : line.find('\t', p2 + 1);
					if (p3 == std::string::npos) continue;
					std::string key = line.substr(p3 + 1);
					if (const int k = KinkFromSaKey(key); k >= 0) there.insert(k);
					if (key.size() > kBehavior.size() && SameText(std::string_view(key).substr(0, kBehavior.size()), kBehavior)) {
						std::string t = key.substr(kBehavior.size());
						for (auto& c : t) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
						traits.insert(std::move(t));
					}
				}
				int plus = 0, minus = 0;
				for (const int k : there) plus += KinkStore::Add(a_actor, k, KinkSource::SeverActions, true) ? 1 : 0;
				for (const auto& e : KinkStore::Of(a_actor))
					if (e.inSa && !there.contains(e.kink)) minus += KinkStore::Remove(a_actor, e.kink) ? 1 : 0;
				SKSE::log::info("{} SA sync {} ({}): {} kink(s) there, +{}/-{}", kTag, NameOf(a_actor), why, there.size(), plus, minus);
				if (plus || minus) PanelRefresh(a_actor);
				if (then) then(traits);
			}, static_cast<RE::Actor*>(a));
		}

		// SeverActions_BioBlockChanged: what TAB who TAB formID TAB tab TAB title TAB key
		void OnBlockChanged(const std::string& a_text)
		{
			std::vector<std::string> f;
			std::size_t from = 0;
			for (;;) {
				const auto at = a_text.find('\t', from);
				f.push_back(a_text.substr(from, at == std::string::npos ? at : at - from));
				if (at == std::string::npos) break;
				from = at + 1;
			}
			if (f.size() < 6) return;   // the player's own block: no key
			const int kink = KinkFromSaKey(f[5]);
			if (kink < 0) return;
			const auto id = static_cast<std::uint32_t>(std::strtoll(f[2].c_str(), nullptr, 10));
			SKSE::log::info("{} SA event {} by {} {} {}", kTag, f[0], f[1], id ? NameOf(id) : std::string("-"), KinkAt(kink).key);
			if (_stricmp(f[0].c_str(), "deleted") == 0) {
				const int n = KinkStore::DropSaEverywhere(kink);
				SKSE::log::info("{} SA sync: block {} deleted, {} actor(s) lost it", kTag, KinkAt(kink).key, n);
				return;
			}
			if (_stricmp(f[0].c_str(), "rules") == 0) {
				g_readOnce.clear();   // a faction rule: everyone is read again when next needed
				return;
			}
			if (!id) return;
			if (RE::TESForm::LookupByID<RE::Actor>(id)) {
				Read(id, f[1].c_str(), nullptr);
			} else if (_stricmp(f[0].c_str(), "removed") == 0) {
				KinkStore::Remove(id, kink);   // someone far away, not in memory
			}
		}

		struct ModSink : RE::BSTEventSink<SKSE::ModCallbackEvent>
		{
			RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent* a_event, RE::BSTEventSource<SKSE::ModCallbackEvent>*) override
			{
				if (a_event && a_event->eventName == "SeverActions_BioBlockChanged") {
					if (auto* tasks = SKSE::GetTaskInterface()) {
						const std::string text = a_event->strArg.c_str() ? a_event->strArg.c_str() : "";
						tasks->AddTask([text, s = g_vmSession.load()]() {
							if (s == g_vmSession && SaReady()) OnBlockChanged(text);
						});
					}
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		} g_sink;

		// ---- the random roll (5.6) ----
		std::mt19937& Rng()
		{
			static std::mt19937 rng{ std::random_device{}() };
			return rng;
		}

		bool AnyRoll() { return Setting("kink.random") >= 0.5f || Setting("behav.random") >= 0.5f || Setting("orient.random") >= 0.5f; }   // S494k

		bool MayRoll(RE::Actor* a)
		{
			return a && !a->IsPlayerRef() && !a->IsChild() && !a->IsDead() && IsHumanoid(a) && AnyRoll() && Setting("dt.on") >= 0.5f &&
			       !KinkStore::Rolled(a->GetFormID());
		}

		bool RollToSa() { return SaReady() && Setting("kink.write_sa") >= 0.5f && Setting("kink.random_sa") >= 0.5f; }
		void ApplyInSa(std::uint32_t a_actor, int a_kink);

		// S494k (the user): the other Sexual Behavior traits, by weight (kw.<key>), 0..behav.max; SeverActions' own traits decide
		void RollBehavior(std::uint32_t a_actor, const std::set<std::string>& a_traits)
		{
			if (Setting("behav.random") < 0.5f) return;
			const auto have = KinkStore::Of(a_actor);
			int mine = 0;
			for (const auto& e : have)
				if (KinkAt(e.kink).group == 1 && !IsDomKink(e.kink)) ++mine;
			bool saOwn = false;
			for (const auto& t : a_traits) saOwn = saOwn || (t != "dominant" && t != "submissive" && t != "homosexual");
			if (mine || saOwn) {
				SKSE::log::info("{} behavior rolled {}: none (already has traits) -- S494k", kTag, NameOf(a_actor));
				return;
			}
			const int most = std::clamp(static_cast<int>(Setting("behav.max")), 0, 4);
			const int count = std::uniform_int_distribution<int>(0, most)(Rng());
			static constexpr std::pair<const char*, const char*> kApart[] = { { "shy", "bold" }, { "gentle", "violent" }, { "innocent", "depraved" },
				{ "celibate", "very-high-libido" }, { "reserved", "flirtatious" } };
			std::set<int> taken;
			for (const auto& e : have) taken.insert(e.kink);
			std::string keys;
			for (int n = 0; n < count; ++n) {
				std::vector<double> w(static_cast<std::size_t>(KinkCount()), 0.0);
				double sum = 0.0;
				for (int k = 0; k < KinkCount(); ++k) {
					if (KinkAt(k).group != 1 || IsDomKink(k) || taken.contains(k)) continue;
					bool clash = false;
					for (const auto& [x, y] : kApart) {
						const std::string_view key = KinkAt(k).key;
						if ((key == x && taken.contains(KinkFromKey(y))) || (key == y && taken.contains(KinkFromKey(x)))) clash = true;
					}
					if (clash) continue;
					w[k] = std::max(0.0f, Setting(std::string("kw.") + KinkAt(k).key));
					sum += w[k];
				}
				if (sum <= 0.0) break;
				const int k = std::discrete_distribution<int>(w.begin(), w.end())(Rng());
				taken.insert(k);
				KinkStore::Add(a_actor, k, KinkSource::Random, false);
				keys += (keys.empty() ? "" : ", ") + std::string(KinkAt(k).key);
				if (RollToSa()) ApplyInSa(a_actor, k);
			}
			SKSE::log::info("{} behavior rolled {}: {} (count {} of {}) -- S494k", kTag, NameOf(a_actor), keys.empty() ? "none" : keys, count, most);
		}

		// S494k (the user): orientation at random (off by default): SeverActions' or SexLab's own value is kept
		void RollOrientation(std::uint32_t a_actor)
		{
			if (Setting("orient.random") < 0.5f) return;
			for (const auto& e : KinkStore::Of(a_actor))
				if (KinkAt(e.kink).group == 2) return;   // set already
			auto* a = RE::TESForm::LookupByID<RE::Actor>(a_actor);
			if (!a) return;
			const auto roll = [a_actor](int a_sl) {
				if (a_sl == 1 || a_sl == 2) {
					SKSE::log::info("{} orientation {}: SexLab's ({}) kept, no roll -- S494k", kTag, NameOf(a_actor), a_sl == 1 ? "gay / lesbian" : "bisexual");
					return;
				}
				static constexpr const char* kKey[4] = { "heterosexual", "homosexual", "bisexual", "asexual" };
				std::vector<double> w{ std::max(0.0f, Setting("orient.w.straight")), std::max(0.0f, Setting("orient.w.gay")),
					std::max(0.0f, Setting("orient.w.bi")), std::max(0.0f, Setting("orient.w.ace")) };
				if (w[0] + w[1] + w[2] + w[3] <= 0.0) return;
				const int o = std::discrete_distribution<int>(w.begin(), w.end())(Rng());
				const int k = KinkFromKey(kKey[o]);
				KinkStore::Add(a_actor, k, KinkSource::Random, false);
				if (o != 0 && RollToSa()) ApplyInSa(a_actor, k);
				SKSE::log::info("{} orientation rolled {}: {} -- S494k", kTag, NameOf(a_actor), KinkAt(k).name);
				PanelRefresh(a_actor);
			};
			if (!AskSexLabSexuality(a, [roll](const Answer& r) { roll(r.number); })) roll(0);   // S501
		}

			void Roll(std::uint32_t a_actor, const std::set<std::string>& a_traits)
		{
			auto* a = RE::TESForm::LookupByID<RE::Actor>(a_actor);
			if (!MayRoll(a)) return;
			KinkStore::SetRolled(a_actor);
			RollBehavior(a_actor, a_traits);   // S494k
			RollOrientation(a_actor);          // S494k
			if (Setting("kink.random") < 0.5f) {
				PanelRefresh(a_actor);
				return;
			}
			const int sub = KinkFromKey("submissive"), dom = KinkFromKey("dominant");
			auto have = KinkStore::Of(a_actor);
			for (const auto& e : have) {
				// SeverActions' own dominant / submissive traits bend the roll; any other kink means "already set"
				if (e.source == KinkSource::SeverActions && (e.kink == sub || e.kink == dom)) continue;
				if (KinkAt(e.kink).group != 0 && !IsDomKink(e.kink)) continue;   // S494k: traits and orientation are not kinks
				SKSE::log::info("{} kinks rolled {}: none (already has {})", kTag, NameOf(a), KinkAt(e.kink).key);
				return;
			}
			// S452 (the user): the setting is 0-4, default 2; a depraved or very high libido trait may go one past it (4 at most)
			const int most = std::clamp(static_cast<int>(Setting("kink.max")), 0, 4);
			int count = std::uniform_int_distribution<int>(0, most)(Rng());
			int bonus = 0;
			for (const char* t : { "celibate", "innocent", "shy" }) count -= a_traits.contains(t) ? 1 : 0;
			for (const char* t : { "depraved", "very-high-libido" }) bonus += a_traits.contains(t) ? 1 : 0;
			count = std::clamp(count + bonus, 0, std::min(4, most + (bonus > 0 ? 1 : 0)));

			const bool both = a_traits.contains("switch");
			std::set<int> taken;
			for (const auto& e : have) taken.insert(e.kink);
			std::string keys;
			for (int n = 0; n < count; ++n) {
				std::vector<double> w(static_cast<std::size_t>(KinkCount()), 0.0);
				double sum = 0.0;
				for (int k = 0; k < KinkCount(); ++k) {
					if (taken.contains(k) || KinkAt(k).gone) continue;
					if (KinkAt(k).group != 0 && !IsDomKink(k)) continue;   // S494k: kinks only (Dominant / Submissive as before)
					if (!both && ((k == sub && taken.contains(dom)) || (k == dom && taken.contains(sub)))) continue;
					w[k] = std::max(0.0f, Setting(std::string("kw.") + KinkAt(k).key));
					sum += w[k];
				}
				if (sum <= 0.0) break;
				const int k = std::discrete_distribution<int>(w.begin(), w.end())(Rng());
				taken.insert(k);
				KinkStore::Add(a_actor, k, KinkSource::Random, false);
				keys += (keys.empty() ? "" : ", ") + std::string(KinkAt(k).key);
				if (SaReady() && Setting("kink.write_sa") >= 0.5f && Setting("kink.random_sa") >= 0.5f) ApplyInSa(a_actor, k);
			}
			std::string traits;
			for (const auto& t : a_traits) traits += (traits.empty() ? "" : ", ") + t;
			SKSE::log::info("{} kinks rolled {}: {} (source random; count {} of {}; SA traits: {})", kTag, NameOf(a), keys.empty() ? "none" : keys,
				count, most, traits.empty() ? "none" : traits);
			PanelRefresh(a_actor);
		}

		// The bio text without SeverActions (5.4). Called from SkyrimNet's threads: the store and settings only.
		std::string BioText(RE::Actor* a_actor)
		{
			if (!a_actor || a_actor->IsChild() || Setting("kink.bio") < 0.5f || Setting("dt.on") < 0.5f) return "";   // R0; S452 master switch
			if (CardOf(a_actor->GetFormID()).empty()) return "";   // S481 (the user): only in or watching a scene
			if (g_sa != static_cast<int>(Sa::Absent) && g_sa != static_cast<int>(Sa::Old)) return "";   // SeverActions writes the bio
			std::string out;
			for (const auto& e : KinkStore::Of(a_actor->GetFormID())) out += std::format("{}- {}: {}", out.empty() ? "" : "\n", KinkAt(e.kink).name, KinkAt(e.kink).desc);
			return out;
		}
	}

	bool SaReady() { return g_sa == static_cast<int>(Sa::Ready); }

	void KinksRead(std::uint32_t a_actor, const char* a_why) { Read(a_actor, a_why, nullptr); }

	void KinksReadOnce(std::uint32_t a_actor, const char* a_why)
	{
		if (SaReady() && g_readOnce.insert(a_actor).second) Read(a_actor, a_why, nullptr);
	}

	bool KinkAssign(RE::Actor* a_actor, int a_kink)
	{
		if (!a_actor || a_actor->IsChild() || a_kink < 0 || a_kink >= KinkCount()) return false;   // R0
		const auto id = a_actor->GetFormID();
		const bool added = KinkStore::Add(id, a_kink, KinkSource::Manual, false);
		SKSE::log::info("{} kink {} +{} (manual){}", kTag, NameOf(a_actor), KinkAt(a_kink).key, added ? "" : " already set");
		if (added && SaReady() && Setting("kink.write_sa") >= 0.5f) ApplyInSa(id, a_kink);
		return added;
	}

	bool KinkUnassign(RE::Actor* a_actor, int a_kink)
	{
		if (!a_actor || a_kink < 0 || a_kink >= KinkCount()) return false;
		const auto id = a_actor->GetFormID();
		bool inSa = false;
		for (const auto& e : KinkStore::Of(id))
			if (e.kink == a_kink) inSa = e.inSa;
		if (inSa && SaReady() && Setting("kink.write_sa") < 0.5f) return false;
		KinkStore::Remove(id, a_kink);
		SKSE::log::info("{} kink {} -{} (manual)", kTag, NameOf(a_actor), KinkAt(a_kink).key);
		if (SaReady() && Setting("kink.write_sa") >= 0.5f) UnapplyInSa(id, a_kink);
		return true;
	}

	void KinksOnTalk(std::uint32_t a_from, std::uint32_t a_to)
	{
		constexpr std::uint32_t kPlayer = 0x14;
		const auto npc = a_from == kPlayer ? a_to : a_to == kPlayer ? a_from : 0;
		if (!npc || npc == kPlayer || !AnyRoll() || Setting("dt.on") < 0.5f || KinkStore::Rolled(npc)) return;   // S494k: any roll
		auto* tasks = SKSE::GetTaskInterface();
		if (!tasks) return;
		tasks->AddTask([npc]() {
			if (!MayRoll(RE::TESForm::LookupByID<RE::Actor>(npc))) return;
			if (SaReady()) {   // SeverActions first: its kinks and traits decide
				g_readOnce.insert(npc);
				Read(npc, "before the roll", [npc](const std::set<std::string>& t) { Roll(npc, t); });
			} else if (g_sa != static_cast<int>(Sa::Asking)) {
				Roll(npc, {});
			}
		});
	}

	// ---- S494k (the user): orientation ----
	namespace
	{
		std::mutex                              g_slMx;
		std::unordered_map<std::uint32_t, int>  g_sl;   // SexLab P+ sexuality: 0 straight, 1 gay / lesbian, 2 bisexual
		constexpr const char*                   kOKey[4] = { "heterosexual", "homosexual", "bisexual", "asexual" };
	}

	int OrientationOf(std::uint32_t a_actor, const char** a_from)
	{
		int best = -1, rank = -1;
		for (const auto& e : KinkStore::Of(a_actor)) {
			if (KinkAt(e.kink).group != 2) continue;
			const int r = e.source == KinkSource::Manual ? 3 : e.source == KinkSource::SeverActions ? 2 : 1;   // yours > SeverActions > random
			if (r <= rank) continue;
			rank = r;
			for (int o = 0; o < 4; ++o)
				if (std::string_view(KinkAt(e.kink).key) == kOKey[o]) best = o;
			if (a_from) *a_from = r == 3 ? "you" : r == 2 ? "SeverActions" : "random";
		}
		if (best >= 0) return best;
		{
			std::lock_guard lk(g_slMx);
			if (auto it = g_sl.find(a_actor); it != g_sl.end() && (it->second == 1 || it->second == 2)) {
				if (a_from) *a_from = "SexLab";
				return it->second;
			}
		}
		if (a_from) *a_from = "default";
		return kStraight;
	}

	const char* OrientationName(std::uint32_t a_actor, int a_o)
	{
		auto* a = RE::TESForm::LookupByID<RE::Actor>(a_actor);
		return a_o == kGay ? (a && IsFemale(a) ? "Lesbian" : "Gay") : a_o == kBi ? "Bisexual" : a_o == kAsexual ? "Asexual" : "Straight";
	}

	void OrientationAskSexLab(RE::Actor* a_actor)
	{
		if (!a_actor || a_actor->IsChild()) return;
		const auto id = a_actor->GetFormID();
		AskSexLabSexuality(a_actor, [id](const Answer& r) {   // S501
			std::lock_guard lk(g_slMx);
			g_sl[id] = r.number;
		});
	}

	bool OrientationSet(RE::Actor* a_actor, int a_o)
	{
		if (!a_actor || a_actor->IsChild() || a_o < 0 || a_o > 3) return false;   // R0
		const auto id = a_actor->GetFormID();
		const int want = KinkFromKey(kOKey[a_o]);
		for (const auto& e : KinkStore::Of(id))
			if (KinkAt(e.kink).group == 2 && e.kink != want) KinkUnassign(a_actor, e.kink);
		bool have = false;
		for (const auto& e : KinkStore::Of(id)) have = have || e.kink == want;
		if (!have) KinkAssign(a_actor, want);
		SKSE::log::info("{} orientation {} set to {} (manual) -- S494k", kTag, NameOf(id), KinkAt(want).name);
		return true;
	}

	// The backdrop (the user: a base, never the focus): "drawn to women; playful, romantic". a_card: the card's wording
	std::string NatureText(std::uint32_t a_actor, bool a_card)
	{
		auto* a = RE::TESForm::LookupByID<RE::Actor>(a_actor);
		if (!a) return "";
		const int o = OrientationOf(a_actor);
		const bool fem = IsFemale(a);
		std::string out = o == kGay ? (fem ? "drawn to women" : "drawn to men") : o == kBi ? "drawn to both men and women" :
		                  o == kAsexual ? "little drawn to sex by nature" : (fem ? "drawn to men" : "drawn to women");
		std::vector<std::string> traits;
		for (const auto& e : KinkStore::Of(a_actor)) {
			const auto& d = KinkAt(e.kink);
			if (d.group != 1 || d.gone) continue;
			if (a_card && (std::string_view(d.key) == "dominant" || std::string_view(d.key) == "submissive")) continue;   // the card has their own rows
			std::string n = d.name;
			for (auto& c : n) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			traits.push_back(std::string_view(d.key) == "celibate" ? n + " (a vow)" : n);
		}
		for (const auto& t : traits) out += (&t == &traits.front() ? "; " : ", ") + t;
		return out;
	}

	void KinksInit()
	{
		if (auto* src = SKSE::GetModCallbackEventSource()) src->AddEventSink(&g_sink);
		bool ok = false;
		if (FindFunctions() && PublicRegisterDecorator)
			ok = PublicRegisterDecorator("ded_dt_kink_bio", "DeD Dirty Talk: the actor's kinks for the bio (empty unless the player turned it on and SeverActions is absent)",
				[](RE::Actor* a) { return BioText(a); });
		SKSE::log::info("{} kinks: {} in the set; bio decorator {}", kTag, kCount, ok ? "registered" : "NOT registered");
	}

	namespace
	{
		// D-DT14 / S482 (D-DT66): DeD's own blocks in SeverActions' Sexual Kinks tab, custom kinks included
		void DefineInSa(int k)
		{
			std::string text = KinkAt(k).desc;
			if (text.empty()) text = std::format("has a kink for {}", KinkAt(k).name);
			text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
			text += ".";
			Call("BioApi_Define", [k](const Answer& d) {
				SKSE::log::info("{} SA define {}: {}", kTag, KinkAt(k).saKey, d.truthy ? "ok" : "refused (the player hid it)");
			}, RE::BSFixedString(KinkAt(k).saKey), RE::BSFixedString(std::format("{}: {}", KinkAt(k).group ? "Sexual Behavior" : "Sexual Kinks", KinkAt(k).name)),
				RE::BSFixedString(text), RE::BSFixedString(KinkAt(k).group ? "Sexual Behavior" : kSaTab));   // S494k: DeD's orientation blocks in Sexual Behavior
		}
	}

	void KinksOnLoad()
	{
		{   // S478: DeDService forgot the traits at the load; push them again
			int n = 0;
			for (const auto& r : KinkStore::All())
				for (const auto& e : r.kinks)
					if (IsDomKink(e.kink)) {
						DomPush(r.actor);
						++n;
						break;
					}
			SKSE::log::info("[DirtyTalk] dominance traits pushed for {} actor(s) after the load -- S478", n);
		}
		++g_vmSession;
		g_readOnce.clear();
		g_writes.clear();
		auto* data = RE::TESDataHandler::GetSingleton();
		if (!data || (!data->LookupLoadedModByName("SeverActions.esp") && !data->LookupLoadedLightModByName("SeverActions.esp"))) {
			g_sa = static_cast<int>(Sa::Absent);
			KinkStore::ForgetSa();
			SKSE::log::info("{} SeverActions: not installed; kinks stay on the card{}", kTag, Setting("kink.bio") >= 0.5f ? " and in DeD's bio section" : "");
			return;
		}
		g_sa = static_cast<int>(Sa::Asking);
		const bool sent = Call("BioApi_Version", [](const Answer& r) {
			if (r.number < 4) {
				g_sa = static_cast<int>(Sa::Old);
				SKSE::log::warn("{} SeverActions: Bio Blocks API v{} (4 needed); treated as absent", kTag, r.number);
				return;
			}
			g_sa = static_cast<int>(Sa::Ready);
			SKSE::log::info("{} SeverActions: Bio Blocks API v{}", kTag, r.number);
			for (int k = 0; k < KinkCount(); ++k)
				if (KinkAt(k).dedBlock && !KinkAt(k).gone) DefineInSa(k);
			KinksReadOnce(0x14, "load");
		});
		if (!sent) g_sa = static_cast<int>(Sa::Old);
	}
}
