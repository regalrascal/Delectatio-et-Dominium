// DeD Dirty Talk - the module's section of the combined DeD panel (DeDUI Api2; spec 4.5 / 6.8). DT-1: the
// Relationships tab (list, add = person then tag, remove with its counterpart) and the Settings page. DT-2: the Kinks
// tab (a tile toggles a kink). DT-3: the Cue card tab (the prompt text) and the Reactions tab (4.6).
// Every label here is draft text (register Entry 92).
// Children: the section refuses a child and never offers one (R0). ASCII only.
#include "PCH.h"
#include "Checks.h"
#include "Approach.h"
#include "Custom.h"
#include "Kinks.h"
#include "Module.h"
#include "Scene.h"

#include <nlohmann/json.hpp>

#include "DeDUI_API.h"

namespace DT
{
	namespace
	{
		using json = nlohmann::json;
		constexpr auto kModule = "dirtytalk";
		const DeDUI::Api2* g_ui = nullptr;

		enum class Step { List, Who, Role, ConfirmRemove, EditTag, GameTie, HiddenList };   // EditTag: S479 (6.9), the tag's bio line; GameTie, HiddenList: S575
		struct Flow
		{
			Step              step = Step::List;
			std::uint32_t     holder = 0;
			std::uint32_t     other = 0;   // the picked person (Role step) / the tie's other (ConfirmRemove)
			Role              role = Role::Friend;
			std::uint32_t     otherBase = 0;   // S575: the picked game tie (GameTie step)
			std::string       tieName;         // S575: its other's name and its label
			std::string       tieLabel;
			std::vector<Tie>  ties;        // the list as last shown (tie:<n> ids index it)
			std::vector<std::uint32_t> people;
			std::string       status;      // one-line result shown under the name
			int               cat = -1;    // S482: the open type group in a long list, -1 = the groups
		} g_flow;
		constexpr std::size_t kGroupAbove = 8;   // S482 (the user): a longer list shows its types as groups
		std::string g_tab = "rels";       // card | kinks | rels | cues | custom | appr (S486)
		std::string g_apprStatus;         // S486: the Approach tab's last answer
		std::string g_cust;               // S482 (DT-3b) Custom tab: "" list, new:kink|new:el, k:<id>, e:<id>, e:<id>|c<n>, e:<id>|link, del:k:<id>|del:e:<id>
		std::string g_cue;                // Reactions: the open group, "" = the list
		std::string g_kink;               // Kinks (S441): "" = the character's own, "add" = the rest, "remove:<key>" = confirm
		std::uint32_t g_sampleWith = 0;   // Cue card (S452): the sample card's other person, 0 = the default
		bool          g_sampleWatch = false;
		bool        g_open = false;       // our main section is on screen (PanelRefresh)

		std::string Hex(std::uint32_t a_id) { return std::format("{:08X}", a_id); }

		RE::Actor* Holder(std::uint32_t a_target)
		{
			if (a_target) {
				if (auto* a = RE::TESForm::LookupByID<RE::Actor>(a_target)) return a;
			}
			return RE::PlayerCharacter::GetSingleton();
		}

		json Tabs(std::size_t a_rels)
		{
			std::size_t kinks = 0, traits = 0;   // S494k: kinks, and the Sexual Behavior traits (orientation apart)
			for (const auto& e : KinkStore::Of(g_flow.holder)) {
				if (KinkAt(e.kink).group == 0) ++kinks;
				else if (KinkAt(e.kink).group == 1) ++traits;
			}
			return json::array({ { { "id", "card" }, { "label", "Cue card" } }, { { "id", "kinks" }, { "label", "Kinks" }, { "count", kinks } },
				{ { "id", "behav" }, { "label", "Sexual behavior" }, { "count", traits } },
				{ { "id", "rels" }, { "label", "Relationships" }, { "count", a_rels } }, { { "id", "cues" }, { "label", "Reactions" } },
				{ { "id", "custom" }, { "label", "Custom" } }, { { "id", "appr" }, { "label", "Approach" } } });
		}

		std::size_t ShownTies(RE::Actor* a_holder)
		{
			const auto ties = TiesOf(a_holder);
			return static_cast<std::size_t>(std::count_if(ties.begin(), ties.end(), [](const Tie& t) { return !t.hidden; }));
		}

		json Base(RE::Actor* a_holder, const char* a_layout)
		{
			json out{ { "module", kModule }, { "section", "main" }, { "tab", g_tab }, { "layout", a_layout },
				{ "header", { { "eyebrow", "Dirty Talk" }, { "name", NameOf(a_holder) } } }, { "items", json::array() } };
			return out;
		}

		// S486 (D-DT96 / D-DT98): approaches the user orders from the panel; no cooldowns, no decision gate
		json ApprJson(RE::Actor* a_holder)
		{
			json out = Base(a_holder, "list");
			out["tabs"] = Tabs(ShownTies(a_holder));
			if (a_holder->IsChild()) {   // R0
				out["notice"] = { { "title", "Not for children" }, { "text", "Dirty Talk never applies to a child." } };
				return out;
			}
			if (a_holder->IsPlayerRef()) {
				out["notice"] = { { "title", "Pick someone" }, { "text", "Open Dirty Talk on someone else to approach them, or to have them approach you." } };
				return out;
			}
			auto& items = out["items"];
			// S490 (the user): picking closes the panel; the approach (and its popups) waits until it is closed
			items.push_back({ { "id", "appr:me" }, { "label", "Have them approach me now" } });
			items.push_back({ { "id", "appr:them" }, { "label", "Approach them myself" } });
			items.push_back({ { "id", "appr:reset" }, { "label", "Reset all approaches" }, { "stay", true } });   // S494h (the user; draft)
			// S490: the self-test. S498c (the user: "The approach self test option needs to be removed too. It's not supposed
			// to be user facing."): no button or result rows on the Approach tab; SelfTest.cpp stays for a later dev route.
			static bool s498c = false;
			if (!s498c) { s498c = true; SKSE::log::info("Approach tab: no self-test button (S498c)"); }
			out["header"]["status"] = !g_apprStatus.empty() ? g_apprStatus : std::string("The approach starts once this panel is closed.");
			return out;
		}

		std::string TieLabel(const Tie& t) { return std::format("{} of {}{}", t.label.empty() ? std::string(RoleName(t.role)) : t.label, t.otherName, t.open ? " (open)" : ""); }   // S494m: MARAS's word

		const char* SourceBadge(Source s)
		{
			switch (s) {
			case Source::Manual: return "Manual";
			case Source::Auto: return "Auto";
			case Source::Game: return "Game";
			case Source::Maras: return "MARAS";   // S494m (D-DT141)
			case Source::Bio: return "Bio";   // S540 (draft text)
			}
			return "";
		}

		json ListJson(RE::Actor* a_holder)
		{
			json out = Base(a_holder, "list");
			if (a_holder->IsChild()) {   // R0
				out["tabs"] = Tabs(0);
				out["notice"] = { { "title", "Not for children" }, { "text", "Dirty Talk never applies to a child." } };
				return out;
			}
			if (!IsRelatable(a_holder)) {   // S481 (the user): only a named animal can have relationships
				out["tabs"] = Tabs(0);
				out["notice"] = { { "title", "No name, no relationships" }, { "text", "Only people and animals with a name of their own, like a named horse, can have relationships." } };
				return out;
			}
			g_flow.ties = TiesOf(a_holder);
			int shown = 0;
			auto& items = out["items"];
			const auto mine = std::count_if(g_flow.ties.begin(), g_flow.ties.end(), [](const Tie& t) { return t.byUser; });   // S575: hidden by the player
			const auto hiddenRow = [&]() {   // draft text
				if (mine) items.push_back({ { "id", "act:hidden" }, { "label", "Hidden by you" }, { "badge", std::to_string(mine) }, { "stay", true } });
			};
			const bool grouped = g_flow.ties.size() - static_cast<std::size_t>(mine) > kGroupAbove;
			if (!grouped) g_flow.cat = -1;
			if (grouped && g_flow.cat < 0) {   // S482: one row per type, with its count
				items.push_back({ { "id", "act:add" }, { "label", "Add a relationship" }, { "stay", true } });
				for (int c = 0; c <= static_cast<int>(Category::Violation); ++c) {
					int n = 0;
					for (const auto& t : g_flow.ties) n += (static_cast<int>(CategoryOf(t.role)) == c && !t.hidden) ? 1 : 0;
					if (n) items.push_back({ { "id", std::format("cat:{}", c) }, { "label", CategoryName(static_cast<Category>(c)) }, { "badge", std::to_string(n) }, { "stay", true } });
					shown += n;
				}
				hiddenRow();
				out["tabs"] = Tabs(static_cast<std::size_t>(shown));
				out["header"]["status"] = g_flow.status.empty() ? std::format("{} relationships, by type.", shown) : g_flow.status;
				return out;
			}
			if (grouped) {
				out["steps"] = json::array({ "Relationships", CategoryName(static_cast<Category>(g_flow.cat)) });
				items.push_back({ { "id", "__back" }, { "label", "All types" }, { "stay", true } });
			} else {
				items.push_back({ { "id", "act:add" }, { "label", "Add a relationship" }, { "stay", true } });
			}
			for (std::size_t i = 0; i < g_flow.ties.size(); ++i) {
				const auto& t = g_flow.ties[i];
				if (t.byUser) continue;   // S575: in its own list
				if (grouped && static_cast<int>(CategoryOf(t.role)) != g_flow.cat) {
					if (!t.hidden) ++shown;
					continue;
				}
				json it{ { "id", std::format("tie:{}", i) }, { "label", TieLabel(t) }, { "badge", SourceBadge(t.source) }, { "stay", true } };
				if (t.hidden) {
					it["state"] = "dim";
					it["reason"] = !t.hiddenNote.empty() ? t.hiddenNote : std::format("Hidden by your {} tag.", t.hiddenBy);   // S494m
				} else {
					++shown;
				}
				items.push_back(std::move(it));
			}
			if (!grouped) hiddenRow();
			out["tabs"] = Tabs(static_cast<std::size_t>(shown));
			out["header"]["status"] = g_flow.status.empty() ?
				std::format("{} relationship{}.", shown, shown == 1 ? "" : "s") : g_flow.status;
			if (g_flow.ties.empty())
				out["notice"] = { { "title", "No relationships yet" }, { "text", "Add one, or meet the people the game already ties to this person." } };
			return out;
		}

		// S575 (draft text): a relationship from the game: a tag of your own over it, or hide it
		json GameTieJson(RE::Actor* a_holder)
		{
			json out = Base(a_holder, "list");
			out["tabs"] = Tabs(ShownTies(a_holder));
			out["steps"] = json::array({ "Relationships", g_flow.tieLabel });
			out["header"]["status"] = !g_flow.status.empty() ? g_flow.status : std::string("This one comes from the game or a mod.");
			out["items"].push_back({ { "id", "act:own" }, { "label", "Set your own tag" }, { "stay", true } });
			out["items"].push_back({ { "id", "act:hide" }, { "label", "Hide this relationship" }, { "stay", true } });
			out["items"].push_back({ { "id", "__back" }, { "label", "Back" }, { "stay", true } });
			return out;
		}

