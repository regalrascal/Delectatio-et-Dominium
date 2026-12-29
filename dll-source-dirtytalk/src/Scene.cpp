// DeD Dirty Talk - the scene reader (leg DT-3). Which actors share a SexLab / OStim scene, its roles, tags and acts, and
// the states of the other DeD modules on the participants (spec 4.7 C). Papyrus-only sources are called through the script
// engine (Vm.h) after a plugin check; answers arrive a frame or more later and are cached here. Game thread. ASCII only.
#include "PCH.h"
#include "Scene.h"

#include "Module.h"
#include "Vm.h"

#include <algorithm>
#include <unordered_map>

#include <nlohmann/json.hpp>

#include "DeDDowned_API.h"
#include "DeDUI_API.h"

namespace DT
{
	namespace
	{
		RE::TESFaction* g_sl = nullptr;
		RE::TESFaction* g_sla = nullptr;
		RE::TESQuest*   g_slQuest = nullptr;
		bool g_pplus = false, g_ostimNet = false, g_fhu = false, g_cum = false, g_baka = false, g_tats = false, g_service = false;
		float g_fhuMax = 0.0f;
		int   g_typeFn = 0;   // S534: OStimNet.GetThreadType (2.11): 0 not asked this load, 1 there, -1 missing (not asked again)
		const DeDDowned::Api1* g_downed = nullptr;

		std::vector<SceneInfo> g_scenes;
		struct Member { bool sexlab = false; int tid = -1; double asked = -100.0; };
		std::unordered_map<std::uint32_t, Member>     g_members;
		std::unordered_map<std::uint32_t, ActorFacts> g_facts;
		std::unordered_map<std::uint32_t, double>     g_factsAt;
		std::unordered_map<std::string, double>       g_sceneAt;
		double g_cardsAt = -100.0;

		// S455: fw = the arousal framework's own value, excite = OStim's in-scene excitement (-1 = no answer yet / not in OStim)
		struct Heat
		{
			int    live = -1;
			int    floor = 0;
			int    column = 0;
			bool   seen = false;
			float  fw = -1.0f;
			float  excite = -1.0f;
			bool   ostim = false;
			double at = -100.0, askedAt = -100.0;
		};
		// S455 (the user: DeD requires OSL Aroused or SLO Aroused NG; read the one that runs): detected by their SKSE DLLs, the
		// order DeD's Papyrus uses (OSL first). Classic = SexLab Aroused's faction only.
		enum class Fw { None, Classic, Osl, Slo };
		Fw g_fw = Fw::None;
		const char* FwName() { return g_fw == Fw::Osl ? "OSL Aroused" : g_fw == Fw::Slo ? "SLO Aroused NG" : g_fw == Fw::Classic ? "SexLab Aroused (faction)" : "none"; }
		std::unordered_map<std::uint32_t, Heat> g_heat;
		std::unordered_map<std::uint32_t, double> g_orgasmAt;   // DT-5: the closing turn

		std::string Low(std::string s)
		{
			for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			return s;
		}

		bool HasPlugin(const char* a_name)
		{
			auto* d = RE::TESDataHandler::GetSingleton();
			return d && (d->LookupLoadedModByName(a_name) || d->LookupLoadedLightModByName(a_name));
		}

		RE::Actor* Get(std::uint32_t id) { return id ? RE::TESForm::LookupByID<RE::Actor>(id) : nullptr; }

		SceneInfo* Find(bool a_sexlab, int a_tid)
		{
			for (auto& s : g_scenes)
				if (s.sexlab == a_sexlab && s.tid == a_tid) return &s;
			return nullptr;
		}

