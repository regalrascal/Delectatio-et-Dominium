// DeD Dirty Talk - dynamic tags (spec 6.4 / 6.4b, leg DT-4; S480). Tags that appear by themselves, written when a
// scene ends (D-DT79): Rapist (every aggressor -> every victim of a scene with a victim; the hidden Victim-of
// counterpart, D-DT16) and Lover (the same pair together in more than N non-aggressive scenes; group scenes count for
// every pair, D-DT20). A scene counts only after 20 s. A dynamic tag the player removes stays removed (D-DT21). No
// tag ever involves a child (R0): a scene with a child is dropped, and each actor is checked again at the write. The
// player's children (6.4 row 2) are not written (D-DT80): they are children; Kinship's own decorator covers them.
// Game thread only. ASCII only.
#include "PCH.h"
#include "Module.h"
#include "Scene.h"
#include "Tags.h"

#include <algorithm>
#include <map>
#include <set>

namespace DT
{
	namespace
	{
		constexpr double kMinScene = 20.0;   // seconds a scene must run to count

		using Pair = std::pair<std::uint32_t, std::uint32_t>;   // low, high
		struct Snap
		{
			double                  start = 0.0, last = 0.0;
			std::set<std::uint32_t> actors, victims;
			bool                    nonConsent = false;
			std::string             forced;   // S494m (D-DT151): why the scene was not consensual ("" = nothing seen)
		};
		std::map<Pair, double> g_forcedPairs;   // S494m (D-DT151): Dirty Talk's forced approaches -> when their scene was asked for
		std::map<std::string, Snap> g_snaps;   // the running scenes as seen so far ("s<tid>" / "o<tid>")
		std::map<Pair, int> g_count;                                    // non-aggressive scenes together (cosave)
		std::set<std::tuple<std::uint32_t, std::uint32_t, std::uint8_t>> g_blocked;   // removed dynamic tags (cosave)

		Pair Ordered(std::uint32_t a, std::uint32_t b) { return a < b ? Pair{ a, b } : Pair{ b, a }; }

		bool Blocked(std::uint32_t h, std::uint32_t t, Role r) { return g_blocked.contains({ h, t, static_cast<std::uint8_t>(r) }); }

		bool Adult(std::uint32_t a_id, bool a_humanoid)
		{
			auto* a = RE::TESForm::LookupByID<RE::Actor>(a_id);
			return a && !a->IsChild() && (!a_humanoid || IsHumanoid(a));
		}

		bool HasRomance(std::uint32_t a, std::uint32_t b)
		{
			for (const auto& t : Store::Get().Between(a, b))
				if (CategoryOf(t.role) == Category::Romance) return true;
			for (const auto& t : Store::Get().Between(b, a))
				if (CategoryOf(t.role) == Category::Romance) return true;
			return false;
		}

		void Write(std::uint32_t h, std::uint32_t t, Role r, const char* a_why)
		{
			auto* tgt = RE::TESForm::LookupByID<RE::Actor>(t);
			const bool f = tgt && IsFemale(tgt);
			const Role back = Counterpart(r, f);
			if (Store::Get().Has(h, t, r)) return;
			if (Blocked(h, t, r) || Blocked(t, h, back)) {
				SKSE::log::info("[DeD.DT] dynamic tag {} -> {}: {} not written (the player removed it before) -- S480", NameOf(h), NameOf(t), RoleKey(r));
				return;
			}
			Store::Get().Add(h, t, r, f, Source::Auto, DaysPassed());
			SKSE::log::info("[DeD.DT] dynamic tag {} -> {}: {} written ({}) -- S480", NameOf(h), NameOf(t), RoleKey(r), a_why);
			BioChanged(h, t, r, back, false);
		}

		void Ended(const std::string& a_key, const Snap& s, double a_now)
		{
			const double ran = a_now - s.start;
			if (Setting("dt.on") < 0.5f) return;
			if (ran < kMinScene) {
				SKSE::log::info("[DeD.DT] dynamic tags: scene {} ran {:.0f} s (under {:.0f}); not counted -- S480", a_key, ran, kMinScene);
				return;
			}
			for (const auto id : s.actors)
				if (!Adult(id, false)) return;   // R0
			const bool aggressive = !s.victims.empty() || s.nonConsent;
			if (aggressive) {
				if (Setting("dyn.rapist") < 0.5f || s.victims.empty()) return;
				for (const auto v : s.victims)
					for (const auto a : s.actors)
						if (!s.victims.contains(a) && a != v) {
							auto *aa = RE::TESForm::LookupByID<RE::Actor>(a), *va = RE::TESForm::LookupByID<RE::Actor>(v);
							if (!IsRelatable(aa) || !IsRelatable(va)) {   // S481: no tag with an unnamed animal
								SKSE::log::info("[DeD.DT] dynamic tag {} -> {}: rapist not written (an animal without a name of its own) -- S481", NameOf(a), NameOf(v));
								continue;
							}
							Write(a, v, Role::Rapist, std::format("scene {}", a_key).c_str());
						}
				return;
			}
			if (!s.forced.empty()) {   // S494m (D-DT151, the user): only consensual scenes lead to lovers
				SKSE::log::info("[DeD.DT] dynamic tags: scene {} not counted for lovers ({}) -- S494m", a_key, s.forced);
				return;
			}
			if (Setting("dyn.lovers") < 0.5f) return;
			if (MarasOn()) {   // S494m (D-DT143, the user): MARAS owns the emergent generation of lovers
				SKSE::log::info("[DeD.DT] dynamic tags: scene {} - lovers are MARAS's to decide (D-DT143) -- S494m", a_key);
				return;
			}
			const int after = static_cast<int>(Setting("dyn.lovers_after"));
			const std::vector<std::uint32_t> ids(s.actors.begin(), s.actors.end());
			for (std::size_t i = 0; i < ids.size(); ++i)
				for (std::size_t j = i + 1; j < ids.size(); ++j) {
					const auto a = ids[i], b = ids[j];
					if (!Adult(a, true) || !Adult(b, true)) continue;   // D-DT17: no romance tag with a creature
					const int n = ++g_count[Ordered(a, b)];
					SKSE::log::info("[DeD.DT] dynamic tags: {} and {} together {} time(s) (lover after {}) -- S480", NameOf(a), NameOf(b), n, after);
					if (n > after && !HasRomance(a, b)) Write(a, b, Role::Lover, std::format("{} scenes together", n).c_str());
				}
		}
	}