		json HiddenJson(RE::Actor* a_holder)   // S575 (draft text)
		{
			json out = Base(a_holder, "list");
			g_flow.ties = TiesOf(a_holder);
			out["tabs"] = Tabs(ShownTies(a_holder));
			out["steps"] = json::array({ "Relationships", "Hidden by you" });
			out["items"].push_back({ { "id", "__back" }, { "label", "Back" }, { "stay", true } });
			for (std::size_t i = 0; i < g_flow.ties.size(); ++i)
				if (const auto& t = g_flow.ties[i]; t.byUser)
					out["items"].push_back({ { "id", std::format("show:{}", i) }, { "label", TieLabel(t) }, { "badge", "Show" }, { "stay", true } });
			out["header"]["status"] = !g_flow.status.empty() ? g_flow.status : std::string("Pick one to show it again.");
			return out;
		}

		std::vector<std::uint32_t> Candidates(RE::Actor* a_holder)
		{
			std::vector<std::uint32_t> out;
			auto add = [&](RE::Actor* a) {
				if (!a || a == a_holder || a->IsDead() || a->IsChild()) return;   // R0: never offer a child
				if (!IsRelatable(a)) return;   // S481 (the user): no tags with an unnamed animal
				const auto id = a->GetFormID();
				if (std::find(out.begin(), out.end(), id) == out.end()) out.push_back(id);
			};
			auto* pc = RE::PlayerCharacter::GetSingleton();
			add(pc);
			if (auto* pl = RE::ProcessLists::GetSingleton()) {
				for (auto& h : pl->highActorHandles) {
					auto ap = h.get();
					if (ap && pc && ap->Is3DLoaded() && ap->GetPosition().GetDistance(pc->GetPosition()) <= 4096.0f) add(ap.get());
				}
			}
			for (const auto& t : Store::Get().Held(a_holder->GetFormID())) add(RE::TESForm::LookupByID<RE::Actor>(t.target));
			return out;
		}

		json WhoJson(RE::Actor* a_holder)
		{
			json out = Base(a_holder, "plates");
			out["tabs"] = Tabs(0);
			out["steps"] = json::array({ "Relationships", "Who" });
			out["header"]["status"] = "Pick the other person.";
			g_flow.people = Candidates(a_holder);
			auto* pc = RE::PlayerCharacter::GetSingleton();
			for (auto id : g_flow.people) {
				auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
				std::string label = NameOf(id);
				if (a == pc) label += " (you)";
				out["items"].push_back({ { "id", "who:" + Hex(id) }, { "label", label }, { "stay", true } });
			}
			if (g_flow.people.empty()) out["notice"] = { { "title", "Nobody near" }, { "text", "Stand near the other person and open the panel again." } };
			return out;
		}

		json RoleJson(RE::Actor* a_holder)
		{
			json out = Base(a_holder, "plates");
			out["tabs"] = Tabs(0);
			auto* other = RE::TESForm::LookupByID<RE::Actor>(g_flow.other);
			const std::string otherName = NameOf(g_flow.other);
			out["steps"] = json::array({ "Relationships", otherName, "Tag" });
			out["header"]["status"] = std::format("{} is {}'s ...", NameOf(a_holder), otherName);
			const bool creature = !IsHumanoid(a_holder) || !IsHumanoid(other);   // D-DT17: standing / violation only
			for (auto cat : { Category::Family, Category::Romance, Category::Standing, Category::Rank, Category::Violation }) {
				if (creature && cat != Category::Standing && cat != Category::Violation) continue;
				for (int r = 0; r < static_cast<int>(Role::Count); ++r) {
					const auto role = static_cast<Role>(r);
					if (!IsOffered(role) || CategoryOf(role) != cat) continue;
					json it{ { "id", std::string("role:") + RoleKey(role) }, { "label", RoleName(role) }, { "stay", true } };
					if (Store::Get().Has(a_holder->GetFormID(), g_flow.other, role)) {
						it["state"] = "dim";
						it["reason"] = "Already set.";
					}
					out["items"].push_back(std::move(it));
				}
			}
			return out;
		}

		json ConfirmJson(RE::Actor* a_holder)
		{
			json out = Base(a_holder, "list");
			out["tabs"] = Tabs(0);
			const std::string otherName = NameOf(g_flow.other);
			auto* other = RE::TESForm::LookupByID<RE::Actor>(g_flow.other);
			out["steps"] = json::array({ "Relationships", "Remove" });
			const Role back = Counterpart(g_flow.role, IsFemale(other));
			out["header"]["status"] = std::format("Remove {} of {}?", RoleName(g_flow.role), otherName);
			out["items"].push_back({ { "id", "do:remove" }, { "state", "danger" }, { "stay", true },
				{ "label", std::format("Remove {} of {} (and {}'s {} tag)", RoleName(g_flow.role), otherName, otherName, RoleName(back)) } });
			out["items"].push_back({ { "id", "__back" }, { "label", "Keep it" }, { "stay", true } });
			return out;
		}

		// S479 (6.9): one DeD tag: its bio line (a text box prefilled from the role's text), reset, remove
		json EditJson(RE::Actor* a_holder)
		{
			json out = Base(a_holder, "list");
			out["tabs"] = Tabs(0);
			const auto hid = a_holder->GetFormID();
			const std::string otherName = NameOf(g_flow.other);
			out["steps"] = json::array({ "Relationships", std::format("{} of {}", RoleName(g_flow.role), otherName) });
			const bool custom = BioCustom(hid, g_flow.other, g_flow.role);
			out["items"].push_back({ { "id", "biotext" }, { "label", std::string("Bio line") + (custom ? " (edited)" : "") }, { "input", true },
				{ "value", BioRaw(hid, g_flow.other, g_flow.role) }, { "placeholder", "Empty = default" }, { "button", "Save" }, { "stay", true },
				{ "reason", "<holder> and <target> are filled in with the two names." } });
			if (custom) out["items"].push_back({ { "id", "bioreset" }, { "label", "Reset to default" }, { "stay", true } });
			out["items"].push_back({ { "id", "act:remove" }, { "label", "Remove this tag" }, { "state", "danger" }, { "stay", true } });
			out["items"].push_back({ { "id", "__back" }, { "label", "Back" }, { "stay", true } });
			const bool on = Setting("bio.rel") >= 0.5f && Setting("dt.on") >= 0.5f;
			out["header"]["status"] = !g_flow.status.empty() ? g_flow.status :
				on ? std::format("In {}'s bio: {}", NameOf(a_holder), BioLine(hid, g_flow.other, g_flow.role)) : std::string("Relationships in bios are off in the settings.");
			return out;
		}

		// S441 (the user's test): the character's own kinks only, then "Add a kink" opens the rest. A pick of an own kink asks first.
		json KinksJson(RE::Actor* a_holder, int a_group = 0)   // S494k: 0 the kinks, 1 the Sexual behavior tab
		{
			json out = Base(a_holder, "list");
			if (a_holder->IsChild()) {   // R0
				out["tabs"] = Tabs(0);
				out["notice"] = { { "title", "Not for children" }, { "text", "Dirty Talk never applies to a child." } };
				return out;
			}
			out["tabs"] = Tabs(ShownTies(a_holder));
			auto have = KinkStore::Of(a_holder->GetFormID());
			std::erase_if(have, [&](const KinkEntry& e) { return KinkAt(e.kink).group != a_group; });   // S494k
			const bool locked = SaReady() && Setting("kink.write_sa") < 0.5f;
			const char* noun = a_group ? "trait" : "kink";
			const char* tab = a_group ? "Sexual behavior" : "Kinks";
			if (a_group && g_kink == "orient") {   // S494k (the user): the orientation, one of four
				const int o = OrientationOf(a_holder->GetFormID());
				out["steps"] = json::array({ tab, "Orientation" });
				for (int i = 0; i < 4; ++i)
					out["items"].push_back({ { "id", std::format("orient:{}", i) }, { "label", OrientationName(a_holder->GetFormID(), i) }, { "stay", true },
						{ "state", i == o ? "on" : "" } });
				out["items"].push_back({ { "id", "__back" }, { "label", "Back" }, { "stay", true } });
				out["header"]["status"] = "Their orientation: a base for how the rest reads, never the focus.";
				return out;
			}
			const auto owned = [&](int k) { return std::any_of(have.begin(), have.end(), [&](const KinkEntry& e) { return e.kink == k; }); };
			if (g_kink.starts_with("remove:")) {
				const int k = KinkFromKey(std::string_view(g_kink).substr(7));
				if (k >= 0 && owned(k)) {
					out["steps"] = json::array({ tab, "Remove" });
					out["header"]["status"] = std::format("Remove {}?", KinkAt(k).name);
					out["items"].push_back({ { "id", std::string("do:unkink:") + KinkAt(k).key }, { "state", "danger" }, { "stay", true },
						{ "label", std::format("Remove {}", KinkAt(k).name) } });
					out["items"].push_back({ { "id", "__back" }, { "label", "Keep it" }, { "stay", true } });
					return out;
				}
				g_kink.clear();
			}
			if (g_kink == "add") {
				out["steps"] = json::array({ tab, std::format("Add a {}", noun) });
				for (int k = 0; k < KinkCount(); ++k) {
					if (owned(k)) continue;
					const auto& d = KinkAt(k);
					if (d.gone || d.group != a_group) continue;   // S482: deleted this session; S494k: this tab's group
					json it{ { "id", std::string("add:") + d.key }, { "label", d.name }, { "stay", true }, { "reason", *d.desc ? d.desc : "A custom kink." } };
					if (d.custom) it["badge"] = "Custom";
					out["items"].push_back(std::move(it));
				}
				out["items"].push_back({ { "id", "__back" }, { "label", "Back" }, { "stay", true } });
				out["header"]["status"] = std::format("Pick a {} to add.", noun);
				return out;
			}
			if (a_group) {   // S494k: the orientation first
				const char* from = "default";
				const int o = OrientationOf(a_holder->GetFormID(), &from);
				const std::string_view f = from;
				out["items"].push_back({ { "id", "act:orient" }, { "label", std::format("Orientation: {}", OrientationName(a_holder->GetFormID(), o)) }, { "stay", true },
					{ "badge", f == "you" ? "Manual" : f == "SeverActions" ? "SA" : f == "random" ? "Random" : f == "SexLab" ? "SexLab" : "Default" },
					{ "reason", "A base for how the rest reads, never the focus. Pick to change it." } });
			}
			for (const auto& e : have) {
				const auto& d = KinkAt(e.kink);
				// S452 (the user's test: the badge ran over a long name): a short badge, its meaning in the tooltip
				const char* src = e.source == KinkSource::Random ? "Random" : e.source == KinkSource::Manual ? "Manual" : "SA";
				const char* why = e.source == KinkSource::Random ? "Given by DeD's random roll." : e.source == KinkSource::Manual ? "Added by you." :
				                                                    "Came from SeverActions.";
				const bool mirrored = e.inSa && e.source != KinkSource::SeverActions;
				std::string desc = d.desc;
				if (!desc.empty()) desc[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(desc[0])));
				json it{ { "id", std::string("kink:") + d.key }, { "label", d.name }, { "stay", true },
					{ "reason", std::format("{}. {}{}", desc, why, mirrored ? " Also written to their SeverActions bio." : "") },
					{ "badge", mirrored ? std::string(src) + " + SA" : std::string(src) } };
				if (e.inSa && locked) it["reason"] = "Set in SeverActions; remove it there.";
				out["items"].push_back(std::move(it));
			}
			out["items"].push_back({ { "id", "act:addkink" }, { "label", std::format("Add a {}", noun) }, { "stay", true } });
			if (have.empty() && !a_group) out["notice"] = { { "title", "No kinks yet" }, { "text", "Add one, or let SeverActions or the random kinks give some." } };
			out["header"]["status"] = g_flow.status.empty() ? std::format("{} {}{}.", have.size(), noun, have.size() == 1 ? "" : "s") : g_flow.status;
			return out;
		}