		// ---- SexLab (P+ and the classic framework share GetActorController and IsVictim) ----
		void ReadSexLab(const SceneInfo& s)
		{
			const int tid = s.tid;
			auto* first = s.actors.empty() ? nullptr : Get(s.actors.front());
			if (!g_slQuest || !first) return;
			const auto who = s.actors;
			VmCallForm(g_slQuest, "SexLabFramework", "GetActorController", [tid, who](const Answer& r) {
				if (!r.object) return;
				auto thread = r.object;
				for (const auto id : who) {
					auto* a = Get(id);
					if (!a) continue;
					VmCallOn(thread, "IsVictim", [tid, id](const Answer& v) {
						if (auto* sc = Find(true, tid)) {
							if (v.truthy) sc->victims.insert(id);
							else sc->victims.erase(id);
						}
					}, static_cast<RE::Actor*>(a));
				}
				const auto take = [tid](const Answer& t, bool a_fresh) {
					auto* sc = Find(true, tid);
					if (!sc || !t.isArray) return;
					if (a_fresh) sc->tags.clear();
					for (const auto& x : t.lines) sc->tags.insert(Low(x));
				};
				if (!g_pplus) {
					VmCallOn(thread, "GetTags", [take](const Answer& t) { take(t, true); });
					return;
				}
				VmCallOn(thread, "IsConsent", [tid](const Answer& c) {
					if (auto* sc = Find(true, tid)) sc->nonConsent = !c.truthy;
				});
				VmCallOn(thread, "GetActiveScene", [tid, thread, take](const Answer& sc1) {
					if (sc1.text.empty()) return;
					const std::string scene = sc1.text;
					VmCallOn(thread, "GetActiveStage", [tid, scene, take](const Answer& st) {
						auto* sc = Find(true, tid);
						const std::string id = scene + "/" + st.text;
						if (!sc || sc->sceneId == id) return;
						sc->sceneId = id;
						// S494k (the user): the phase follows the scene itself: the start, a middle stage, a climax stage or the end
						// S577: asked by the scene's first and ending stages, which every P+ since 2.18 has (GetNodeType is gone after 2.19.0)
						VmCall("SexLabRegistry", "GetStartAnimation", [tid, scene, stage = st.text](const Answer& first) {
							const bool isFirst = stage.empty() || _stricmp(first.text.c_str(), stage.c_str()) == 0;
							VmCall("SexLabRegistry", "GetEndingStages", [tid, scene, stage, isFirst, known = !first.text.empty()](const Answer& ends) {
								bool last = false;
								for (const auto& x : ends.lines) last = last || _stricmp(x.c_str(), stage.c_str()) == 0;
								const int type = isFirst ? 0 : last ? 2 : known ? 1 : -1;   // the numbers GetNodeType gave
								VmCall("SexLabRegistry", "GetClimaxStages", [tid, stage, type](const Answer& cl) {
									auto* s3 = Find(true, tid);
									if (!s3) return;
									bool climax = false;
									for (const auto& x : cl.lines) climax = climax || _stricmp(x.c_str(), stage.c_str()) == 0;
									const int hint = type < 0 ? -1 : type == 0 ? 0 : (type == 2 || climax) ? 2 : 1;
									if (hint != s3->stageHint)
										SKSE::log::info("{} scene SexLab {}: stage {} is {} -- S577", kTag, tid, stage,
											hint == 0 ? "the first" : hint == 2 ? (type == 2 ? "the last" : "a climax") : hint == 1 ? "a middle one" : "unknown");
									s3->stageHint = hint;
								}, RE::BSFixedString(scene), std::int32_t(-1));
							}, RE::BSFixedString(scene));
						}, RE::BSFixedString(scene));
						// the stage's own tags say what plays now; the scene's tags fill in what a stage leaves out
						VmCall("SexLabRegistry", "GetStageTags", [take](const Answer& t) { take(t, true); }, RE::BSFixedString(scene), RE::BSFixedString(st.text));
						VmCall("SexLabRegistry", "GetSceneTags", [tid](const Answer& t) {
							auto* s2 = Find(true, tid);
							if (!s2) return;
							std::string all;
							for (const auto& x : s2->tags) all += (all.empty() ? "" : ", ") + x;
							const bool stageKnows = s2->tags.size() > 2;
							for (const auto& x : t.lines) {
								const auto l = Low(x);
								// acts only from the stage when it names any; mood and gear tags hold for the whole scene
								if (!stageKnows || l == "rough" || l == "aggressive" || l == "forced" || l == "bound" || l == "yoke" || l == "cuffs" || l == "armbinder")
									s2->tags.insert(l);
							}
							SKSE::log::info("{} scene SexLab {}: stage tags [{}], {} scene tag(s)", kTag, tid, all, t.lines.size());
						}, RE::BSFixedString(scene));
					});
				});
			}, static_cast<RE::Actor*>(first));
		}

