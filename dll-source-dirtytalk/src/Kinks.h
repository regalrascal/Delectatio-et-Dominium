// DeD Dirty Talk - kinks (spec section 5, leg DT-2): the set, the per-actor store, the SeverActions Bio Blocks link
// and the random roll. Children never have kinks (R0). ASCII only.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace DT
{
	struct KinkDef
	{
		const char* key;      // DeD's short key (cosave, panel, settings "kw.<key>")
		const char* saKey;    // the SeverActions Bio Blocks key it syncs with
		const char* name;     // draft label (register Entry 92)
		const char* desc;     // draft card / bio text, "<name> ..."
		float       weight;   // default random chance weight (0 = never)
		bool        scene;    // changes a scene element or an approach (listed first)
		bool        dedBlock; // DeD defines the SeverActions block (D-DT14)
		bool        custom = false;   // S482 (DT-3b): a player-made kink, key "custom:<id>"
		bool        gone = false;     // S482: deleted this session (characters lose it at the next game start)
		int         group = 0;        // S494k: 0 a kink, 1 a Sexual Behavior trait (SeverActions' tab), 2 an orientation
	};

	// S494k (the user): orientation is not a kink. 0 straight (the default), 1 gay / lesbian, 2 bisexual, 3 asexual
	enum Orientation : int { kStraight = 0, kGay = 1, kBi = 2, kAsexual = 3 };
	int         OrientationOf(std::uint32_t a_actor, const char** a_from = nullptr);   // any thread; a_from = "you" / "SeverActions" / "random" / "SexLab" / "default"
	const char* OrientationName(std::uint32_t a_actor, int a_o);                     // "Straight", "Gay" / "Lesbian", ...
	void        OrientationAskSexLab(RE::Actor* a_actor);                              // game thread: SexLab P+'s sexuality, cached
	bool        OrientationSet(RE::Actor* a_actor, int a_o);                           // the panel
	std::string NatureText(std::uint32_t a_actor, bool a_card);                        // the backdrop: orientation and Sexual Behavior traits

	int            KinkCount();
	const KinkDef& KinkAt(int a_kink);
	int            KinkFromKey(std::string_view a_key);     // -1 = unknown
	int            KinkFromSaKey(std::string_view a_key);   // -1 = not a kink
	// S482 (DT-3b): custom kinks follow the built-in set; their strings are never freed (other threads read them)
	int  KinksAddCustom(const std::string& a_id, const std::string& a_name, const std::string& a_desc);   // -1 = full
	void KinksUpdateCustom(int a_kink, const std::string& a_name, const std::string& a_desc);
	void KinksGoneCustom(int a_kink);

	enum class KinkSource : std::uint8_t { Manual = 0, SeverActions = 1, Random = 2, Count };

	struct KinkEntry
	{
		int        kink = -1;
		KinkSource source = KinkSource::Manual;
		bool       inSa = false;   // known to be applied in SeverActions
		float      day = 0.0f;
	};

	struct KinkRecord
	{
		std::uint32_t          actor = 0;
		bool                   rolled = false;   // the random roll happened (never again, D-DT40)
		std::vector<KinkEntry> kinks;
	};

	// Thread-safe (the decorator reads it from SkyrimNet's threads).
	namespace KinkStore
	{
		std::vector<KinkEntry>  Of(std::uint32_t a_actor);
		bool                    Add(std::uint32_t a_actor, int a_kink, KinkSource a_source, bool a_inSa);   // false = already there
		bool                    Remove(std::uint32_t a_actor, int a_kink);
		void                    SetInSa(std::uint32_t a_actor, int a_kink, bool a_inSa);
		int                     DropSaEverywhere(int a_kink);   // the block was deleted in SeverActions
		void                    ForgetSa();                     // SeverActions is gone: keep the kinks, drop the marks
		bool                    Rolled(std::uint32_t a_actor);
		void                    SetRolled(std::uint32_t a_actor);
		void                    Forget(std::uint32_t a_actor);
		std::vector<KinkRecord> All();
		void                    Load(std::vector<KinkRecord> a_records);
		void                    Clear();
	}

	// ---- actions (game thread) ----
	void KinksInit();                               // kDataLoaded: mod event sink, the bio decorator
	void KinksOnLoad();                             // each load: find SeverActions, define DeD's blocks, read the player
	bool SaReady();                                 // SeverActions' Bio Blocks API v4+ answered
	void KinksRead(std::uint32_t a_actor, const char* a_why);        // re-read SeverActions (no-op without it)
	void KinksReadOnce(std::uint32_t a_actor, const char* a_why);    // the same, once per load
	bool KinkAssign(RE::Actor* a_actor, int a_kink);                 // player's choice in the panel
	bool KinkUnassign(RE::Actor* a_actor, int a_kink);               // false = only SeverActions can remove it (write off)
	void KinksOnTalk(std::uint32_t a_from, std::uint32_t a_to);      // any thread: the player and an NPC talked (5.6)
}