		// D-DT32: the card as the LLM receives it.
		json CardJson(RE::Actor* a_holder)
		{
			json out = Base(a_holder, "list");
			out["tabs"] = Tabs(a_holder->IsChild() ? 0 : ShownTies(a_holder));
			if (a_holder->IsChild()) {   // R0
				out["notice"] = { { "title", "Not for children" }, { "text", "Dirty Talk never applies to a child." } };
				return out;
			}
			auto card = CardOf(a_holder->GetFormID());
			bool sample = false;
			if (card.empty()) {   // S452 (the user): a sample card with someone nearby, so the card can be read outside a scene
				auto* pc = RE::PlayerCharacter::GetSingleton();
				std::vector<RE::Actor*> nearby;
				for (const auto id : Candidates(a_holder)) {
					auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
					if (a && a->Is3DLoaded() && IsHumanoid(a) && a->GetPosition().GetDistance(a_holder->GetPosition()) <= 2100.0f) nearby.push_back(a);
				}
				std::sort(nearby.begin(), nearby.end(), [&](RE::Actor* x, RE::Actor* y) {
					return (x == pc) != (y == pc) ? x == pc : x->GetPosition().GetDistance(a_holder->GetPosition()) < y->GetPosition().GetDistance(a_holder->GetPosition());
				});
				if (nearby.size() > 8) nearby.resize(8);
				RE::Actor* with = nullptr;
				for (auto* a : nearby)
					if (a->GetFormID() == g_sampleWith) with = a;
				if (!with && !nearby.empty()) with = nearby.front();
				if (!with) {
					out["notice"] = { { "title", "No cue card now" }, { "text", "A character gets one in a scene, or watching one nearby. Nobody is nearby enough for a sample." } };
					return out;
				}
				const bool canWatch = with != pc && a_holder != pc;
				const bool watch = g_sampleWatch && canWatch;
				card = CardSample(a_holder, with, watch);
				sample = true;
				SKSE::log::info("{} sample card {}: {} {} ({} chars)", kTag, NameOf(a_holder), watch ? "watching" : "with", NameOf(with), card.size());
				out["items"].push_back({ { "id", "sample:in" }, { "label", "In the scene" }, { "stay", true }, { "state", watch ? "" : "on" },
					{ "reason", "The sample has them having sex with the person picked." } });
				if (canWatch)
					out["items"].push_back({ { "id", "sample:watch" }, { "label", "Watching" }, { "stay", true }, { "state", watch ? "on" : "" },
						{ "reason", std::format("The sample has them watching the person picked have sex with {}.", NameOf(pc)) } });
				for (auto* a : nearby)
					out["items"].push_back({ { "id", std::format("sample:{}", a->GetFormID()) }, { "label", NameOf(a) }, { "stay", true },
						{ "state", a == with ? "on" : "" }, { "badge", a == with ? "Sample" : "" } });
				out["header"]["status"] = watch ? std::format("Sample: watching {} with {}.", NameOf(with), NameOf(pc)) :
				                                  std::format("Sample: with {}. No scene now.", NameOf(with));
			}
			if (card.empty()) {
				out["notice"] = { { "title", "No cue card now" }, { "text", "A character gets one while in a scene, or watching one nearby." } };
				return out;
			}
			json lines = json::array();
			std::size_t from = 0;
			for (;;) {
				const auto at = card.find('\n', from);
				std::string line = card.substr(from, at == std::string::npos ? at : at - from);
				const bool sub = line.starts_with("- ");
				lines.push_back({ { "t", sub ? line.substr(2) : line }, { "sub", sub } });
				if (at == std::string::npos) break;
				from = at + 1;
			}
			if (sample) {
				out["notice"] = { { "title", "Sample cue card" }, { "text", "Nobody is in a scene now. This is what the card would say with the person picked above." },
					{ "lines", lines } };
				return out;
			}
			out["header"]["status"] = std::format("{} characters.", card.size());
			out["notice"] = { { "title", "Cue card" }, { "lines", lines } };
			return out;
		}

		// 4.6: the list of cue groups, then the cells of one as edit rows.
		json CuesJson(RE::Actor* a_holder)
		{
			json out = Base(a_holder, "list");
			out["tabs"] = Tabs(a_holder->IsChild() ? 0 : ShownTies(a_holder));
			const auto groups = CueGroups();
			for (const auto& g : groups) {
				if (g.key != g_cue) continue;
				out["steps"] = json::array({ "Reactions", g.name });
				for (int c = 0; c < g.cells; ++c) {
					out["items"].push_back({ { "id", std::format("cue:{}", c) }, { "label", CueLabel(g, c) + (CueEdited(g.key, c) ? " (edited)" : "") },
						{ "input", true }, { "value", CueText(g.key, c) }, { "placeholder", "Empty = default" }, { "button", "Save" }, { "stay", true } });
				}
				out["items"].push_back({ { "id", "cuereset" }, { "label", "Reset all of these to default" }, { "stay", true } });
				out["items"].push_back({ { "id", "__back" }, { "label", "Back" }, { "stay", true } });
				out["header"]["status"] = g_flow.status.empty() ? std::string("For every character, in every save.") : g_flow.status;
				return out;
			}
			for (const auto& g : groups) {
				int n = 0;
				for (int c = 0; c < g.cells; ++c) n += CueEdited(g.key, c) ? 1 : 0;
				json it{ { "id", "cuegroup:" + g.key }, { "label", g.name }, { "stay", true } };
				if (n) it["badge"] = std::format("{} edited", n);
				out["items"].push_back(std::move(it));
			}
			out["header"]["status"] = "Pick what to edit.";
			return out;
		}