		// ---- OStim ----
		void ReadOStim(const SceneInfo& s)
		{
			const int tid = s.tid;
			if (tid < 0) return;
			if (g_ostimNet) {
				VmCall("OStimNet", "GetThreadIntent", [tid](const Answer& r) {
					auto* sc = Find(false, tid);
					if (!sc) return;
					sc->intent = Low(r.text);
					sc->intentKnown = true;   // S534
					sc->nonConsent = sc->intent == "aggressive";
				}, std::int32_t(tid));
				if (g_typeFn >= 0) {   // S534: a hug or a dance is no sex scene. 2.10.3 has no such function: every scene counts as sexual
					const auto missing = [] {
						if (g_typeFn != 0) return;
						g_typeFn = -1;
						SKSE::log::info("{} OStimNet has no GetThreadType (older than 2.11): every OStim scene counts as sexual -- S534", kTag);
					};
					if (!VmCall("OStimNet", "GetThreadType", [tid, missing](const Answer& r) {
							if (!r.isText) return missing();
							g_typeFn = 1;
							auto* sc = Find(false, tid);
							if (!sc) return;
							sc->type = Low(r.text);
							sc->typeKnown = true;
						}, std::int32_t(tid)))
						missing();
				}
				VmCall("OStimNet", "GetSecondaryActors", [tid](const Answer& r) {   // victims / submissives by OStimNet's roles
					auto* sc = Find(false, tid);
					if (!sc) return;
					sc->victims.clear();
					sc->subs.clear();
					for (const auto id : r.forms) {
						if (sc->intent == "aggressive") sc->victims.insert(id);
						else if (sc->intent == "dom") sc->subs.insert(id);
					}
				}, std::int32_t(tid));
			}
			VmCall("OThread", "GetActors", [tid](const Answer& r) {
				if (auto* sc = Find(false, tid)) sc->positions = r.forms;
			}, std::int32_t(tid));
			VmCall("OThread", "GetScene", [tid](const Answer& r) {
				auto* sc = Find(false, tid);
				if (!sc || r.text.empty() || sc->sceneId == r.text) return;
				const std::string id = r.text;
				sc->sceneId = id;
				VmCall("OMetadata", "GetSceneTags", [tid](const Answer& t) {
					if (auto* s2 = Find(false, tid)) {
						s2->tags.clear();
						for (const auto& x : t.lines) s2->tags.insert(Low(x));
					}
				}, RE::BSFixedString(id));
				VmCall("OMetadata", "GetActionTypes", [tid, id](const Answer& types) {
					const auto kinds = types.lines;
					VmCall("OMetadata", "GetActionActors", [tid, id, kinds](const Answer& from) {
						const auto givers = from.numbers;
						VmCall("OMetadata", "GetActionTargets", [tid, id, kinds, givers](const Answer& to) {
							auto* s2 = Find(false, tid);
							if (!s2 || s2->sceneId != id) return;
							s2->acts.clear();
							std::string all;
							auto at = [&](const std::vector<int>& v, std::size_t i) -> std::uint32_t {
								if (i >= v.size() || v[i] < 0 || static_cast<std::size_t>(v[i]) >= s2->positions.size()) return 0;
								return s2->positions[v[i]];
							};
							for (std::size_t i = 0; i < kinds.size(); ++i) {
								s2->acts.push_back({ Low(kinds[i]), at(givers, i), at(to.numbers, i) });
								all += (all.empty() ? "" : ", ") + Low(kinds[i]);
							}
							SKSE::log::info("{} scene OStim {}: '{}' acts [{}] intent '{}'", kTag, tid, id, all, s2->intent);
						}, RE::BSFixedString(id));
					}, RE::BSFixedString(id));
				}, RE::BSFixedString(id));
			}, std::int32_t(tid));
		}

		// ---- the DeD modules (4.7 C) ----
		using Put = std::function<void(ActorFacts&, const Answer&)>;
		Done Into(std::uint32_t a_id, Put a_put)
		{
			return [a_id, put = std::move(a_put)](const Answer& r) {
				if (auto it = g_facts.find(a_id); it != g_facts.end()) put(it->second, r);
			};
		}

		bool WornAny(RE::Actor* a, std::initializer_list<const char*> a_keywords)
		{
			for (int i = 0; i < 32; ++i) {
				auto* armo = a->GetWornArmor(static_cast<RE::BGSBipedObjectForm::BipedObjectSlot>(1u << i));
				if (!armo) continue;
				for (const char* k : a_keywords)
					if (armo->HasKeywordString(k)) return true;
			}
			return false;
		}