	namespace
	{
		// S494m (D-DT151): signs that a scene is not consensual beyond SexLab's victims and the non-consent flag
		std::string ForcedWhy(const SceneInfo& s, double a_now)
		{
			for (const char* t : { "aggressive", "forced", "rape", "nonconsent", "non-consent" })
				if (s.tags.contains(t)) return std::format("scene tag '{}'", t);
			for (const auto id : s.actors) {
				const auto& f = FactsOf(id);
				if (f.downed) return std::format("{} downed (DeD)", NameOf(id));
				if (f.tied || f.restrained) return std::format("{} tied or restrained (DeD)", NameOf(id));
				if (f.groundAggressor) return std::format("{} held on the ground (DeD)", NameOf(id));
				if (s.dedRecord && f.dedTid == s.tid && f.dedBackend == (s.sexlab ? 1 : 2)) return std::format("{} the victim of a DeD scene", NameOf(id));
			}
			for (std::size_t i = 0; i < s.actors.size(); ++i)
				for (std::size_t j = i + 1; j < s.actors.size(); ++j) {
					auto it = g_forcedPairs.find(Ordered(s.actors[i], s.actors[j]));
					if (it != g_forcedPairs.end() && a_now - it->second < 180.0) return "a forced approach";
				}
			return {};
		}
	}

	void DynForcedApproach(std::uint32_t a_from, std::uint32_t a_to, double a_now)
	{
		g_forcedPairs[Ordered(a_from, a_to)] = a_now;
		SKSE::log::info("[DeD.DT] dynamic tags: forced approach {} -> {} noted (its scene is not consensual) -- S494m", NameOf(a_from), NameOf(a_to));
	}

	void DynTick(const std::vector<SceneInfo>& a_scenes, double a_now, bool a_drop)
	{
		if (a_drop) {   // R0: a child came into a running scene; nothing from these scenes is written
			if (!g_snaps.empty()) SKSE::log::info("[DeD.DT] dynamic tags: {} scene(s) dropped (a child was present) -- S480", g_snaps.size());
			g_snaps.clear();
			return;
		}
		std::set<std::string> seen;
		for (const auto& s : a_scenes) {
			if (!s.sex) continue;   // S534: a hug or a dance counts for no tag
			const std::string key = std::format("{}{}", s.sexlab ? "s" : "o", s.tid);
			seen.insert(key);
			auto [it, fresh] = g_snaps.try_emplace(key);
			auto& n = it->second;
			if (fresh) n.start = s.start;
			n.last = a_now;
			n.actors.insert(s.actors.begin(), s.actors.end());
			n.victims.insert(s.victims.begin(), s.victims.end());
			n.nonConsent = n.nonConsent || s.nonConsent;
			if (n.forced.empty()) n.forced = ForcedWhy(s, a_now);   // S494m (D-DT151)
		}
		for (auto it = g_snaps.begin(); it != g_snaps.end();) {
			if (seen.contains(it->first) || a_now - it->second.last < 3.0) {   // a thread id can be missing for a tick
				++it;
				continue;
			}
			Ended(it->first, it->second, a_now);
			it = g_snaps.erase(it);
		}
	}

	void DynRemoved(std::uint32_t a_holder, std::uint32_t a_target, Role a_role)
	{
		g_blocked.insert({ a_holder, a_target, static_cast<std::uint8_t>(a_role) });
		if (a_role == Role::Lover) g_count.erase(Ordered(a_holder, a_target));   // the count starts again (but the tag stays off)
		SKSE::log::info("[DeD.DT] dynamic tag {} -> {}: {} removed by the player; never written again -- S480", NameOf(a_holder), NameOf(a_target), RoleKey(a_role));
	}

	DynState DynSave()
	{
		DynState s;
		for (const auto& [p, n] : g_count) s.counts.push_back({ p.first, p.second, n });
		for (const auto& [h, t, r] : g_blocked) s.blocked.push_back({ h, t, static_cast<Role>(r) });
		return s;
	}

	void DynLoad(DynState a_state)
	{
		g_count.clear();
		g_blocked.clear();
		g_snaps.clear();
		g_forcedPairs.clear();
		for (const auto& c : a_state.counts) g_count[Ordered(c.a, c.b)] = c.n;
		for (const auto& b : a_state.blocked) g_blocked.insert({ b.holder, b.target, static_cast<std::uint8_t>(b.role) });
		SKSE::log::info("[DeD.DT] dynamic tags: {} pair count(s), {} removed tag(s) loaded -- S480", g_count.size(), g_blocked.size());
	}

	void DynClear()
	{
		g_count.clear();
		g_blocked.clear();
		g_snaps.clear();
	}

	int DynCount(std::uint32_t a, std::uint32_t b)
	{
		auto it = g_count.find(Ordered(a, b));
		return it == g_count.end() ? 0 : it->second;
	}
}