		// S482 (DT-3b, spec 4.9 F): custom kinks and elements, the player's own and read-only packs. Not about the actor.
		json CustomJson(RE::Actor* a_holder)
		{
			json out = Base(a_holder, "list");
			out["tabs"] = Tabs(a_holder->IsChild() ? 0 : ShownTies(a_holder));
			auto& items = out["items"];
			const auto back = [&](const char* label = "Back") { items.push_back({ { "id", "__back" }, { "label", label }, { "stay", true } }); };
			const auto status = [&](std::string def) { out["header"]["status"] = g_flow.status.empty() ? def : g_flow.status; };
			const auto kinks = CustomKinks();
			const auto els = CustomElements();
			const auto kinkOf = [&](const std::string& id) { return std::find_if(kinks.begin(), kinks.end(), [&](const CustomKink& k) { return k.id == id; }); };
			const auto elOf = [&](const std::string& id) { return std::find_if(els.begin(), els.end(), [&](const CustomElement& e) { return e.id == id; }); };
			const auto input = [&](const std::string& id, const std::string& label, const std::string& value, const char* hint, bool locked) {
				if (locked) {
					items.push_back({ { "id", "ro:" + id }, { "label", label + ": " + (value.empty() ? std::string("(empty)") : value) }, { "stay", true }, { "state", "dim" } });
					return;
				}
				json it{ { "id", "f:" + id }, { "label", label }, { "input", true }, { "value", value }, { "button", "Save" }, { "stay", true } };
				if (hint && *hint) it["reason"] = hint;
				items.push_back(std::move(it));
			};
			const auto kinkName = [&](const std::string& key) -> std::string {
				if (key.empty()) return "none (the no-kink row always)";
				const int k = KinkFromKey(key);
				return k >= 0 ? std::string(KinkAt(k).name) : key + " (not found)";
			};

			if (g_cust == "new:kink" || g_cust == "new:el") {
				const bool kink = g_cust == "new:kink";
				out["steps"] = json::array({ "Custom", kink ? "New kink" : "New element" });
				items.push_back({ { "id", "f:newname" }, { "label", "Name" }, { "input", true }, { "value", "" }, { "placeholder", "Up to 32 characters" },
					{ "button", "Create" }, { "stay", true } });
				back();
				status(kink ? "Name the kink. Its key is made from the name and never changes." : "Name the element. Its key is made from the name and never changes.");
				return out;
			}
			if (g_cust.starts_with("del:")) {
				const bool kink = g_cust.starts_with("del:k:");
				const std::string id = g_cust.substr(6);
				const std::string name = kink ? (kinkOf(id) != kinks.end() ? kinkOf(id)->name : id) : (elOf(id) != els.end() ? elOf(id)->name : id);
				out["steps"] = json::array({ "Custom", "Delete" });
				items.push_back({ { "id", "do:delete" }, { "state", "danger" }, { "stay", true },
					{ "label", kink ? std::format("Delete {}? Characters lose it at the next load.", name) : std::format("Delete {}?", name) } });
				back("Keep it");
				status("This cannot be undone.");
				return out;
			}
			if (g_cust.starts_with("k:")) {
				const auto it = kinkOf(g_cust.substr(2));
				if (it == kinks.end()) {
					g_cust.clear();
					return CustomJson(a_holder);
				}
				const bool locked = !it->pack.empty();
				out["steps"] = json::array({ "Custom", it->name });
				input("name", "Name", it->name, nullptr, locked);
				input("desc", "Description", it->desc, "What they like, said of them, e.g. \"likes being carried off\". On the card and in the bio.", locked);
				static constexpr const char* kCol[3] = { "Cue: low", "Cue: slightly aroused", "Cue: fully aroused" };
				for (int c = 0; c < 3; ++c) input(std::format("cue{}", c), kCol[c], it->cues[c], c == 0 ? "How it colors their talk at each arousal step. Empty cues: no cue line." : nullptr, locked);
				if (locked) items.push_back({ { "id", "act:copy" }, { "label", "Copy to my own" }, { "stay", true } });
				else items.push_back({ { "id", "act:delete" }, { "label", "Delete" }, { "state", "danger" }, { "stay", true } });
				back();
				status(locked ? std::format("From the pack {}: read-only.", it->pack) :
				                std::format("Set it on anyone in the Kinks tab. Random chance: kw.custom:{} in the settings (0 = never).", it->id));
				return out;
			}
			if (g_cust.starts_with("e:")) {
				const auto bar = g_cust.find('|');
				const std::string id = g_cust.substr(2, bar == std::string::npos ? std::string::npos : bar - 2);
				const auto it = elOf(id);
				if (it == els.end()) {
					g_cust.clear();
					return CustomJson(a_holder);
				}
				const bool locked = !it->pack.empty();
				const std::string sub = bar == std::string::npos ? std::string{} : g_cust.substr(bar + 1);
				if (sub == "link" && !locked) {
					out["steps"] = json::array({ "Custom", it->name, "Kink row" });
					items.push_back({ { "id", "link:" }, { "label", "None: the no-kink row always" }, { "stay", true }, { "state", it->kink.empty() ? "on" : "" } });
					for (int k = 0; k < KinkCount(); ++k) {
						const auto& d = KinkAt(k);
						if (d.gone) continue;
						json x{ { "id", std::string("link:") + d.key }, { "label", d.name }, { "stay", true } };
						if (it->kink == d.key) x["state"] = "on";
						if (d.custom) x["badge"] = "Custom";
						items.push_back(std::move(x));
					}
					back();
					status("Someone with this kink gets the element's kink row.");
					return out;
				}
				if (sub.size() == 2 && sub[0] == 'c' && !locked) {
					const auto i = static_cast<std::size_t>(sub[1] - '0');
					if (i >= it->conds.size()) {
						g_cust = "e:" + id;
						return CustomJson(a_holder);
					}
					const auto& c = it->conds[i];
					out["steps"] = json::array({ "Custom", it->name, std::format("Condition {}", i + 1) });
					for (const auto& t : CondTypes()) {
						json x{ { "id", std::string("ck:") + t.key }, { "label", t.label }, { "stay", true } };
						if (c.kind == t.key) x["state"] = "on";
						items.push_back(std::move(x));
					}
					const CondType* type = nullptr;
					for (const auto& t : CondTypes())
						if (c.kind == t.key) type = &t;
					if (c.kind != "watched") {
						const std::string hint = type && *type->values ? std::format("One of: {}.", type->values) :
						                         c.kind == "words" ? std::string("Scene or animation tags, comma separated, e.g. oral, blowjob.") :
						                         c.kind == "race" ? std::string("Part of a race name, e.g. Orc, Khajiit.") :
						                         std::string("A relationship tag, e.g. Boss, Rival, Wife.");
						items.push_back({ { "id", std::format("f:c{}.value", i) }, { "label", "Value" }, { "input", true }, { "value", c.value }, { "button", "Save" },
							{ "stay", true }, { "reason", hint } });
					}
					items.push_back({ { "id", std::format("f:c{}.not", i) }, { "label", std::string("Not: ") + (c.neg ? "yes" : "no") }, { "stay", true } });
					if (c.kind == "state")
						items.push_back({ { "id", std::format("f:c{}.partner", i) }, { "label", std::string("On a partner: ") + (c.partner ? "yes" : "no (the speaker)") }, { "stay", true } });
					items.push_back({ { "id", std::format("f:c{}.remove", i) }, { "label", "Remove this condition" }, { "state", "danger" }, { "stay", true } });
					back();
					status(CondText(c));
					return out;
				}
				out["steps"] = json::array({ "Custom", it->name });
				input("name", "Name", it->name, nullptr, locked);
				input("weight", "Importance (0-100)", std::to_string(it->weight), "The card shows the three most important elements in full.", locked);
				if (locked) {
					items.push_back({ { "id", "ro:kink" }, { "label", "Kink row: " + kinkName(it->kink) }, { "stay", true }, { "state", "dim" } });
				} else {
					items.push_back({ { "id", "f:everyday" }, { "label", std::string("Everyday element: ") + (it->everyday ? "yes" : "no") }, { "stay", true },
						{ "reason", "Yes: its no-kink row keeps quiet while one of the planner's elements is in play." } });
					items.push_back({ { "id", "act:link" }, { "label", "Kink row: " + kinkName(it->kink) }, { "stay", true } });
				}
				for (std::size_t i = 0; i < it->conds.size(); ++i) {
					json x{ { "id", std::format("act:c{}", i) }, { "label", std::format("If: {}", CondText(it->conds[i])) }, { "stay", true } };
					if (locked) x["state"] = "dim";
					items.push_back(std::move(x));
				}
				if (!locked && it->conds.size() < kCustomMaxConds)
					items.push_back({ { "id", "f:c.add" }, { "label", "Add a condition" }, { "stay", true } });
				for (int c = 0; c < 6; ++c) input(std::format("cell{}", c), CueLabel(CueGroup{ "custom", it->name, 6 }, c), it->cells[c], nullptr, locked);
				if (locked) items.push_back({ { "id", "act:copy" }, { "label", "Copy to my own" }, { "stay", true } });
				else items.push_back({ { "id", "act:delete" }, { "label", "Delete" }, { "state", "danger" }, { "stay", true } });
				back();
				status(locked ? std::format("From the pack {}: read-only.", it->pack) :
				       it->conds.empty() ? std::string("No conditions yet: it never switches on.") : std::string("On when every condition holds."));
				return out;
			}

			// the list
			items.push_back({ { "id", "act:newkink" }, { "label", "New kink" }, { "stay", true } });
			items.push_back({ { "id", "act:newel" }, { "label", "New element" }, { "stay", true } });
			const auto badge = [](const std::string& pack) {
				if (pack.empty()) return std::string("Mine");
				return pack.size() > 14 ? pack.substr(0, 13) + "." : pack;
			};
			for (const auto& k : kinks)
				items.push_back({ { "id", "k:" + k.id }, { "label", "Kink: " + k.name }, { "badge", badge(k.pack) }, { "stay", true },
					{ "reason", k.desc.empty() ? std::string("No description yet.") : k.desc } });
			for (const auto& e : els)
				items.push_back({ { "id", "e:" + e.id }, { "label", "Element: " + e.name }, { "badge", badge(e.pack) }, { "stay", true },
					{ "reason", std::format("Importance {}; {} condition(s).", e.weight, e.conds.size()) } });
			if (kinks.empty() && els.empty())
				out["notice"] = { { "title", "Nothing custom yet" },
					{ "text", "Make your own kinks and elements here. Packs from other players go in Data/SKSE/Plugins/DeD/DirtyTalk/." } };
			status(std::format("{} kink{}, {} element{}; for every save.", kinks.size(), kinks.size() == 1 ? "" : "s", els.size(), els.size() == 1 ? "" : "s"));
			return out;
		}

		std::string Current(std::uint32_t a_target)
		{
			auto* holder = Holder(a_target);
			if (!holder) return json{ { "module", kModule }, { "notice", { { "title", "Nobody here" } } } }.dump();
			if (g_flow.holder != holder->GetFormID()) {
				g_flow = Flow{};
				g_kink.clear();
				g_sampleWith = 0;
				g_sampleWatch = false;
				g_flow.holder = holder->GetFormID();
			}
			if (g_tab == "kinks") return KinksJson(holder).dump();
			if (g_tab == "behav") return KinksJson(holder, 1).dump();   // S494k
			if (g_tab == "card") return CardJson(holder).dump();
			if (g_tab == "cues") return CuesJson(holder).dump();
			if (g_tab == "custom") return CustomJson(holder).dump();   // S482
			if (g_tab == "appr") return ApprJson(holder).dump();       // S486
			switch (g_flow.step) {
			case Step::Who: return WhoJson(holder).dump();
			case Step::Role: return RoleJson(holder).dump();
			case Step::ConfirmRemove: return ConfirmJson(holder).dump();
			case Step::EditTag: return EditJson(holder).dump();
			case Step::GameTie: return GameTieJson(holder).dump();      // S575
			case Step::HiddenList: return HiddenJson(holder).dump();
			default: return ListJson(holder).dump();
			}
		}