		void ReadFacts(RE::Actor* a)
		{
			const auto id = a->GetFormID();
			auto& f = g_facts[id];

			// native
			f.downed = f.realDefeat = f.restrained = false;
			f.beatenBy = 0;
			f.role.clear();
			if (g_downed) {
				f.downed = g_downed->GetPhase(id) != DeDDowned::Phase::None;
				f.beatenBy = f.downed ? g_downed->GetAggressor(id) : 0;
				f.restrained = g_downed->IsRestrained(id);
				char buf[32]{};
				g_downed->GetDownKind(id, buf, sizeof(buf));
				f.realDefeat = f.downed && (std::string_view(buf) == "party" || std::string_view(buf) == "enemy");
				buf[0] = 0;
				g_downed->GetEncounterRole(id, buf, sizeof(buf));
				f.role = buf;
			}
			f.bonds = WornAny(a, { "zad_DeviousHeavyBondage", "zad_DeviousArmbinder", "zad_DeviousYoke" });
			f.plug = WornAny(a, { "zad_DeviousPlugVaginal", "zad_DeviousPlugAnal", "zad_DeviousPlug" });
			f.chastity = WornAny(a, { "zad_DeviousBelt" });
			f.blind = WornAny(a, { "zad_DeviousBlindfold", "zad_DeviousHood" });

			// PapyrusUtil / DeDService / module scripts
			// S497: StorageUtil's natives take a Form; an Actor argument made the VM refuse every one of these reads
			static bool s497 = false;
			if (!s497) { s497 = true; SKSE::log::info("{} facts: StorageUtil reads pass the actor as a Form (S497)", kTag); }
			const auto getInt = [&](const char* key, int missing, Put put) {
				VmCall("StorageUtil", "GetIntValue", Into(id, std::move(put)), static_cast<RE::TESForm*>(a), RE::BSFixedString(key), std::int32_t(missing));
			};
			if (g_baka) {
				getInt("SNBaka.Tied", 0, [](ActorFacts& x, const Answer& r) { x.tied = r.number == 1; });
				getInt("SNBaka.OnGround", 0, [](ActorFacts& x, const Answer& r) { x.onGround = r.number == 1; });
				getInt("SkyrimNetSDB.SpankHeat", 0, [](ActorFacts& x, const Answer& r) { x.spank = r.number; });
				getInt("SNBaka.TearsOn", 0, [](ActorFacts& x, const Answer& r) { x.tears = r.number == 1; });
				getInt("SNBaka.SceneTid", -1, [](ActorFacts& x, const Answer& r) { x.dedTid = r.number; });
				getInt("SNBaka.SceneBackend", 0, [](ActorFacts& x, const Answer& r) { x.dedBackend = r.number; });
				VmCall("StorageUtil", "GetFormValue", Into(id, [](ActorFacts& x, const Answer& r) { x.groundAggressor = r.forms.empty() ? 0 : r.forms[0]; }),
					static_cast<RE::TESForm*>(a), RE::BSFixedString("SNBaka.GroundWindowAggressor"), static_cast<RE::TESForm*>(nullptr));
			}
			if (g_cum && g_service) {
				VmCall("DeDService", "GetStateBool", Into(id, [](ActorFacts& x, const Answer& r) { x.cum = r.truthy; }), static_cast<RE::Actor*>(a),
					RE::BSFixedString("cum.present"), false);
				VmCall("StorageUtil", "StringListToArray", Into(id, [](ActorFacts& x, const Answer& r) { x.cumPlaces = r.lines; }), static_cast<RE::TESForm*>(a),
					RE::BSFixedString("DeD_Cum_Locations"));
			}
			if (g_fhu && g_fhuMax > 0.0f) {
				const auto getFill = [&](const char* key, float ActorFacts::*field) {
					VmCall("StorageUtil", "GetFloatValue", Into(id, [field](ActorFacts& x, const Answer& r) { x.*field = r.real / g_fhuMax; }),
						static_cast<RE::TESForm*>(a), RE::BSFixedString(key), 0.0f);
				};
				getFill("sr.inflater.cum.vaginal", &ActorFacts::inflV);
				getFill("sr.inflater.cum.anal", &ActorFacts::inflA);
				getFill("sr.inflater.cum.oral", &ActorFacts::inflO);
			}
		}

		void ReadMarks(RE::Actor* a)   // slower (it walks the applied tattoos): once per scene and actor
		{
			if (!g_tats) return;
			const auto id = a->GetFormID();
			VmCall("SNBaka_SlaveTatsModule", "GetDedMarks", Into(id, [](ActorFacts& x, const Answer& r) {
				const auto j = nlohmann::json::parse(r.text, nullptr, false);
				if (j.is_discarded() || !j.is_object() || !j.contains("self") || !j.contains("marks") || !j["marks"].is_array() || j["marks"].empty()) return;
				if (!j["self"].is_boolean() || !j["self"].get<bool>()) return;
				const auto& m = j["marks"][0];
				if (!m.is_object()) return;
				auto text = m.value("description", std::string{});
				if (text.empty()) text = m.value("name", std::string{});
				if (text.size() > 80) text = text.substr(0, text.find_last_of(' ', 77)) + "...";
				const auto area = Low(m.value("area", std::string{}));
				x.mark = area.empty() ? text : text + " (" + area + ")";
			}), static_cast<RE::Actor*>(a));
			VmCall("StorageUtil", "GetStringValue", Into(id, [](ActorFacts& x, const Answer& r) { x.markForced = !r.text.empty(); }), static_cast<RE::TESForm*>(a),
				RE::BSFixedString("SNBaka.ST.LastForced"), RE::BSFixedString(""));
		}

