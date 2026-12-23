// DeD Dirty Talk - what is going on in the running scenes (spec 4.2, 4.7; leg DT-3). Game thread only. ASCII only.
#pragma once

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace DT
{
	// The states of the other DeD modules and of worn devices, per participant (4.7 C). Absent module = default values.
	struct ActorFacts
	{
		bool                     cum = false;
		std::vector<std::string> cumPlaces;
		float                    inflV = 0, inflA = 0, inflO = 0;   // share of FHU's maximum, 0..1+
		bool                     tied = false, onGround = false, tears = false;
		std::uint32_t            groundAggressor = 0;
		int                      spank = 0;
		int                      dedTid = -1, dedBackend = 0;       // the scene DeD started with this victim (1 SexLab, 2 OStim)
		std::string              mark;                              // a visible tattoo, in its own words
		bool                     markForced = false;
		// native reads
		bool          downed = false, realDefeat = false, restrained = false;
		std::uint32_t beatenBy = 0;
		std::string   role;                                         // party defeat roster: victor / party / third
		bool          bonds = false, plug = false, chastity = false, blind = false;
	};

	struct SceneAct { std::string type; std::uint32_t actor = 0, target = 0; };

	struct SceneInfo
	{
		bool                       sexlab = false;
		int                        tid = -1;
		double                     start = 0.0;
		std::vector<std::uint32_t> actors;
		std::string                sceneId;      // OStim scene / SexLab stage last read
		std::string                intent;       // OStimNet: romantic, lustful, dom, aggressive, ...
		std::set<std::string>      tags;         // lower case
		std::vector<SceneAct>      acts;         // OStim only
		std::vector<std::uint32_t> positions;    // OStim: position -> actor
		std::set<std::uint32_t>    victims, subs;
		bool                       nonConsent = false;
		// S534: OStimNet 2.11's thread type ("sexual", "care", "dance", "" = none). A hug or a dance stays in Scenes() (its
		// people are busy), but has no cards, no turns, no tags and no MARAS
		std::string                type;
		bool                       typeKnown = false;    // the type was read, or there is nothing to ask
		bool                       sex = true;           // false = care / dance, or the type is not known yet
		std::string                typeLogged;
		bool                       intentKnown = false;  // OStimNet answered the intent once
		bool                       dedRecord = true;     // DeD's stored scene number (SNBaka.SceneTid) may name the victim here
		bool                       recordLogged = false;
		int                        stageHint = -1;   // S494k: SexLab P+ stage: 0 the first, 1 a middle one, 2 a climax or the last (-1 = unknown)

		bool Has(std::uint32_t a_actor) const;
		bool Tag(std::initializer_list<const char*> a_tags) const;
		// an OStim act of this type with the actor in it (0 = anyone)
		bool Act(std::uint32_t a_actor, std::initializer_list<const char*> a_types) const;
	};

	void SceneOnLoad();
	void FactsRead(RE::Actor* a_actor);   // S484 (DT-6a): read one actor's DeD states now (answers arrive later)
	// Dynamic.cpp (DT-4, S480): the running scenes each tick; a_drop = a child is in a scene (R0: nothing is written)
	void DynTick(const std::vector<SceneInfo>& a_scenes, double a_now, bool a_drop);
	void DynForcedApproach(std::uint32_t a_from, std::uint32_t a_to, double a_now);   // S494m (D-DT151): its scene never counts for lovers
	// Maras.cpp (S494m, leg DT-M0): the MARAS probe, log only
	void MarasInit();
	void MarasTick(double a_now);
	void MarasOnCardServed(std::uint32_t a_actor);   // any thread
	// S494m (DT-M1, spec 6.10): the MARAS bridge
	void MarasOnLoad();
	bool MarasPresent();   // TT_MARAS.esp loaded
	bool MarasOn();        // present and "Read MARAS relationships" on
	struct MarasTie { std::uint32_t other = 0; std::string status; bool open = false; };
	std::vector<MarasTie> MarasTiesOf(std::uint32_t a_actor);   // any thread; partners and exes from the cache (a stale one is read again)
	bool MarasHasPair(std::uint32_t a_one, std::uint32_t a_two);   // any thread: MARAS has a record for the pair
	bool MarasRead(std::uint32_t a_actor);   // S540: MARAS's records of this actor have arrived (or MARAS is not read)
	int  MarasCheating(std::uint32_t a_one, std::uint32_t a_two);  // MARAS's IsRelationshipCheating, cached: -1 unknown
	bool MarasPartnerIn(std::uint32_t a_watcher, const std::vector<std::uint32_t>& a_actors);   // a closed MARAS partner is among them
	struct MarasCatchInfo { std::uint64_t seq = 0; double at = 0.0; bool open = false; std::uint32_t cheater = 0, partner = 0, victim = 0; };
	MarasCatchInfo MarasLastCatch();
	void MarasNoteBetrayed(const std::string& a_scene, std::uint32_t a_watcher, std::uint32_t a_cheater, const std::vector<std::uint32_t>& a_with, int a_col);
	std::string MarasCardNote(std::uint32_t a_actor);   // D-DT153: "allow it and watch" on the card, "" = none
	std::string CommitStanding(RE::Actor* a_who, RE::Actor* a_other);   // D-DT150: committed elsewhere, for the approach
	void SceneTick(const std::vector<RE::Actor*>& a_inScene, const std::vector<RE::Actor*>& a_loaded, double a_now);
	const std::vector<SceneInfo>& Scenes();
	const ActorFacts& FactsOf(std::uint32_t a_actor);
	// S517: DeD Defeat's state, read live (not the cached facts). "" = nothing in the way.
	// DeDStateWhy: downed / getting up / tied / on a defeat roster (keeps new approaches off them).
	// DeDDefeatWhy: only a real defeat - a fight's down (party / enemy) or a defeat roster; a Baka down (an approach's
	// own won struggle) does not count, so a running approach is stopped by a defeat but not by its own struggle.
	std::string DeDStateWhy(std::uint32_t a_actor);
	std::string DeDDefeatWhy(std::uint32_t a_actor);
	int  PersonSex(RE::Actor* a);   // S544: 0 a man, 1 a woman, 2 either - for who with whom, not for bodies or pronouns
	int  SmallTalk(RE::Actor* a, const char* a_why, bool a_act);   // S547: 0 no scene, 1 small talk (stopped when a_act), 2 another scene
	bool DeDDownedNow(std::uint32_t a_actor);   // S534: on the ground now (phase Downed)

	// Arousal column (D-DT8 edges, D-DT55 orgasm floor): 0 low, 1 slightly, 2 fully. a_value = the number used.
	double OrgasmAt(std::uint32_t a_actor);   // ProbeNow() of the actor's last orgasm in the running scene, 0 = none
	int ArousalColumn(std::uint32_t a_actor, int& a_value);

	// Card.cpp
	void CardInit();        // the decorator, the player's edited texts
	void CardsRebuild(const std::vector<RE::Actor*>& a_loaded, double a_now);
	void CardsClear();
	std::string CardOf(std::uint32_t a_actor);   // the prompt text as the LLM gets it, "" = none
	void CardKeep(std::uint32_t a_actor, double a_until);
	void CardSetNext(std::uint32_t a_actor);   // S452: the "should be the next to speak" note goes to this actor (0 = nobody)
	// S452: the panel's sample card: a_me having sex with a_other, or (a_watching) a_me watching a_other with the player
	std::string CardSample(RE::Actor* a_me, RE::Actor* a_other, bool a_watching);   // keep this card after its scene ended (the closing turn)

	// who may get a Dirty Talk turn (DT-5): everyone with a card, built with the cards (game thread)
	struct Seat
	{
		std::uint32_t id = 0;
		std::string   scene;          // "s<tid>" SexLab, "o<tid>" OStim
		bool          onlooker = false, player = false, sexlab = false;
		int           rank = 0;       // priority onlooker: 3 cuckolded, 2 enemy, 1 family (7.3)
		std::uint32_t target = 0;     // whom a turn addresses
		std::string   cue;            // S494m (D-DT152): an onlooker who sees their partner forced / forcing: the event turn's cue
	};
	std::vector<Seat> Seats();
	std::string CardDrawCheck();   // S490: the self-test of the element draw ("ok: ..." or "WRONG: ...")
	void CardOnSpoke(std::uint32_t a_actor);   // S488 (D-DT94): a line from this actor moves their element draw on

	// Turns.cpp (DT-5)
	void TurnsInit();
	void TurnsOnLoad();
	void TurnsTick(double a_now);
	bool TurnsAudioBusy(double a_now);              // S494: a line is being written or played now
	bool TurnsBusyFor(double a_now, std::uint32_t a_one, std::uint32_t a_two, std::string& a_who);   // S494j: by speaker (+ the narrator)
	int  TurnsLinesStartedFor(std::uint32_t a_one, std::uint32_t a_two);                              // S494j: their lines started so far
	bool TurnsNarrate(const std::string& a_cue);    // S494: one narrator line (false = no narrator)
	std::string ScenePhaseLine(const std::string& a_scene);   // S478: the card's phase line, "" = none (setting off / no scene)
	void TurnsOnSpeech(const std::string& a_type, std::uint32_t a_from, std::uint32_t a_to, const std::string& a_data);   // any thread

	// the Reactions tab (4.6): groups of editable cells
	struct CueGroup { std::string key, name; int cells = 6; };
	std::vector<CueGroup> CueGroups();
	std::string CueLabel(const CueGroup& a_group, int a_cell);
	std::string CueText(const std::string& a_group, int a_cell);      // edit > default
	bool        CueEdited(const std::string& a_group, int a_cell);
	std::string CueSet(const std::string& a_group, int a_cell, std::string a_text);   // "" = default; returns a notice
	void        CueReset(const std::string& a_group);

	// Every element for the settings page: key, name, default weight 0..100
	struct ElementInfo { const char* key; const char* name; int weight; };
	std::vector<ElementInfo> ElementList();
}