		std::string SettingsJson()
		{
			json rows = json::array();
			rows.push_back({ { "key", "rel.game" }, { "type", "toggle" }, { "label", "Read the game's relationships" },
				{ "desc", "Family, spouses, friends and enemies the game itself knows. A tag you set hides the game's ties of the same kind for that pair." },
				{ "value", Setting("rel.game") >= 0.5f } });
			// S540 (draft text)
			rows.push_back({ { "key", "bio.check" }, { "type", "toggle" }, { "label", "Check bios for breakups and baby wishes" },
				{ "desc", "In a scene, SkyrimNet's decision model reads a bio to see whether a couple the game knows is still together, and how someone ovulating feels about a baby. Each answer is kept for three days. Needs a decision model." },
				{ "value", Setting("bio.check") >= 0.5f } });
			if (LedgerPresent())
				rows.push_back({ { "key", "ledger.read" }, { "type", "toggle" }, { "label", "Read Lovers Ledger history" },
					{ "desc", "The cue card says whether two people had sex before and how long ago. Past partners approach each other a little more readily." },
					{ "value", Setting("ledger.read") >= 0.5f } });
			auto toggle = [](const char* key, const char* label, const char* desc) {
				return json{ { "key", key }, { "type", "toggle" }, { "label", label }, { "desc", desc }, { "value", Setting(key) >= 0.5f } };
			};
			json master = json::array();
			master.push_back(toggle("dt.on", "Dirty Talk on",
				"Off: no cue cards, no turns in scenes, no random kinks and no kink bio section. Kinks and tags you set are kept."));
			json card = json::array();
			card.push_back(toggle("card.on", "Cue card in scenes", "Characters in or watching a scene get their Dirty Talk cue card."));
			card.push_back({ { "key", "card.style" }, { "type", "choice" }, { "label", "What the card says" },
				{ "desc", "Guide reactions: how each thing going on tends to make them react, by arousal. Facts only: who is who, what is going on, their kinks and arousal; the model decides how they react." },
				{ "value", static_cast<int>(Setting("card.style")) },
				{ "options", json::array({ { { "value", 0 }, { "label", "Guide reactions" } }, { { "value", 1 }, { "label", "Facts only" } } }) } });
			card.push_back(toggle("card.flavor", "Kink cues", "Guide reactions only: up to two cues from the character's own kinks (Praise, Teasing and so on) on each card."));
			card.push_back(toggle("card.draw", "Draw a focus element",
				"Each of their lines puts one active element first, drawn by weight. A drawn element rests for a few lines, so smaller ones get a turn."));
			card.push_back(toggle("card.facts", "Facts from other DeD modules", "Cum, inflation, defeat, restraints, spanking and tattoos are named on the card."));
			card.push_back(toggle("card.quiet", "Keep everyday acts quiet",
				"Anal, Oral, Toys, Feet and Dunmer stay off the card of someone without that kink while something weightier is going on."));
			card.push_back({ { "key", "card.edge1" }, { "type", "slider" }, { "label", "Slightly aroused from" }, { "value", static_cast<int>(Setting("card.edge1")) },
				{ "min", 5 }, { "max", 95 }, { "step", 1 } });
			card.push_back({ { "key", "card.edge2" }, { "type", "slider" }, { "label", "Fully aroused from" }, { "value", static_cast<int>(Setting("card.edge2")) },
				{ "min", 6 }, { "max", 100 }, { "step", 1 } });
			json turns = json::array();
			turns.push_back(toggle("turn.on", "Fill the silences", "When nobody has spoken for a while in a scene, someone there or watching speaks up. Never over another line."));
			turns.push_back({ { "key", "turn.silence" }, { "type", "slider" }, { "label", "Silence before someone speaks (s)" },
				{ "value", static_cast<int>(Setting("turn.silence")) }, { "min", 2 }, { "max", 30 }, { "step", 1 } });
			turns.push_back(toggle("turn.player_llm", "The LLM speaks for the player in scenes",
				"On: at the player's turn the LLM writes the player's line. Off: a short pause for you to speak or type."));
			turns.push_back(toggle("turn.closing", "One last line when a scene ends", "After a scene with an orgasm, the one who came last says one more thing."));
			turns.push_back(toggle("turn.steer", "Steer SkyrimNet's choice of speaker",
				"SkyrimNet picks who answers after every line. On: it is told the people in the scene are the main voices, onlookers with a stake come next, others mostly listen, and who Dirty Talk would have speak next."));
			turns.push_back({ { "key", "turn.onlooker_every" }, { "type", "slider" }, { "label", "Onlookers speak every Nth line (0 = never)" },
				{ "value", static_cast<int>(Setting("turn.onlooker_every")) }, { "min", 0 }, { "max", 10 }, { "step", 1 } });
			// S477: the take-over (draft text, register entry 154)
			turns.push_back(toggle("turn.mute_ostimnet", "Mute OStimNet's comments in scenes",
				"While Dirty Talk runs an OStim scene, OStimNet's NPC comments are muted so Dirty Talk decides who speaks. They come back when the scene ends. Needs OStimNet."));
			turns.push_back(toggle("turn.snsl_quiet", "Pause SexLab narration's silence nudge in scenes",
				"While Dirty Talk runs a SexLab scene, SkyrimNet SexLab's silence seconds are set to 0 so Dirty Talk decides who speaks. Your value is put back when the scene ends. Needs SkyrimNet SexLab."));
			// S478: DT-5b (draft text, register entry 155)
			turns.push_back(toggle("turn.events", "React to scene events",
				"When Dirty Talk has taken over a scene's talk, someone reacts as it starts, when the position changes and when someone comes."));
			turns.push_back(toggle("turn.phases", "Scene phases",
				"Scenes move through an opening, a build, a peak and an afterglow; the cards and the pace of the talk follow."));
			turns.push_back({ { "key", "turn.narrate" }, { "type", "choice" }, { "label", "Narrate the scene" },
				{ "desc", "A narrator describes the scene and how it is going, between the lines or woven into them." },
				{ "value", static_cast<int>(Setting("turn.narrate")) },
				{ "options", json::array({ { { "value", 0 }, { "label", "Off" } }, { { "value", 1 }, { "label", "Woven into lines" } }, { { "value", 2 }, { "label", "Narrator turns" } } }) } });
			turns.push_back({ { "key", "turn.narrate_every" }, { "type", "slider" }, { "label", "Narrate every Nth turn" },
				{ "value", static_cast<int>(Setting("turn.narrate_every")) }, { "min", 2 }, { "max", 12 }, { "step", 1 } });
			turns.push_back(toggle("turn.conductor", "Dirty Talk leads the scene's talk",
				"Before each of its turns Dirty Talk clears SkyrimNet's queued follow-up lines, so the rotation decides who speaks next."));
			// S479: the relationship bio block (6.9, draft text, register entry 157)
			rows.push_back(toggle("bio.rel", "Relationships in character bios during scenes",
				"While two people with a tag are in or watching a scene, both bios carry its line. Edit the default lines under Reactions, or one tag's line by picking it in Relationships."));
			// S480: dynamic tags (DT-4, draft text, register entry 158)
			rows.push_back(toggle("dyn.rapist", "Tag rapists by themselves",
				"When a scene with a victim ends, each aggressor gets the Rapist tag toward the victim. A tag you remove is never written again."));
			rows.push_back(toggle("dyn.lovers", "Tag lovers by themselves", MarasOn() ?
				"MARAS is installed and decides who become lovers, so this does nothing while Read MARAS relationships is on." :   // S494m (D-DT143, draft)
				"Two people who keep having consensual scenes together become Lovers. A tag you remove is never written again."));
			rows.push_back({ { "key", "dyn.lovers_after" }, { "type", "slider" }, { "label", "Lovers after this many scenes" },
				{ "desc", "They become Lovers at the scene after this one." },
				{ "value", static_cast<int>(Setting("dyn.lovers_after")) }, { "min", 1 }, { "max", 20 }, { "step", 1 } });
			// S484 (DT-6a, spec 8.7): approaches
			json appr = json::array();
			appr.push_back(toggle("appr.on", "Approaches",
				"Aroused characters may walk up to someone and make a pass, in words; a yes starts a scene. Needs SkyrimNet's decision model."));
			const auto slider = [](const char* key, const char* label, const char* desc, int lo, int hi, int step) {
				return json{ { "key", key }, { "type", "slider" }, { "label", label }, { "desc", desc }, { "value", static_cast<int>(Setting(key)) }, { "min", lo },
					{ "max", hi }, { "step", step } };
			};
			appr.push_back(slider("appr.arousal", "Arousal needed to approach", "How aroused a character must be before they consider it.", 0, 100, 5));
			appr.push_back(slider("appr.poll", "Look for approaches every (s)", "", 5, 120, 5));
			appr.push_back(slider("appr.radius", "Within (m) of you", "Both people must be this close to you.", 5, 50, 5));
			appr.push_back(slider("appr.max", "Approaches at once", "", 1, 3, 1));
			appr.push_back(slider("appr.gap", "Between approaches (min)", "Real time, from the end of one approach to the start of the next.", 0, 60, 1));
			appr.push_back(slider("appr.fromcool", "Same approacher again after (min)", "Real time. Approaches you order are not held back.", 1, 120, 1));
			appr.push_back(slider("appr.cooldown", "Same pair again after (min)", "After any approach, or a decision not to, the same two wait this long.", 1, 120, 1));
			appr.push_back(slider("appr.attempts", "Tries before taking no for an answer", "", 1, 5, 1));
			appr.push_back(slider("appr.reply", "Your time to answer (s)", "After their line ends. They ask once more; saying nothing after that counts as no clear answer.", 4, 30, 1));
			appr.push_back(toggle("appr.popup", "Answer with a popup", "When you are approached, a popup asks: accept, reject, or reject silently."));
			// S490 (the user's rulings; draft text, pending-approvals 167)
			appr.push_back(toggle("appr.focus", "Approaches with you take the conversation",
				"When you approach or are approached, the talk going on stops and other people's follow-up lines are dropped, so the approach plays out. NPC-NPC approaches are never affected."));
			appr.push_back(toggle("appr.pcvoice", "The LLM speaks for you when you approach",
				"Your character's lines in your own approaches are written by the LLM. Turn it off to voice your character yourself."));
			appr.push_back(toggle("appr.pcvoiceto", "The LLM speaks for you when approached",
				"Your character answers an approach in the LLM's words. With the answer popup on, it voices what you picked."));
			appr.push_back(toggle("appr.lock", "No other scenes during approaches",
				"The two people in an approach cannot be pulled into another SkyrimNet-SexLab scene until the approach starts its own."));
			appr.push_back(toggle("appr.quiet", "Quiet other modules during approaches",
				"Baka's and GS Poses' own reactions hold back while an approach runs; the two people speak about what happens instead."));
			appr.push_back(toggle("appr.onlookers", "Onlookers react", "People nearby notice when one NPC makes a pass at another."));
			// S494 (spec 8.8; draft text, pending-approvals 169)
			appr.push_back(toggle("appr.narrate", "Narrate the walk-over", "The narrator describes the approacher crossing over to the one they want."));
			appr.push_back(toggle("appr.seduce", "Seduction when you approach", "After your opening move you and they talk for a few lines; then they decide."));
			appr.push_back(slider("appr.seducelines", "Seduction lines each", "Lines from you and from them before they decide (2 to 20 in all).", 1, 10, 1));
			appr.push_back({ { "key", "appr.difficulty" }, { "type", "choice" }, { "label", "How hard to win over" }, { "value", static_cast<int>(Setting("appr.difficulty")) },
				{ "desc", "A suggestion to the one deciding, not a rule." },
				{ "options", json::array({ { { "value", 0 }, { "label", "Always yes" } }, { { "value", 1 }, { "label", "Easy" } }, { { "value", 2 }, { "label", "Maybe" } },
								 { { "value", 3 }, { "label", "Hard to get" } }, { { "value", 4 }, { "label", "Never" } } }) } });
			appr.push_back({ { "key", "appr.fw" }, { "type", "choice" }, { "label", "Approach scenes use" }, { "value", static_cast<int>(Setting("appr.fw")) },
				{ "options", json::array({ { { "value", 0 }, { "label", "Automatic (follows Baka, else SexLab first)" } }, { { "value", 1 }, { "label", "SexLab" } },
								 { { "value", 2 }, { "label", "OStim" } } }) } });
			// S486 (D-DT101): who with whom, after GS Poses' and Baka's own filters
			json who = json::array();
			who.push_back({ { "key", "appr.pc" }, { "type", "choice" }, { "label", "NPCs may approach you" }, { "value", static_cast<int>(Setting("appr.pc")) },
				{ "options", json::array({ { { "value", 0 }, { "label", "Off" } }, { { "value", 1 }, { "label", "Ask first" } }, { { "value", 2 }, { "label", "On" } } }) } });
			who.push_back({ { "key", "appr.samesex" }, { "type", "choice" }, { "label", "Who NPCs approach" }, { "value", static_cast<int>(Setting("appr.samesex")) },   // S494i (draft)
				{ "desc", "Who an NPC may approach. By orientation: the Sexual behavior tab's (yours, SeverActions', SexLab's, else straight). Approaches you make or order are not limited." },
				{ "options", json::array({ { { "value", 0 }, { "label", "Anything goes" } }, { { "value", 1 }, { "label", "By orientation" } } }) } });   // S494k
			who.push_back({ { "key", "appr.pairing" }, { "type", "pair" }, { "label", "Who with whom" }, { "value", std::to_string(static_cast<int>(Setting("appr.pairing") + 0.5f)) },   // S544
				{ "desc", "Who may approach whom, by sex, by their own choice. Approaches you make or order are not limited." } });
			for (const auto& [key, label] : std::initializer_list<std::pair<const char*, const char*>>{ { "appr.from.companions", "Who can approach: companions" },
					 { "appr.from.npcs", "Who can approach: other NPCs" }, { "appr.from.men", "Who can approach: men" }, { "appr.from.women", "Who can approach: women" },
					 { "appr.to.companions", "Who can be approached: companions" },
					 { "appr.to.npcs", "Who can be approached: other NPCs" }, { "appr.to.men", "Who can be approached: men" },
					 { "appr.to.women", "Who can be approached: women" } })
				who.push_back(toggle(key, label, ""));
			// S485 (DT-6b, spec 8.7): the methods, as GS Poses and Baka registered them
			json meth = json::array();
			meth.push_back(toggle("appr.forced", "Forced actions after a no",
				"After a refusal the approacher may force a Baka action (a forced kiss, a grope, a struggle). Baka's own settings still apply."));
			// S494 (the user): "Men use the GS approach poses" retired: NPCs follow GS Poses' and Baka's own filters; you have every method
			meth.push_back(toggle("appr.pcall", "Every opener for you",   // S494g (D-DT140; draft)
				"Off: you get the openers of your own sex, as NPCs do. On: every opener, whatever your sex."));
			meth.push_back(toggle("appr.pcshow", "Flirt and Ogle Body may pose you",
				"Those two make the one approached pose. Off: they are not used when you are approached."));
			for (const auto& m : ApproachMethodRows())
				meth.push_back({ { "key", "appr.m." + m.id }, { "type", "toggle" }, { "label", "Method: " + m.name + " (" + m.owner + ")" }, { "desc", "" },
					{ "value", Setting("appr.moff." + m.id) < 0.5f } });
			// S494g (AG-1, spec 8.9; draft text, pending-approvals 173)
			json aggr = json::array();
			aggr.push_back(toggle("aggr.on", "NPCs may take someone by force",
				"A very aroused character who feels stronger than someone may grab them instead of flirting. The struggle decides. Needs Baka."));
			aggr.push_back(slider("aggr.arousal", "Arousal needed to take someone by force", "", 50, 100, 5));
			// S542 (the user; draft text, pending-approvals 207)
			aggr.push_back(toggle("aggr.tie.friend", "Never by force: friends", "On: an NPC never takes a friend by force. They may still flirt."));
			aggr.push_back(toggle("aggr.tie.ally", "Never by force: allies", "On: an NPC never takes an ally by force."));
			aggr.push_back(toggle("aggr.tie.partner", "Never by force: partners", "On: an NPC never takes their husband, wife or lover by force. Exes do not count."));
			aggr.push_back(toggle("aggr.tie.family", "Never by force: family", "On: an NPC never takes a relative by force."));
			aggr.push_back({ { "key", "aggr.public" }, { "type", "choice" }, { "label", "Where it may happen" }, { "value", static_cast<int>(Setting("aggr.public")) },
				{ "options", json::array({ { { "value", 0 }, { "label", "Never in public" } }, { { "value", 1 }, { "label", "Where no guard is near" } },
								 { { "value", 2 }, { "label", "Anywhere" } } }) } });
			aggr.push_back(slider("aggr.cooldown", "Wary afterwards (min)", "After breaking free, the target stays wary of them this long; the same two wait this long too.", 5, 240, 5));
			aggr.push_back(toggle("aggr.witness", "Witnesses step in", "Someone close to either of them, or a guard nearby, tries to stop it."));
			aggr.push_back(toggle("aggr.crime", "Guards treat it as assault", "A guard who sees you do it gives you a bounty; a guard who sees an NPC do it confronts them."));
			// always shown: the mirror of Baka's value (Baka absent: no effect)
				aggr.push_back({ { "key", "aggr.pcpolicy" }, { "type", "choice" }, { "label", "Baka actions on you (Baka's setting)" }, { "value", ApproachBakaPolicy() },
					{ "desc", "The same setting as in Baka's menu: whether NPCs may use Baka actions on you, an aggressive approach included." },
					{ "options", json::array({ { { "value", 0 }, { "label", "Off" } }, { { "value", 1 }, { "label", "On" } }, { { "value", 2 }, { "label", "Ask" } } }) } });
			json els = json::array();
			for (const auto& e : ElementList()) {
				const std::string key = std::string("elw.") + e.key;
				els.push_back({ { "key", key }, { "type", "slider" }, { "label", e.name }, { "value", static_cast<int>(Setting(key)) }, { "min", 0 }, { "max", 100 },
					{ "step", 5 } });
			}
			json kinks = json::array();
			kinks.push_back(toggle("kink.write_sa", "Write kinks to SeverActions bios", "A kink you set here is also applied as a SeverActions bio block. Needs SeverActions."));
			kinks.push_back(toggle("kink.bio", "Add kinks to character bios",
				"Without SeverActions, DeD adds a character's kinks to their bio itself. With SeverActions installed this does nothing."));
			kinks.push_back(toggle("kink.random", "Random kinks", "Adults you talk with get kinks at random, once."));
			kinks.push_back({ { "key", "kink.max" }, { "type", "slider" }, { "label", "Random kinks per person, up to" }, { "value", static_cast<int>(Setting("kink.max")) },
				{ "min", 0 }, { "max", 4 }, { "step", 1 } });
			kinks.push_back(toggle("kink.random_sa", "Random kinks into SeverActions bios", "Off keeps random kinks on the cue card only."));
			json weights = json::array();
			json behav = json::array();   // S494k (the user; draft text)
			behav.push_back(toggle("behav.random", "Random Sexual Behavior traits", "Adults you talk with get Sexual Behavior traits at random, once. SeverActions' own traits come first."));
			behav.push_back({ { "key", "behav.max" }, { "type", "slider" }, { "label", "Random traits per person, up to" }, { "value", static_cast<int>(Setting("behav.max")) },
				{ "min", 0 }, { "max", 4 }, { "step", 1 } });
			behav.push_back(toggle("orient.random", "Random orientations", "Off: everyone is straight unless you, SeverActions or SexLab say otherwise."));
			for (const auto& [k, l] : { std::pair{ "orient.w.straight", "Straight (chance)" }, std::pair{ "orient.w.bi", "Bisexual (chance)" },
					 std::pair{ "orient.w.gay", "Gay / Lesbian (chance)" }, std::pair{ "orient.w.ace", "Asexual (chance)" } })
				behav.push_back({ { "key", k }, { "type", "slider" }, { "label", l }, { "value", static_cast<int>(Setting(k)) }, { "min", 0 }, { "max", 100 }, { "step", 1 } });
			behav.push_back(toggle("card.nature", "Orientation and traits on the card", "One quiet background line: a base for how the rest reads, never the focus."));
			for (int k = 0; k < KinkCount(); ++k) {
				if (KinkAt(k).gone) continue;
				if (KinkAt(k).group == 2) continue;   // S494k: orientations have their own chances
				const std::string key = std::string("kw.") + KinkAt(k).key;
				if (KinkAt(k).group == 1 && std::string_view(KinkAt(k).key) != "dominant" && std::string_view(KinkAt(k).key) != "submissive") {
					behav.push_back({ { "key", key }, { "type", "slider" }, { "label", KinkAt(k).name }, { "value", static_cast<int>(Setting(key)) }, { "min", 0 }, { "max", 20 }, { "step", 1 } });
					continue;
				}
				weights.push_back({ { "key", key }, { "type", "slider" }, { "label", KinkAt(k).name }, { "value", static_cast<int>(Setting(key)) },
					{ "min", 0 }, { "max", 20 }, { "step", 1 } });
			}
			// S494m (spec 6.10.3 item 11; draft text): shown only with MARAS installed
			json maras = json::array();
			maras.push_back(toggle("maras.read", "Read MARAS relationships",
				"MARAS's spouses, fiances, partners and lovers count in scenes: cheating, being cheated on and open relationships as MARAS has them. Off: Dirty Talk ignores MARAS."));
			maras.push_back(slider("maras.grace", "Wait for MARAS's catch (s)",
				"A partner who walks in on a scene waits this long before Dirty Talk gives them a turn, so MARAS's caught-in-the-act moment comes first.", 0, 30, 1));
			maras.push_back(toggle("maras.cuckold_allows", "A Cuckold who enjoys it allows the affair",
				"When a scene ends, a partner with the Cuckold kink who watched it and got fully aroused tells MARAS the affair is allowed."));
			maras.push_back(toggle("maras.ask_catch", "Ask me when I catch my partner",
				"When you catch your partner with someone, a popup offers: Allow it and watch, or Leave it to the moment."));
			json res = json{ { "module", kModule }, { "section", "settings" },
				{ "settings", json::array({ { { "group", "Dirty Talk" }, { "settings", master } },
					{ { "group", "Cue card" }, { "collapsible", true }, { "collapsed", true }, { "settings", card } },
					{ { "group", "Talk in scenes" }, { "collapsible", true }, { "collapsed", true }, { "settings", turns } },
					{ { "group", "Elements (importance, 0 = off)" }, { "collapsible", true }, { "collapsed", true }, { "settings", els } },
					{ { "group", "Kinks" }, { "collapsible", true }, { "collapsed", true }, { "settings", kinks } },
					{ { "group", "Sexual behavior" }, { "collapsible", true }, { "collapsed", true }, { "settings", behav } },
					{ { "group", "Approaches" }, { "collapsible", true }, { "collapsed", true }, { "settings", appr } },
					{ { "group", "Approaches: who" }, { "collapsible", true }, { "collapsed", true }, { "settings", who } },
					{ { "group", "Approaches: methods" }, { "collapsible", true }, { "collapsed", true }, { "settings", meth } },
					{ { "group", "Approaches: by force" }, { "collapsible", true }, { "collapsed", true }, { "settings", aggr } },
					{ { "group", "Kink chances (0 = never)" }, { "collapsible", true }, { "collapsed", true }, { "settings", weights } },
					{ { "group", "Relationships" }, { "collapsible", true }, { "collapsed", true }, { "settings", rows } } }) } };
			if (MarasPresent()) res["settings"].push_back({ { "group", "Dirty Talk: MARAS" }, { "collapsible", true }, { "collapsed", true }, { "settings", maras } });
			return res.dump();
		}