		int FactionArousal(RE::Actor* a) { return g_sla && a->IsInFaction(g_sla) ? std::clamp(a->GetFactionRank(g_sla, a->IsPlayerRef()), 0, 100) : -1; }

		// a_ostim: 1 = in an OStim scene, 0 = not, -1 = as last time
		void Arousal(RE::Actor* a, int a_ostim = -1)
		{
			const auto id = a->GetFormID();
			auto& h = g_heat[id];
			if (a_ostim >= 0) h.ostim = a_ostim == 1;
			if (!h.ostim) h.excite = -1.0f;
			const double t = ProbeNow();
			if (t - h.askedAt >= 1.5) {   // the answers come back on a later frame; the last one stands meanwhile
				h.askedAt = t;
				if ((g_fw == Fw::Osl || g_fw == Fw::Slo) &&
					!VmCall(g_fw == Fw::Osl ? "OSLArousedNative" : "slaInternalModules", g_fw == Fw::Osl ? "GetArousalNoSideEffects" : "GetArousal",
						[id](const Answer& r) {
							if (!r.isReal) return;
							if (auto it = g_heat.find(id); it != g_heat.end()) it->second.fw = std::clamp(r.real, 0.0f, 100.0f);
						},
						static_cast<RE::Actor*>(a))) {
					SKSE::log::warn("{} arousal: {} script not reachable; reading the sla_Arousal faction instead", kTag, FwName());
					g_fw = g_sla ? Fw::Classic : Fw::None;
				}
				if (h.ostim)
					VmCall("OActor", "GetExcitement", [id](const Answer& r) {
						auto it = g_heat.find(id);
						if (!r.isReal || it == g_heat.end() || !it->second.ostim) return;
						if (it->second.excite < 0.0f)
							if (auto* x = Get(id)) SKSE::log::info("{} arousal {}: OStim excitement {:.0f}, {} {:.0f}", kTag, NameOf(x), r.real, FwName(), it->second.fw);
						auto& hh = it->second;
						const float x2 = std::clamp(r.real, 0.0f, 100.0f);
						// S455: OStim resets excitement at orgasm; a fall of 30+ from 50+ is one even when the framework value stays high
						if (hh.excite >= 50.0f && hh.excite - x2 >= 30.0f) {
							hh.floor = std::max({ hh.floor, hh.live, static_cast<int>(std::lround(hh.excite)) });
							g_orgasmAt[id] = ProbeNow();
							if (auto* x = Get(id)) SKSE::log::info("{} arousal {}: OStim excitement {:.0f} -> {:.0f}, orgasm; floor {}", kTag, NameOf(x), hh.excite, x2, hh.floor);
						}
						hh.excite = x2;
					}, static_cast<RE::Actor*>(a));
			}
			h.at = t;
			int base = h.fw >= 0.0f ? static_cast<int>(std::lround(h.fw)) : FactionArousal(a);
			if (base < 0) base = 0;
			// in an OStim scene the moment counts: OStim's excitement, or the desire they came in with if that is higher
			const int now = std::clamp(std::max(base, h.excite >= 0.0f ? static_cast<int>(std::lround(h.excite)) : 0), 0, 100);
			// D-DT55: a sharp drop inside a scene is the orgasm's: the value before it stays the floor until the scene ends
			if (h.seen && h.live - now >= 20) {
				h.floor = std::max(h.floor, h.live);
				g_orgasmAt[a->GetFormID()] = ProbeNow();
				SKSE::log::info("{} arousal {}: {} -> {} in the scene, floor {}", kTag, NameOf(a), h.live, now, h.floor);
			}
			h.live = now;
			const int v = std::max(now, h.floor);
			const int e1 = static_cast<int>(Setting("card.edge1")), e2 = std::max(e1 + 1, static_cast<int>(Setting("card.edge2")));
			if (!h.seen) {
				h.column = v >= e2 ? 2 : v >= e1 ? 1 : 0;
			} else {   // D-DT8: a column moves only 3 points past its edge
				while (h.column < 2 && v >= (h.column == 0 ? e1 : e2) + 3) ++h.column;
				while (h.column > 0 && v < (h.column == 1 ? e1 : e2) - 3) --h.column;
			}
			h.seen = true;
		}
	}

	bool SceneInfo::Has(std::uint32_t a_actor) const { return std::find(actors.begin(), actors.end(), a_actor) != actors.end(); }

	bool SceneInfo::Tag(std::initializer_list<const char*> a_tags) const
	{
		return std::any_of(a_tags.begin(), a_tags.end(), [&](const char* t) { return tags.contains(t); });
	}

	bool SceneInfo::Act(std::uint32_t a_actor, std::initializer_list<const char*> a_types) const
	{
		for (const auto& x : acts) {
			if (a_actor && actors.size() > 2 && x.actor != a_actor && x.target != a_actor) continue;   // two people: both are in it
			for (const char* t : a_types)
				if (x.type == t) return true;
		}
		return false;
	}

	const std::vector<SceneInfo>& Scenes() { return g_scenes; }

	void FactsRead(RE::Actor* a_actor)
	{
		if (a_actor) ReadFacts(a_actor);
	}

	std::string DeDStateWhy(std::uint32_t a_actor)   // S517
	{
		if (!g_downed) return {};
		const auto ph = g_downed->GetPhase(a_actor);
		if (ph == DeDDowned::Phase::Downed) return "downed (DeD Defeat)";
		if (ph == DeDDowned::Phase::Recovering) return "getting up after a down (DeD Defeat)";
		if (g_downed->IsRestrained(a_actor)) return "tied up (DeD Defeat)";
		char buf[32]{};
		g_downed->GetEncounterRole(a_actor, buf, sizeof(buf));
		if (buf[0]) return std::format("in a defeat ({})", buf);
		return {};
	}

	std::string DeDDefeatWhy(std::uint32_t a_actor)   // S517
	{
		if (!g_downed) return {};
		char buf[32]{};
		g_downed->GetEncounterRole(a_actor, buf, sizeof(buf));
		if (buf[0]) return std::format("in a defeat ({})", buf);
		if (g_downed->GetPhase(a_actor) == DeDDowned::Phase::None) return {};
		g_downed->GetDownKind(a_actor, buf, sizeof(buf));
		const std::string_view k(buf);
		return k == "party" || k == "enemy" ? std::string("beaten in a fight (DeD Defeat)") : std::string();
	}

	// S544: one answer for every module (SexLab's own setting for a character, the futa row, the game's sex): 0 a man, 1 a
	// woman, 2 either. For who with whom only; bodies and pronouns stay with IsFemale.
	int PersonSex(RE::Actor* a)
	{
		const int s = a && g_downed ? g_downed->PersonSex(a->GetFormID()) : -1;
		return s >= 0 ? s : IsFemale(a) ? 1 : 0;
	}

	int SmallTalk(RE::Actor* a, const char* a_why, bool a_act)   // S547: DeDService's one rule for every module
	{
		return a && g_downed ? g_downed->FreeFromSmallTalk(a->GetFormID(), a_why, a_act) : 2;
	}

	bool DeDDownedNow(std::uint32_t a_actor) { return g_downed && g_downed->GetPhase(a_actor) == DeDDowned::Phase::Downed; }   // S534

	const ActorFacts& FactsOf(std::uint32_t a_actor)
	{
		static const ActorFacts none;
		auto it = g_facts.find(a_actor);
		return it != g_facts.end() ? it->second : none;
	}

	double OrgasmAt(std::uint32_t a_actor)
	{
		auto it = g_orgasmAt.find(a_actor);
		return it != g_orgasmAt.end() ? it->second : 0.0;
	}

	int ArousalColumn(std::uint32_t a_actor, int& a_value)
	{
		auto it = g_heat.find(a_actor);
		if (it == g_heat.end() || ProbeNow() - it->second.at >= 2.0) {   // S455: onlookers were read once and never again
			auto* a = Get(a_actor);
			if (!a) { a_value = 0; return 0; }
			Arousal(a);
			it = g_heat.find(a_actor);
			if (it == g_heat.end()) { a_value = 0; return 0; }
		}
		a_value = std::max(it->second.live, it->second.floor);
		return it->second.column;
	}