		void DoAct(const std::string& a_pick, const std::string& a_text, std::uint32_t a_target)
		{
			if (g_tab == "appr") {   // S486 (D-DT96 / D-DT98)
				auto* t = Holder(a_target);
				const std::uint32_t pc = 0x14;
				if (a_pick == "selftest") {   // S516: the S490 self-test is gone (the release test kit replaces it)
					SKSE::log::info("Approach tab: the self-test is no longer in Dirty Talk (S516)");
					return;
				}
				if (a_pick == "appr:reset") {   // S494h
					g_apprStatus = ApproachResetAll();
					return;
				}
				if (!t || t->IsPlayerRef() || (a_pick != "appr:me" && a_pick != "appr:them")) return;
				const bool me = a_pick == "appr:me";
				const auto no = ApproachStartManual(me ? t->GetFormID() : pc, me ? pc : t->GetFormID(), "panel");
				g_apprStatus = no.empty() ? (me ? std::format("{} will come to you.", NameOf(t)) : std::format("You go to {}.", NameOf(t))) : no;
				SKSE::log::info("{} approach tab: {} on {} -> {} -- S486", kTag, a_pick, NameOf(t), no.empty() ? std::string("queued") : no);
				return;
			}
			if (g_tab == "custom") {   // S482 (DT-3b): not about the actor
				const auto bar = g_cust.find('|');
				const bool onKink = g_cust.starts_with("k:");
				const std::string id = g_cust.size() > 2 ? g_cust.substr(2, bar == std::string::npos ? std::string::npos : bar - 2) : std::string{};
				if (a_pick == "__back") {
					if (g_cust.starts_with("del:")) g_cust = (g_cust[4] == 'k' ? "k:" : "e:") + g_cust.substr(6);
					else if (bar != std::string::npos) g_cust = g_cust.substr(0, bar);
					else g_cust.clear();
					g_flow.status.clear();
				} else if (a_pick == "act:newkink") {
					g_cust = "new:kink";
					g_flow.status.clear();
				} else if (a_pick == "act:newel") {
					g_cust = "new:el";
					g_flow.status.clear();
				} else if (a_pick == "f:newname") {
					const bool kink = g_cust == "new:kink";
					std::string made;
					g_flow.status = CustomNew(kink, a_text, made);
					if (!made.empty()) g_cust = (kink ? "k:" : "e:") + made;
				} else if (a_pick.starts_with("k:") || a_pick.starts_with("e:")) {
					g_cust = a_pick;
					g_flow.status.clear();
				} else if (a_pick == "act:delete") {
					g_cust = std::string("del:") + (onKink ? "k:" : "e:") + id;
					g_flow.status.clear();
				} else if (a_pick == "do:delete") {
					const bool kink = g_cust.starts_with("del:k:");
					g_flow.status = CustomDelete(kink, g_cust.substr(6));
					g_cust.clear();
				} else if (a_pick == "act:copy") {
					std::string made;
					g_flow.status = CustomCopy(onKink, id, made);
					if (!made.empty()) g_cust = (onKink ? "k:" : "e:") + made;
				} else if (a_pick == "act:link") {
					g_cust = "e:" + id + "|link";
					g_flow.status.clear();
				} else if (a_pick.starts_with("link:")) {
					g_flow.status = CustomSet(false, id, "kink", a_pick.substr(5));
					g_cust = "e:" + id;
				} else if (a_pick.starts_with("act:c") && a_pick.size() == 6) {
					g_cust = "e:" + id + "|c" + a_pick.substr(5);
					g_flow.status.clear();
				} else if (a_pick.starts_with("ck:") && bar != std::string::npos) {
					g_flow.status = CustomSet(false, id, std::format("c{}.kind", g_cust.substr(bar + 2)), a_pick.substr(3));
				} else if (a_pick.starts_with("f:")) {
					const std::string field = a_pick.substr(2);
					g_flow.status = CustomSet(onKink, id, field, a_text);
					if (field == "c.add") {
						if (const auto e = CustomElementOf(id); e && !e->conds.empty()) g_cust = std::format("e:{}|c{}", id, e->conds.size() - 1);
					} else if (field.ends_with(".remove")) {
						g_cust = "e:" + id;
					}
				}
				SKSE::log::info("{} custom tab: pick '{}' -> view '{}' -- S482", kTag, a_pick, g_cust);
				return;
			}
			if (g_tab == "cues") {   // not about the actor
				if (a_pick == "__back") {
					g_cue.clear();
					g_flow.status.clear();
				} else if (a_pick.starts_with("cuegroup:")) {
					g_cue = a_pick.substr(9);
					g_flow.status.clear();
				} else if (a_pick == "cuereset") {
					CueReset(g_cue);
					g_flow.status = "Back to the defaults.";
					if (g_cue == "rel") BioRebuildAll("texts reset");   // S479
				} else if (a_pick.starts_with("cue:")) {
					const int c = std::stoi(a_pick.substr(4));
					for (const auto& g : CueGroups())
						if (g.key == g_cue && c >= 0 && c < g.cells) g_flow.status = CueSet(g_cue, c, a_text);
					if (g_cue == "rel") BioRebuildAll("text edited");   // S479
				}
				return;
			}
			auto* holder = Holder(a_target);
			if (!holder || holder->IsChild()) return;
			const auto hid = holder->GetFormID();
			if (g_tab == "kinks" || g_tab == "behav") {   // S441: own list -> Add a kink / Remove (asks first); S494k: the traits too
				if (a_pick == "act:orient") {
					g_kink = "orient";
					g_flow.status.clear();
					return;
				}
				if (a_pick.starts_with("orient:")) {
					const int o = a_pick[7] - '0';
					OrientationSet(holder, o);
					g_flow.status = std::format("Orientation: {}.", OrientationName(hid, o));
					g_kink.clear();
					return;
				}
				const auto have = KinkStore::Of(hid);
				const auto owned = [&](int k) { return std::any_of(have.begin(), have.end(), [&](const KinkEntry& e) { return e.kink == k; }); };
				if (a_pick == "__back") {
					g_kink.clear();
				} else if (a_pick == "act:addkink") {
					g_kink = "add";
					g_flow.status.clear();
				} else if (a_pick.starts_with("add:")) {
					const int k = KinkFromKey(a_pick.substr(4));
					if (k >= 0 && !owned(k)) {
						KinkAssign(holder, k);
						g_flow.status = std::format("Added: {}.", KinkAt(k).name);
					}
					g_kink.clear();
				} else if (a_pick.starts_with("kink:")) {
					const int k = KinkFromKey(a_pick.substr(5));
					if (k >= 0 && owned(k)) {
						g_kink = std::string("remove:") + KinkAt(k).key;
						g_flow.status.clear();
					}
				} else if (a_pick.starts_with("do:unkink:")) {
					const int k = KinkFromKey(a_pick.substr(10));
					if (k >= 0 && owned(k))
						g_flow.status = KinkUnassign(holder, k) ? std::format("Removed: {}.", KinkAt(k).name) :
						                                          std::format("{} is set in SeverActions; remove it there.", KinkAt(k).name);
					g_kink.clear();
				}
				SKSE::log::info("{} kinks tab {}: pick '{}' -> view '{}'", kTag, NameOf(holder), a_pick, g_kink.empty() ? "own" : g_kink);
				return;
			}
			if (g_tab == "card") {   // S452: the sample card's choices
				if (a_pick == "sample:in") g_sampleWatch = false;
				else if (a_pick == "sample:watch") g_sampleWatch = true;
				else if (a_pick.starts_with("sample:")) {
					try {
						g_sampleWith = static_cast<std::uint32_t>(std::stoul(a_pick.substr(7)));
					} catch (...) {
					}
				}
				return;
			}
			if (a_pick == "__back") {
				if (g_flow.step == Step::List) g_flow.cat = -1;   // S482: from a type group back to the groups
				g_flow.step = g_flow.step == Step::Role ? Step::Who : Step::List;
				g_flow.status.clear();
				return;
			}
			if (a_pick.starts_with("cat:")) {   // S482
				try {
					g_flow.cat = std::stoi(a_pick.substr(4));
				} catch (...) {
					g_flow.cat = -1;
				}
				g_flow.status.clear();
				SKSE::log::info("{} relationships {}: type group {} opened -- S482", kTag, NameOf(holder), g_flow.cat);
				return;
			}
			if (g_flow.step == Step::EditTag) {   // S479 (6.9)
				if (a_pick == "biotext") g_flow.status = BioSetPair(hid, g_flow.other, g_flow.role, a_text);
				else if (a_pick == "bioreset") g_flow.status = BioSetPair(hid, g_flow.other, g_flow.role, "");
				else if (a_pick == "act:remove") {
					g_flow.status.clear();
					g_flow.step = Step::ConfirmRemove;
				}
				return;
			}
			// S575: hide a relationship from the game, and show it again
			if (a_pick == "act:hidden") {
				g_flow.step = Step::HiddenList;
				g_flow.status.clear();
				return;
			}
			if (g_flow.step == Step::GameTie) {
				if (a_pick == "act:own") {
					if (RE::TESForm::LookupByID<RE::Actor>(g_flow.other)) {
						g_flow.step = Step::Role;
						g_flow.status.clear();
					} else {
						g_flow.status = std::format("{} is not near. Stand near them to set a tag that overrides this one.", g_flow.tieName);
					}
				} else if (a_pick == "act:hide") {
					HidePair(BaseOf(hid), g_flow.otherBase, true);
					SKSE::log::info("{} game relationship hidden: {}, {} (base {}) -- S575", kTag, NameOf(holder), g_flow.tieLabel, Hex(g_flow.otherBase));
					g_flow.status = std::format("Hidden: {}.", g_flow.tieLabel);
					g_flow.step = Step::List;
				}
				return;
			}
			if (a_pick.starts_with("show:")) {
				const auto i = static_cast<std::size_t>(std::stoul(a_pick.substr(5)));
				if (g_flow.step != Step::HiddenList || i >= g_flow.ties.size() || !g_flow.ties[i].byUser) return;
				const auto t = g_flow.ties[i];
				HidePair(BaseOf(hid), t.otherBase, false);
				SKSE::log::info("{} game relationship shown again: {}, {} (base {}) -- S575", kTag, NameOf(holder), TieLabel(t), Hex(t.otherBase));
				g_flow.status = std::format("Shown again: {}.", TieLabel(t));
				if (HiddenJson(holder)["items"].size() < 2) g_flow.step = Step::List;   // that was the last one
				return;
			}
			if (a_pick == "act:add") {
				g_flow.step = Step::Who;
				g_flow.status.clear();
				return;
			}
			if (a_pick.starts_with("who:")) {
				g_flow.other = static_cast<std::uint32_t>(std::stoul(a_pick.substr(4), nullptr, 16));
				g_flow.step = Step::Role;
				return;
			}
			if (a_pick.starts_with("role:")) {
				auto role = RoleFromKey(a_pick.substr(5));
				auto* other = RE::TESForm::LookupByID<RE::Actor>(g_flow.other);
				if (!role || !other || other->IsChild() || !IsRelatable(other) || !IsRelatable(holder) || g_flow.other == hid) {
					g_flow.step = Step::List;
					return;
				}
				const bool otherF = IsFemale(other);
				const Role back = Counterpart(*role, otherF);
				const bool added = Store::Get().Add(hid, g_flow.other, *role, otherF, Source::Manual, DaysPassed());
				SKSE::log::info("{} tag {} {} -> {} (manual){}; counterpart {} {} -> {}", kTag, NameOf(holder), RoleKey(*role), NameOf(other),
					added ? "" : " already set", NameOf(other), RoleKey(back), NameOf(holder));
				// S540: husband and ex-husband at once make no sense: the new tag replaces its opposite
				for (const Role gone : *role == Role::ExHusband || *role == Role::ExWife ? std::vector<Role>{ Role::Husband, Role::Wife } :
									   *role == Role::ExLover ? std::vector<Role>{ Role::Lover } :
									   *role == Role::Husband || *role == Role::Wife ? std::vector<Role>{ Role::ExHusband, Role::ExWife, Role::ExLover } :
									   *role == Role::Lover ? std::vector<Role>{ Role::ExLover } : std::vector<Role>{}) {
					if (!Store::Get().Has(hid, g_flow.other, gone)) continue;
					Store::Get().Remove(hid, g_flow.other, gone);
					SKSE::log::info("{} tag {} {} -> {} replaced by {} -- S540", kTag, NameOf(holder), RoleKey(gone), NameOf(other), RoleKey(*role));
					BioChanged(hid, g_flow.other, gone, Counterpart(gone, otherF), true);
				}
				BioChanged(hid, g_flow.other, *role, back, false);   // S479 (6.9)
				g_flow.status = std::format("Added: {} is {} of {}; {} is {} of {}.", NameOf(holder), RoleName(*role), NameOf(other), NameOf(other),
					RoleName(back), NameOf(holder));
				g_flow.step = Step::List;
				return;
			}
			if (a_pick.starts_with("tie:")) {
				const auto i = static_cast<std::size_t>(std::stoul(a_pick.substr(4)));
				if (i >= g_flow.ties.size()) return;
				const auto& t = g_flow.ties[i];
				if ((t.source == Source::Game || t.source == Source::Bio) && t.otherBase) {   // S575: your own tag, or hide it
					g_flow.other = t.otherRef;
					g_flow.otherBase = t.otherBase;
					g_flow.tieName = t.otherName;
					g_flow.tieLabel = TieLabel(t);
					g_flow.step = Step::GameTie;
					g_flow.status.clear();
					return;
				}
				// S540: a MARAS tie takes a tag of your own like the game's do (the player's tag wins for the card; MARAS itself is not changed)
				if (t.source == Source::Maras || t.source == Source::Game || t.source == Source::Bio) {   // override: start the add flow with this person (when they are loaded)
					if (RE::TESForm::LookupByID<RE::Actor>(t.otherRef)) {
						g_flow.other = t.otherRef;
						g_flow.step = Step::Role;
					} else {
						g_flow.status = std::format("{} is not near. Stand near them to set a tag that overrides this one.", t.otherName);
					}
					return;
				}
				g_flow.other = t.otherRef;
				g_flow.role = t.role;
				g_flow.step = Step::EditTag;   // S479: the tag's bio line, Remove from there
				g_flow.status.clear();
				return;
			}
			if (a_pick == "do:remove") {
				auto* otherA = RE::TESForm::LookupByID<RE::Actor>(g_flow.other);
				const Role back = Counterpart(g_flow.role, otherA && IsFemale(otherA));
				bool dynamic = false;   // S480: a dynamic tag the player removes stays removed (D-DT21)
				for (const auto& t : Store::Get().Between(hid, g_flow.other)) dynamic = dynamic || (t.role == g_flow.role && t.source == Source::Auto);
				const int n = Store::Get().Remove(hid, g_flow.other, g_flow.role);
				if (dynamic) DynRemoved(hid, g_flow.other, g_flow.role);
				BioChanged(hid, g_flow.other, g_flow.role, back, true);   // S479 (6.9)
				SKSE::log::info("{} tag remove {} {} -> {}: {} tag(s) removed", kTag, NameOf(holder), RoleKey(g_flow.role), NameOf(g_flow.other), n);
				g_flow.status = std::format("Removed: {} of {}.", RoleName(g_flow.role), NameOf(g_flow.other));
				g_flow.step = Step::List;
				return;
			}
		}

		void OnPanel(const char* a_module, const char* a_kind, const char* a_json, std::uint32_t a_target, void*)
		{
			if (!g_ui) return;
			const std::string kind = a_kind ? a_kind : "";
			const auto j = json::parse(a_json ? a_json : "{}", nullptr, false);
			const auto data = (!j.is_discarded() && j.contains("data") && j["data"].is_object()) ? j["data"] : json::object();
			const std::string section = data.value("section", std::string{ "main" });
			if (kind == "closed") {
				g_flow = Flow{};
				g_open = false;
				return;
			}
			if (kind == "set" && data.value("key", std::string{}).starts_with("appr.m.") && data.contains("value")) {   // S485 (DT-6b): a method on / off, kept as its off mark
				const std::string key = data.value("key", std::string{});
				const auto& v = data["value"];
				const bool on = v.is_boolean() ? v.get<bool>() : v.is_number() ? v.get<float>() >= 0.5f : true;
				SetSetting("appr.moff." + key.substr(7), on ? 0.0f : 1.0f);
				SKSE::log::info("{} setting {} -> {}", kTag, key, on ? 1 : 0);
				g_ui->PanelSettingResult(kModule, json{ { "key", key }, { "value", on }, { "ok", true } }.dump().c_str());
				return;
			}
			if (kind == "set" && data.value("key", std::string{}) == "aggr.pcpolicy") {   // S494g (D-DT131): Baka's own setting, mirrored
			const bool ok = data.contains("value") && data["value"].is_number();
			if (ok) ApproachSetBakaPolicy(static_cast<int>(std::round(data["value"].get<float>())));
			json res{ { "key", "aggr.pcpolicy" }, { "value", data.contains("value") ? data["value"] : json() }, { "ok", ok } };
			g_ui->PanelSettingResult(kModule, res.dump().c_str());
			return;
			}
			if (kind == "set") {
			const std::string key = data.value("key", std::string{});
			bool ok = false;
				const auto els = ElementList();
				const bool element = key.starts_with("elw.") && std::any_of(els.begin(), els.end(), [&](const ElementInfo& e) { return key.substr(4) == e.key; });
				const bool edge = key == "card.edge1" || key == "card.edge2";
				const bool weight = key.starts_with("kw.") && KinkFromKey(std::string_view(key).substr(3)) >= 0;
				const bool known = weight || key == "rel.game" || key == "kink.write_sa" || key == "kink.bio" || key == "kink.random" ||
				                   key == "kink.max" || key == "kink.random_sa" || element || edge || key == "card.on" || key == "card.facts" ||
				                   key == "card.flavor" || key == "card.quiet" || key == "card.draw" || key == "turn.on" || key == "turn.silence" || key == "turn.player_llm" ||
				                   key == "turn.closing" || key == "turn.onlooker_every" || key == "dt.on" || key == "card.style" || key == "turn.steer" ||
			                   key == "turn.mute_ostimnet" || key == "turn.snsl_quiet" ||   // S477
			                   key == "turn.events" || key == "turn.phases" || key == "turn.narrate" || key == "turn.narrate_every" || key == "turn.conductor" ||   // S478
			                   key == "bio.check" || key == "ledger.read" ||   // S540
			                   key == "bio.rel" ||   // S479 (S481: the nudge and mirror rows are gone)
			                   key == "dyn.rapist" || key == "dyn.lovers" || key == "dyn.lovers_after" ||   // S480
			                   (key.starts_with("appr.") && key != "appr.from.player" && key != "appr.to.player" && key != "appr.pair" && key != "appr.genderver") || key.starts_with("aggr.") ||
			                   key == "behav.random" || key == "behav.max" || key == "orient.random" || key.starts_with("orient.w.") || key == "card.nature" ||
			                   key == "maras.read" || key == "maras.grace" || key == "maras.cuckold_allows" || key == "maras.ask_catch";   // S494m   // S494k   // S494g   // S484 (DT-6a); S486: appr.pc in its place
				if (known && data.contains("value")) {
					const float most = weight ? 20.0f : key == "kink.max" ? 4.0f : element || edge ? 100.0f : key == "turn.silence" ? 30.0f : key == "turn.onlooker_every" ? 10.0f : key == "turn.narrate_every" ? 12.0f : key == "dyn.lovers_after" ? 20.0f : key == "turn.narrate" ? 2.0f :
					                  key == "appr.arousal" ? 100.0f : key == "appr.poll" ? 120.0f : key == "appr.radius" ? 50.0f : key == "appr.cooldown" ? 120.0f :
					                  key == "appr.attempts" ? 5.0f : key == "appr.reply" ? 30.0f : key == "appr.fw" ? 2.0f :
					                  key == "appr.max" ? 3.0f : key == "appr.gap" ? 60.0f : key == "appr.fromcool" ? 120.0f : key == "appr.pc" ? 2.0f :
					                  key == "appr.pairing" ? 14.0f : key == "appr.difficulty" ? 4.0f : key == "appr.seducelines" ? 10.0f :
					                  key == "aggr.arousal" ? 100.0f : key == "aggr.cooldown" ? 240.0f : key == "aggr.public" ? 2.0f : key == "appr.samesex" ? 1.0f : key == "behav.max" ? 4.0f :
					                  key.starts_with("orient.w.") ? 100.0f : key == "maras.grace" ? 30.0f : 1.0f;   // S484; S486; S494; S494g; S494i; S494k; S494m
					auto v = data["value"];
					if (key == "appr.pairing" && v.is_string()) v = std::atoi(v.get<std::string>().c_str());   // S544: the page's pair rows send text
					if (v.is_boolean()) { SetSetting(key, v.get<bool>() ? 1.0f : 0.0f); ok = true; }
					else if (v.is_number()) { SetSetting(key, std::clamp(std::round(v.get<float>()), 0.0f, most)); ok = true; }
				}
				SKSE::log::info("{} setting {} -> {}", kTag, key, ok ? std::format("{}", Setting(key)) : std::string("refused"));
				if (ok && (key == "bio.rel" || key == "dt.on" || key == "maras.read")) BioRebuildAll("setting");   // S494m: MARAS owns the bio of its pairs   // S479: the bio lines follow their switches
				json res{ { "key", key }, { "value", data.contains("value") ? data["value"] : json() }, { "ok", ok } };
				if (!ok) res["reason"] = "unknown setting";
				g_ui->PanelSettingResult(kModule, res.dump().c_str());
				return;
			}
			if (kind == "req") {
				if (section == "settings") {
					g_ui->PanelPush(kModule, SettingsJson().c_str());
					return;
				}
				if (const auto tab = data.value("tab", std::string{}); tab == "kinks" || tab == "behav" || tab == "rels" || tab == "card" || tab == "cues" || tab == "custom" || tab == "appr") g_tab = tab;
				g_apprStatus.clear();
				g_cue.clear();
				g_kink.clear();
				g_open = true;
				if (g_tab == "kinks" || g_tab == "behav") {
					if (auto* h = Holder(a_target)) {
						KinksRead(h->GetFormID(), "panel");   // the answer refreshes the tab
						OrientationAskSexLab(h);              // S494k
					}
				}
				WorldForget();   // S575: a child may have come into the world since
				g_flow.step = Step::List; g_flow.cat = -1;   // a fresh look at the section starts at the list
				g_flow.status.clear();
				g_ui->PanelPush(kModule, Current(a_target).c_str());
				return;
			}
			if (kind == "act") {
				const std::string pick = (!j.is_discarded() && j.contains("pick") && j["pick"].is_string()) ? j["pick"].get<std::string>() :
				                         data.value("pick", std::string{});
				try {
					const std::string text = data.contains("text") && data["text"].is_string() ? data["text"].get<std::string>() :
					                         (!j.is_discarded() && j.contains("text") && j["text"].is_string()) ? j["text"].get<std::string>() : std::string{};
					DoAct(pick, text, a_target);
				} catch (...) {
					SKSE::log::warn("{} panel act '{}' failed", kTag, pick);
					g_flow.step = Step::List;
				}
				g_ui->PanelPush(kModule, Current(a_target).c_str());
			}
		}
	}

	void PanelRefresh(std::uint32_t a_actor)
	{
		if (g_ui && g_open && (g_tab == "kinks" || g_tab == "behav") && g_flow.holder == a_actor) g_ui->PanelPush(kModule, Current(a_actor).c_str());
	}

	void PanelInit()
	{
		g_ui = DeDUI::RequestApi2();
		SKSE::log::info("{} DeD panel API: {}{}", kTag, g_ui ? "found" : "missing (DeDService absent or older)",
			g_ui && g_ui->IsModuleInstalled ? (g_ui->IsModuleInstalled(kModule) ? ", module installed" : ", descriptor dirtytalk.json NOT found") : "");
	}

	void PanelAttach()
	{
		if (g_ui) {
			const bool ok = g_ui->SetPanelHandler(kModule, &OnPanel, nullptr);
			SKSE::log::info("{} panel handler set: {}", kTag, ok);
		}
	}
}