	void SceneOnLoad()
	{
		g_scenes.clear();
		g_members.clear();
		g_facts.clear();
		g_factsAt.clear();
		g_sceneAt.clear();
		g_heat.clear();
		CardsClear();
		auto* data = RE::TESDataHandler::GetSingleton();
		g_sl = RE::TESForm::LookupByEditorID<RE::TESFaction>("SexLabAnimatingFaction");
		if (!g_sl && data) g_sl = data->LookupForm<RE::TESFaction>(0x00E50F, "SexLab.esm");
		g_sla = data ? data->LookupForm<RE::TESFaction>(0x3FC36, "SexLabAroused.esm") : nullptr;
		{
			const bool osl = ::GetModuleHandleW(L"OSLAroused.dll") != nullptr;
			const bool slo = ::GetModuleHandleW(L"SexlabArousedNG.dll") != nullptr;
			g_fw = osl ? Fw::Osl : slo ? Fw::Slo : g_sla ? Fw::Classic : Fw::None;
			if (osl && slo) SKSE::log::warn("{} arousal: OSL Aroused and SLO Aroused NG are both loaded; reading OSL Aroused (install only one)", kTag);
			if (g_fw == Fw::None) SKSE::log::warn("{} arousal: no arousal framework found (DeD needs OSL Aroused or SLO Aroused NG); every card says barely aroused", kTag);
			else SKSE::log::info("{} arousal source: {}{}", kTag, FwName(),
				g_fw == Fw::Osl ? " (OSLArousedNative.GetArousalNoSideEffects)" : g_fw == Fw::Slo ? " (slaInternalModules.GetArousal)" : " (sla_Arousal faction rank)");
		}
		g_slQuest = data ? data->LookupForm<RE::TESQuest>(0xD62, "SexLab.esm") : nullptr;
		g_pplus = false;
		g_ostimNet = HasPlugin("TT_OStimNet.esp");
		g_typeFn = 0;   // S534: asked again once per load
		g_downed = DeDDowned::RequestApi1();
		const auto* ui = DeDUI::RequestApi2();
		const auto has = [&](const char* m) { return ui && ui->IsModuleInstalled && ui->IsModuleInstalled(m); };
		g_service = ::GetModuleHandleW(L"DeDService.dll") != nullptr;
		g_baka = has("baka");
		g_cum = has("cum");
		g_tats = has("slavetats") && HasPlugin("SlaveTats.esp");
		g_fhu = has("fhu") && HasPlugin("sr_FillHerUp.esp");
		g_fhuMax = 0.0f;
		if (g_slQuest)
			VmCallForm(g_slQuest, "SexLabFramework", "GetVersion", [](const Answer& r) {
				g_pplus = r.number >= 20000;
				SKSE::log::info("{} SexLab version {} ({})", kTag, r.number, g_pplus ? "P+" : "classic");
			});
		if (g_fhu)
			VmCall("SNBaka_FHUInflationModule", "_FHUMaxInflation", [](const Answer& r) {
				g_fhuMax = r.real;
				SKSE::log::info("{} FHU maximum {}", kTag, r.real);
			});
		SKSE::log::info("{} card sources: SexLab={} OStimNet={} arousal='{}' downed={} baka={} cum={} fhu={} tattoos={}", kTag, g_slQuest != nullptr,
			g_ostimNet, FwName(), g_downed != nullptr, g_baka, g_cum, g_fhu, g_tats);
	}

	void SceneTick(const std::vector<RE::Actor*>& a_inScene, const std::vector<RE::Actor*>& a_loaded, double a_now)
	{
		// R0: a child in any running scene = no cards at all. Checked before the thread ids, which arrive one by one.
		static bool childSeen = false;
		const bool child = std::any_of(a_inScene.begin(), a_inScene.end(), [](RE::Actor* a) { return a->IsChild(); });
		if (child && !childSeen) SKSE::log::warn("{} cards off: a child is in a running scene", kTag);
		childSeen = child;
		if (a_inScene.empty() || child) {
			DynTick({}, a_now, child);   // S480 (DT-4): the scenes that ended write their tags
			if (!g_members.empty()) {
				g_members.clear();
				g_scenes.clear();
				g_facts.clear();
				g_factsAt.clear();
				g_sceneAt.clear();
				g_heat.clear();
				CardsClear();
				SKSE::log::info("{} cards off: no scene", kTag);
			}
			return;
		}
		// who is in which scene
		std::set<std::uint32_t> ids;
		for (auto* a : a_inScene) ids.insert(a->GetFormID());
		std::erase_if(g_members, [&](const auto& m) { return !ids.contains(m.first); });
		std::erase_if(g_facts, [&](const auto& m) { return !ids.contains(m.first); });
		std::erase_if(g_factsAt, [&](const auto& m) { return !ids.contains(m.first); });
		for (auto* a : a_inScene) {
			const auto id = a->GetFormID();
			auto [it, fresh] = g_members.try_emplace(id);
			auto& m = it->second;
			if (fresh) {
				g_heat.erase(id);   // a new scene: no floor from the last one
				g_orgasmAt.erase(id);
				g_facts.try_emplace(id);
				ReadMarks(a);
			}
			m.sexlab = g_sl && a->IsInFaction(g_sl);
			if (a_now - m.asked >= (m.tid < 0 ? 1.0 : 5.0)) {
				m.asked = a_now;
				const auto put = [id](const Answer& r) {
					if (auto mm = g_members.find(id); mm != g_members.end()) mm->second.tid = r.number;
				};
				if (!m.sexlab) VmCall("OActor", "GetThreadID", put, static_cast<RE::Actor*>(a));
				else if (g_slQuest) VmCallForm(g_slQuest, "SexLabFramework", "FindActorController", put, static_cast<RE::Actor*>(a));
			}
			Arousal(a, !m.sexlab && m.tid >= 0 ? 1 : 0);
			if (!g_factsAt.contains(id) || a_now - g_factsAt[id] >= 10.0) {
				g_factsAt[id] = a_now;
				ReadFacts(a);
			}
		}
		// the scenes (an unknown thread id waits for the next tick)
		for (auto& s : g_scenes) s.actors.clear();
		for (const auto& [id, m] : g_members) {
			if (m.tid < 0) continue;
			auto* s = Find(m.sexlab, m.tid);
			if (!s) {
				SceneInfo n;
				n.sexlab = m.sexlab;
				n.tid = m.tid;
				n.start = a_now;
				g_scenes.push_back(std::move(n));
				s = &g_scenes.back();
			}
			s->actors.push_back(id);
		}
		std::erase_if(g_scenes, [](const SceneInfo& s) { return s.actors.empty(); });
		for (auto& s : g_scenes) {
			std::erase_if(s.victims, [&](std::uint32_t v) { return !s.Has(v); });
			std::erase_if(s.subs, [&](std::uint32_t v) { return !s.Has(v); });
			if (!s.sexlab) {   // S534: the thread's type. No answer within 3 s = sexual, as before 2.11
				if (!s.typeKnown && (!g_ostimNet || g_typeFn < 0 || a_now - s.start >= 3.0)) s.typeKnown = true;
				const bool soft = s.type == "care" || s.type == "dance";
				s.sex = s.typeKnown && !soft;
				const std::string shown = s.type.empty() ? std::string("none") : s.type;
				if (s.typeKnown && s.typeLogged != shown) {
					if (s.sex && (s.typeLogged == "care" || s.typeLogged == "dance")) s.start = a_now;   // the sex begins here, not with the hug
					SKSE::log::info("{} scene OStim {}: type '{}', cards {} -- S534", kTag, s.tid, shown, soft ? "off" : "on");
					s.typeLogged = shown;
				}
			}
			// DeD started this OStim scene with a victim and OStimNet does not say otherwise. S534: the stored number can be an
			// old scene's (OStim uses its numbers again), so with OStimNet only after its first answer and only when that is
			// "aggressive" or empty. Without OStimNet as before
			s.dedRecord = s.sexlab || !g_ostimNet || (s.intentKnown && (s.intent.empty() || s.intent == "aggressive"));
			if (!s.sexlab && s.sex && s.dedRecord) {
				for (const auto id : s.actors) {
					const auto& f = FactsOf(id);
					if (f.dedBackend != 2 || f.dedTid != s.tid) continue;
					s.victims.insert(id);
					if (!s.recordLogged) {
						s.recordLogged = true;
						SKSE::log::info("{} scene OStim {}: victim {} from DeD's record (intent '{}') -- S534", kTag, s.tid, NameOf(id), s.intent);
					}
				}
			}
			const std::string key = std::format("{}{}", s.sexlab ? "s" : "o", s.tid);
			if (!g_sceneAt.contains(key) || a_now - g_sceneAt[key] >= 4.0) {
				g_sceneAt[key] = a_now;
				if (s.sexlab) ReadSexLab(s);
				else ReadOStim(s);
			}
		}
		std::erase_if(g_sceneAt, [&](const auto& k) {
			return std::none_of(g_scenes.begin(), g_scenes.end(), [&](const SceneInfo& s) { return std::format("{}{}", s.sexlab ? "s" : "o", s.tid) == k.first; });
		});
		DynTick(g_scenes, a_now, false);   // S480 (DT-4)
		if (a_now - g_cardsAt >= 2.0) {
			g_cardsAt = a_now;
			CardsRebuild(a_loaded, a_now);
		}
	}
}
