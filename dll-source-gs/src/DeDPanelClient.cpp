#include "Utf8Safe.h"   // S380 A2
#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>
#include "DeDPanelClient.h"
#include "DeDUI_API.h"   // DeDService UI host contract (dll-source-ded/include)
#include <algorithm>
#include <atomic>
#include <functional>
#include <string_view>
#include <filesystem>
#include <fstream>
#include <string>
#include <chrono>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>   // vendored header-only, external/nlohmann (MIT)

static const DeDUI::Api1* s_ui = nullptr;
static std::atomic<bool>  s_handlerSet{ false };
static std::atomic<bool>  s_open{ false };
static std::atomic<bool>  s_watchMovement{ false };
static thread_local bool  t_inUICallback = false;   // true while a DeDService handler runs (game thread)

// ---- Magelight Phase 2 leg 4: the GS Poses section of the combined DeD panel ----
// (docs/specs/magelight-phase2-spec.md 5.3 and 16). With DeDService's panel available, the pose grid opens as
// the panel's GS section; picks reuse the grid's strings ("GS<n>|desc|category", STOP_POSE, OVERDRIVE_TOGGLE,
// MUSE_TOGGLE, "" = cancel) on the same SNAnimGS_PoseSelected ModEvent, so the controller is untouched.
static const DeDUI::Api2* s_ui2 = nullptr;
static std::atomic<bool>  s_panelHandlerSet{ false };
static bool               s_session = false;     // a GS section is (or was) showing in this panel opening
static std::string        s_lastTab;             // last pose category shown
struct PoseCat { std::string id, name; std::vector<nlohmann::json> poses; };
static std::vector<PoseCat> s_cats;              // from the grid's own poses.js (one source of truth)
static bool               s_catsLoaded = false;
// Leg 5: Sheogorath / Sanguine as on/off switches. The state lives in Papyrus (StorageUtil GSAnim.Overdrive /
// GSAnim.Muse, global); read back through a static VM call, and flipped optimistically on a switch.
static std::atomic<bool>  s_overdrive{ false };
static std::atomic<bool>  s_muse{ false };
static bool               s_showing = false;       // the GS section is the one on screen
static std::uint32_t      s_showTarget = 0;
void GSPanelRepush();                              // below; re-sends the section while it shows

// This module's descriptor (Magelight/DeD/modules/gs-poses.json) and view.
static constexpr const char* kModuleId = "gs-poses";
static constexpr const char* kGridView = "grid";
// Named SKSE mod events the controller listens for (no form lookup needed).
static constexpr const char* kPoseModEvent = "SNAnimGS_PoseSelected";
static constexpr const char* kStopModEvent = "SNAnimGS_StopPose";

// Inside a DeDService handler we are already on the game thread, and SKSE AddTask from there can
// hang on Skyrim VR (Magelight threading contract) - run inline. Elsewhere keep the AddTask hop.
template <class F>
static void RunGameTask(F&& f) {
    if (t_inUICallback) f();
    else SKSE::GetTaskInterface()->AddTask(std::forward<F>(f));
}

static void SendNamedModEvent(const char* name, const std::string& strArg) {
    auto* source = SKSE::GetModCallbackEventSource();
    if (!source) return;
    SKSE::ModCallbackEvent ev{};
    ev.eventName = RE::BSFixedString(name);
    ev.strArg    = RE::BSFixedString(strArg.c_str());
    ev.numArg    = 0.0f;
    ev.sender    = nullptr;
    source->SendEvent(&ev);
}

static constexpr const char* kRingView = "ring";   // S438: the pose ring
static void EnsureRingSink();                      // S438, defined with the ring below

// Game thread (DeDService delivers picks via Magelight PostGameTask).
static void OnUIPick(const char*, const char* view, const char*, const char* payload, void*) {
    t_inUICallback = true;
    if (view && std::string_view(view) == kRingView) DeDPanelClient::OnRingPick(payload ? payload : "");
    else DeDPanelClient::OnJSChoice(payload ? payload : "");
    t_inUICallback = false;
}

// Game thread. The player left the grid without a pick (Escape / toggle key / refusal / load failure).
static void OnUIClosed(const char*, const char* view, DeDUI::CloseReason reason, void*) {
    if (view && std::string_view(view) == kRingView) {
        SKSE::log::info("[SNAnimGS][RING] ring closed by the host (reason {}) - no pose (S438).", static_cast<int>(reason));
        DeDPanelClient::OnRingClosed();
        return;
    }
    SKSE::log::info("[SNAnimGS][UI] grid closed without a pick (reason {}) - cancel.", static_cast<int>(reason));
    t_inUICallback = true;
    DeDPanelClient::CancelMenu();
    t_inUICallback = false;
}

// Lazy: DeDService builds its views at kDataLoaded, which may run after ours.
static bool EnsureUI() noexcept {
    if (!s_ui) s_ui = DeDUI::RequestApi1();
    if (!s_ui || !s_ui->IsAvailable()) return false;
    if (!s_handlerSet.load()) {
        if (!s_ui->SetHandler(kModuleId, &OnUIPick, &OnUIClosed, nullptr)) {
            SKSE::log::error("[SNAnimGS][UI] SetHandler refused - module '{}' not installed (descriptor missing?).", kModuleId);
            return false;
        }
        s_handlerSet = true;
        SKSE::log::info("[SNAnimGS][UI] DeDService UI ready - pick/close handlers registered.");
    }
    return true;
}

static RE::Actor* CrosshairActor() {
    auto* pick = RE::CrosshairPickData::GetSingleton();
    if (!pick) return nullptr;
    const std::size_t idx = REL::Module::IsVR() ? static_cast<std::size_t>(RE::VR_DEVICE::kHeadset) : 0;
    // S378: a disabled, deleted or unloaded actor (still in the cell) is never a target
    const auto usable = [](RE::Actor* a) { return a && !a->IsDisabled() && !a->IsDeleted() && a->Is3DLoaded(); };
    if (auto ref = pick->targetActor[idx].get()) { if (auto* a = skyrim_cast<RE::Actor*>(ref.get()); usable(a)) return a; }
    if (auto ref = pick->target[idx].get()) { if (auto* a = skyrim_cast<RE::Actor*>(ref.get()); usable(a)) return a; }
    return nullptr;
}

// The grid's poses.js ("window.GS_POSES = {...};", strict JSON inside) next to the old grid page.
static void LoadPoses() {
    if (s_catsLoaded) return;
    s_catsLoaded = true;
    wchar_t exe[MAX_PATH]{};
    ::GetModuleFileNameW(nullptr, exe, MAX_PATH);
    const auto path = std::filesystem::path(exe).parent_path() / L"Data" / L"Magelight" / L"DeD" / L"views" / L"gs-poses" / L"grid" / L"poses.js";
    try {
        std::ifstream in(path, std::ios::binary);
        const std::string t((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        const auto at = t.find("GS_POSES");
        const auto a  = at == std::string::npos ? std::string::npos : t.find('{', at);
        const auto b  = t.rfind('}');
        if (a == std::string::npos || b == std::string::npos || b < a) throw std::runtime_error("no GS_POSES object");
        const auto j = nlohmann::json::parse(t.substr(a, b - a + 1));
        for (const auto& c : j.at("categories")) {
            PoseCat pc{ c.value("id", std::string{}), c.value("name", std::string{}), {} };
            for (const auto& p : c.value("poses", nlohmann::json::array())) pc.poses.push_back(p);
            if (!pc.id.empty()) s_cats.push_back(std::move(pc));
        }
        SKSE::log::info("[SNAnimGS][PANEL] poses loaded: {} categories from {}.", s_cats.size(), path.string());
    } catch (const std::exception& e) {
        SKSE::log::error("[SNAnimGS][PANEL] poses.js unreadable ({}): {}", path.string(), e.what());
    }
}

class IntReply final : public RE::BSScript::IStackCallbackFunctor {
public:
    explicit IntReply(std::atomic<bool>* a_flag) : flag(a_flag) {}
    void operator()(RE::BSScript::Variable a_result) override {
        const bool on = a_result.IsInt() && a_result.GetSInt() == 1;
        const bool was = flag->exchange(on);
        if (was != on) {
            SKSE::GetTaskInterface()->AddTask([]() { GSPanelRepush(); });
        }
    }
    void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&) override {}
private:
    std::atomic<bool>* flag;
};

// Ask Papyrus for the two mode flags; a reply that changes a flag re-pushes the section.
static void ReadModes() {
    auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
    if (!vm) return;
    const std::pair<const char*, std::atomic<bool>*> keys[] = { { "GSAnim.Overdrive", &s_overdrive }, { "GSAnim.Muse", &s_muse } };
    for (const auto& [key, flag] : keys) {
        auto* args = RE::MakeFunctionArguments(static_cast<RE::TESForm*>(nullptr), RE::BSFixedString(key), static_cast<std::int32_t>(0));
        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb(new IntReply(flag));
        vm->DispatchStaticCall(RE::BSFixedString("StorageUtil"), RE::BSFixedString("GetIntValue"), args, cb);
        delete args;
    }
}

static std::string SectionJson(std::uint32_t targetFormID) {
    LoadPoses();
    using nlohmann::json;
    const PoseCat* cur = nullptr;
    for (const auto& c : s_cats) { if (c.id == s_lastTab) cur = &c; }
    if (!cur && !s_cats.empty()) { cur = &s_cats.front(); s_lastTab = cur->id; }
    json tabs = json::array(), items = json::array();
    for (const auto& c : s_cats) tabs.push_back({ { "id", c.id }, { "label", c.name }, { "count", c.poses.size() } });
    if (cur) {
        for (const auto& p : cur->poses) {
            const auto e = p.value("e", std::string{});
            const auto d = p.value("d", std::string{});
            items.push_back({ { "id", e }, { "label", d.empty() ? e : d }, { "number", p.value("n", 0) },
                { "pick", e + (d.empty() ? "" : "|" + d) + "|" + cur->id } });
        }
    }
    auto* tgt = targetFormID ? RE::TESForm::LookupByID<RE::Actor>(targetFormID) : nullptr;
    json header{ { "eyebrow", "Pose" }, { "name", tgt ? tgt->GetDisplayFullName() : "Yourself" } };
    json footer = json::array({
        { { "id", "STOP_POSE" }, { "kind", "button" }, { "label", "Stop Pose" } },
        // S472: tips = the hover text (drafts, register 152)
        { { "id", "OVERDRIVE_SWITCH" }, { "kind", "toggle" }, { "label", "Sheogorath Mode" }, { "on", s_overdrive.load() }, { "stay", true },
          { "tip", "Temporary mode: nearby NPCs keep striking GS poses, several at once, and find reasons in Sheogorath's spirit - the madder the better. Time between poses and the narration after are in settings. Turns itself off after an hour. Best in a crowd. Silly by design." } },
        { { "id", "MUSE_SWITCH" }, { "kind", "toggle" }, { "label", "Sanguine Mode" }, { "on", s_muse.load() }, { "stay", true },
          { "tip", "Temporary mode: every so often a nearby NPC strikes a GS pose the AI picks for them, with a reason in Sanguine's spirit - revelry and indulgence. Time between poses and the narration after are in settings. Turns itself off after an hour. Best in a crowd." } } });
    json out{ { "module", kModuleId }, { "section", "main" }, { "tab", s_lastTab }, { "layout", "plates" },
        { "tabs", tabs }, { "items", items }, { "header", header }, { "footer", footer } };
    if (s_cats.empty()) out["notice"] = { { "title", "No poses" }, { "text", "poses.js could not be read" } };
    return utf8safe::Dump(out);
}

// Ask the controller to capture the panel's target the way OpenSelector captures the crosshair.
static void CaptureTarget(std::uint32_t targetFormID) {
    auto* vm      = RE::BSScript::Internal::VirtualMachine::GetSingleton();
    auto* handler = RE::TESDataHandler::GetSingleton();
    auto* quest   = handler ? handler->LookupForm<RE::TESQuest>(0x000D61, "SkyrimNet_AnimationsGS.esp") : nullptr;
    if (!vm || !quest) { SKSE::log::error("[SNAnimGS][PANEL] capture: VM or controller quest unavailable."); return; }
    auto* policy = vm->GetObjectHandlePolicy();
    const RE::VMHandle handle = policy->GetHandleForObject(RE::FormType::Quest, quest);
    if (handle == policy->EmptyHandle()) { SKSE::log::error("[SNAnimGS][PANEL] capture: VM handle invalid."); return; }
    auto* tgt  = targetFormID ? RE::TESForm::LookupByID<RE::Actor>(targetFormID) : nullptr;
    auto* args = RE::MakeFunctionArguments(static_cast<RE::Actor*>(tgt));
    RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
    vm->DispatchMethodCall(handle, RE::BSFixedString("SkyrimNet_AnimationsGS"), RE::BSFixedString("PanelSession"), args, cb);
    delete args;
}

// Game thread (DeDService PanelFn).
static void OnPanel(const char*, const char* kind, const char* json, std::uint32_t targetFormID, void*) {
    const std::string k = kind ? kind : "";
    nlohmann::json msg = nlohmann::json::parse(json ? json : "{}", nullptr, false);
    if (msg.is_discarded()) msg = nlohmann::json::object();
    const auto data = msg.value("data", nlohmann::json::object());
    t_inUICallback = true;
    if (k == "req") {
        if (data.value("section", std::string{ "main" }) == "settings") {
            s_ui2->PanelPush(kModuleId, R"({"module":"gs-poses","section":"settings","settings":[]})");   // Phase 3 fills this
        } else {
            if (!s_session) {
                // Opened by DeDService's routing, not the GS power: capture the panel's target first.
                s_session = true;
                SKSE::log::info("[SNAnimGS][PANEL] GS section opened by the panel (target 0x{:08X}) - capturing.", targetFormID);
                CaptureTarget(targetFormID);
            }
            const auto tab = data.value("tab", std::string{});
            if (!tab.empty()) s_lastTab = tab;
            s_showing = true;
            s_showTarget = targetFormID;
            const auto j = SectionJson(targetFormID);
            s_ui2->PanelPush(kModuleId, j.c_str());
            ReadModes();   // the switches show Papyrus' real state (a change re-pushes)
        }
    } else if (k == "act") {
        const auto pick = data.value("pick", std::string{});
        if (pick == "OVERDRIVE_SWITCH" || pick == "MUSE_SWITCH") {
            // Stay-open switch: flip at once, tell the controller, then confirm from Papyrus a moment later.
            auto& flag = pick == "OVERDRIVE_SWITCH" ? s_overdrive : s_muse;
            flag = !flag.load();
            SKSE::log::info("[SNAnimGS][PANEL] switch '{}' -> {} (panel stays open).", pick, flag.load() ? "on" : "off");
            SendNamedModEvent(kPoseModEvent, pick);
            GSPanelRepush();
            std::thread([]() {
                std::this_thread::sleep_for(std::chrono::milliseconds(1500));
                SKSE::GetTaskInterface()->AddTask([]() { if (s_showing) ReadModes(); });
            }).detach();
            t_inUICallback = false;
            return;
        }
        SKSE::log::info("[SNAnimGS][PANEL] pick '{}'.", pick);
        s_showing = false;
        s_session = false;
        s_watchMovement = !pick.empty();
        SendNamedModEvent(kPoseModEvent, pick);
    } else if (k == "closed") {
        s_showing = false;
        if (s_session) {
            SKSE::log::info("[SNAnimGS][PANEL] panel closed without a pose - cancel (clears the capture).");
            s_session = false;
            SendNamedModEvent(kPoseModEvent, "");
        }
    }
    t_inUICallback = false;
}

// Re-send the GS section while it is on screen (switch flipped, or Papyrus' state differed). Game thread.
void GSPanelRepush() {
    if (!s_showing || !s_ui2) return;
    const auto j = SectionJson(s_showTarget);
    s_ui2->PanelPush(kModuleId, j.c_str());
}

static bool PanelReady() noexcept {
    if (!EnsureUI()) return false;
    if (!s_ui2) s_ui2 = DeDUI::RequestApi2();
    if (!s_ui2 || !s_ui2->PanelAvailable()) return false;
    if (!s_panelHandlerSet.load()) {
        if (!s_ui2->SetPanelHandler(kModuleId, &OnPanel, nullptr)) return false;
        s_panelHandlerSet = true;
        SKSE::log::info("[SNAnimGS][PANEL] combined panel available - the pose grid opens as the panel's GS section.");
    }
    return true;
}

// S320 fix (REV-193 dogfood): the GS handler used to be set only when the old pose power opened the grid; the
// panel can route to GS (rail, last place, GS-only installs) before that ever happens, so set it on every load.
void DeDPanelClient::PanelInit() noexcept {
    if (!PanelReady()) SKSE::log::warn("[SNAnimGS][PANEL] game loaded: the combined panel is not available - GS handler not set.");
    EnsureRingSink();     // S438
    ReadRingConfig();     // S438: the Pose ring key + the gender policy of this save
}

void DeDPanelClient::RequestAPI() noexcept {
    s_ui = DeDUI::RequestApi1();
    SKSE::log::info("[SNAnimGS][UI] DeDService UI API {}.", s_ui ? "found" : "NOT found (DeDService.dll absent or older) - pose grid unavailable");
}

void DeDPanelClient::CreatePoseView() noexcept {
    SKSE::log::info("[SNAnimGS][UI] pose grid is hosted by DeDService ({}).", EnsureUI() ? "ready" : "not ready yet - resolved on first use");
}

bool DeDPanelClient::IsAvailable() noexcept { return EnsureUI(); }
bool DeDPanelClient::IsMenuOpen() noexcept  { return s_open.load(); }

void DeDPanelClient::OpenPoseGrid() noexcept {
    if (!EnsureUI()) {
        SKSE::log::error("[SNAnimGS] OpenPoseGrid: UI unavailable.");
        return;
    }
    if (PanelReady()) {
        // The GS power: the controller already captured the crosshair NPC (OpenSelector).
        s_session = true;
        s_watchMovement = false;
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* tgt = CrosshairActor();
        if (tgt == player) tgt = nullptr;
        if (!s_ui2->OpenPanelAt(kModuleId, s_lastTab.c_str(), "interact", player ? player->GetFormID() : 0, tgt ? tgt->GetFormID() : 0, true)) {
            SKSE::log::warn("[SNAnimGS][PANEL] the panel did not open (busy cursor?) - cancelling.");
            s_session = false;
            SendNamedModEvent(kPoseModEvent, "");
        }
        return;
    }
    s_open = true;
    s_watchMovement = false;   // browsing the grid, not posing yet
    // Pause while choosing.
    if (!s_ui->OpenView(kModuleId, kGridView, "window.gsanim_open()", DeDUI::kOpenFocus | DeDUI::kOpenPause)) {
        SKSE::log::warn("[SNAnimGS][UI] OpenPoseGrid: not opened (another mod holds the cursor?) - cancelling.");
        CancelMenu();
        return;
    }
    SKSE::log::info("[SNAnimGS] Pose grid opened.");
}

void DeDPanelClient::ClosePoseGrid() noexcept {
    if (!s_open.load()) return;
    s_open = false;
    if (s_ui) s_ui->CloseView(kModuleId, kGridView);
}

void DeDPanelClient::CancelMenu() noexcept {
    if (!s_open.load()) return;
    OnJSChoice("");  // cancel -> empty selection
}

void DeDPanelClient::OnJSChoice(const char* value) noexcept {
    // A pick with the grid already closed is a late duplicate (the page's Escape cancel racing a
    // host-side close that already cancelled): drop it rather than send a second pose event.
    if (!s_open.load()) {
        SKSE::log::info("[SNAnimGS][UI] late pick '{}' ignored - grid not open.", value ? value : "");
        return;
    }
    if (s_ui) s_ui->CloseView(kModuleId, kGridView);   // releases UI mode + hides; no close callback follows
    s_open = false;

    const std::string pose = value ? value : "";
    s_watchMovement = !pose.empty();   // a real pose was picked -> watch for movement to end it
    SKSE::log::info("[SNAnimGS] OnJSChoice: pose='{}'", pose);

    // Fire the named ModEvent on the main thread. The controller's
    // RegisterForModEvent("SNAnimGS_PoseSelected", "OnPoseSelected") receives it.
    RunGameTask([pose]() { SendNamedModEvent(kPoseModEvent, pose); });
}

bool DeDPanelClient::IsWatchingMovement() noexcept { return s_watchMovement.load(); }

void DeDPanelClient::StopPoseFromMovement() noexcept {
    if (!s_watchMovement.exchange(false)) return;   // fire once
    SKSE::log::info("[SNAnimGS] player moved -> stopping pose");
    SKSE::GetTaskInterface()->AddTask([]() { SendNamedModEvent(kStopModEvent, ""); });
}

// ============================================================================
// S438: THE POSE RING. The Pose ring key opens view "ring" on step 1 (who: the crosshair actor first, You, then
// the people nearby, at most 8); the key again (or a click) confirms the slice under the cursor: who -> what kind
// -> which one. The page holds the steps; the DLL sends everything at open and gets one pick back, which goes to
// the controller's RingPick(target, "GS<n>|desc|category") - the grid's own pick path from there on.
// ============================================================================
static constexpr const char*  kRingConfigEvent = "SNAnimGS_RingConfig";
static constexpr float        kRingRadius      = 2048.0f;   // about 30 m, the panel's picker range
static constexpr std::size_t  kRingMax         = 8;         // slices on step 1, You included
static std::atomic<std::int32_t> s_ringKey{ -1 };
static std::atomic<std::int32_t> s_genderPolicy{ 0 };
static std::atomic<bool>         s_ringOpen{ false };
static std::vector<RE::FormID>   s_ringIds;                 // per step-1 slice; 0 = the player

class IntCall final : public RE::BSScript::IStackCallbackFunctor {
public:
    explicit IntCall(std::int32_t a_def, std::function<void(std::int32_t)> a_fn) : def(a_def), fn(std::move(a_fn)) {}
    void operator()(RE::BSScript::Variable a_result) override { fn(a_result.IsInt() ? a_result.GetSInt() : def); }
    void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&) override {}
private:
    std::int32_t def;
    std::function<void(std::int32_t)> fn;
};

static void ReadStorageInt(const char* key, std::int32_t def, std::function<void(std::int32_t)> fn) {
    auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
    if (!vm) return;
    auto* args = RE::MakeFunctionArguments(static_cast<RE::TESForm*>(nullptr), RE::BSFixedString(key), static_cast<std::int32_t>(def));
    RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb(new IntCall(def, std::move(fn)));
    vm->DispatchStaticCall(RE::BSFixedString("StorageUtil"), RE::BSFixedString("GetIntValue"), args, cb);
    delete args;
}

void DeDPanelClient::ReadRingConfig() noexcept {
    ReadStorageInt("DeD.Key.PoseRing", -1, [](std::int32_t v) {
        const auto was = s_ringKey.exchange(v);
        SKSE::log::info("[SNAnimGS][RING] Pose ring key = {} (was {}) (S438).", v, was);
    });
    ReadStorageInt("GSAnim.GenderPolicy", 0, [](std::int32_t v) {
        s_genderPolicy = (v < 0 || v > 2) ? 0 : v;
        SKSE::log::info("[SNAnimGS][RING] gender policy = {} (S438).", s_genderPolicy.load());
    });
}

// The MCM sends SNAnimGS_RingConfig when the key or the gender policy changes.
struct RingConfigSink final : RE::BSTEventSink<SKSE::ModCallbackEvent> {
    RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent* a_event, RE::BSTEventSource<SKSE::ModCallbackEvent>*) override {
        if (a_event && a_event->eventName == kRingConfigEvent) {
            SKSE::GetTaskInterface()->AddTask([]() { DeDPanelClient::ReadRingConfig(); });
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};
static RingConfigSink s_ringSink;
static std::atomic<bool> s_ringSinkSet{ false };

static void EnsureRingSink() {
    if (s_ringSinkSet.exchange(true)) return;
    if (auto* src = SKSE::GetModCallbackEventSource()) src->AddEventSink(&s_ringSink);
}

// The same gate as the controller's _GenderAdmits / _VibeMaleOK (category id == vibe name): the categories this
// actor may NOT be posed in. The player is never gender-gated (the player path has no gate).
static bool MaleOK(const std::string& cat) {
    return cat == "stretch" || cat == "workout" || cat == "dance" || cat == "ground_idle" || cat == "plead";
}
static nlohmann::json DenyFor(RE::Actor* a) {
    auto out = nlohmann::json::array();
    if (!a) return out;
    const auto pol = s_genderPolicy.load();
    if (pol == 2) return out;
    auto* base = a->GetActorBase();
    const int sex = base ? static_cast<int>(base->GetSex()) : -1;
    if (sex == 1) return out;   // female
    for (const auto& c : s_cats) {
        if (!(pol == 1 && sex == 0 && MaleOK(c.id))) out.push_back(c.id);
    }
    return out;
}

static bool RingCandidate(RE::Actor* a) {
    return a && !a->IsPlayerRef() && !a->IsDisabled() && !a->IsDeleted() && a->Is3DLoaded() && !a->IsDead()
        && !a->IsChild() && !a->IsInCombat() && a->HasKeywordString("ActorTypeNPC");
}

static bool OpenRing() {
    auto* ui = RE::UI::GetSingleton();
    if (!ui || ui->GameIsPaused() || ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME) || ui->IsMenuOpen(RE::Console::MENU_NAME)
        || s_open.load() || s_showing) {
        SKSE::log::info("[SNAnimGS][RING] key pressed - not now (a menu is open) (S438).");
        return false;
    }
    if (!EnsureUI()) {
        SKSE::log::warn("[SNAnimGS][RING] key pressed - UI unavailable (S438).");
        return false;
    }
    LoadPoses();
    auto* player = RE::PlayerCharacter::GetSingleton();
    if (!player || s_cats.empty()) return false;

    // Step 1: the crosshair actor first (the top slice), then You, then the nearest others.
    std::vector<RE::Actor*> who;
    auto* aimed = CrosshairActor();
    if (!RingCandidate(aimed)) aimed = nullptr;
    if (aimed) who.push_back(aimed);
    who.push_back(nullptr);   // You
    std::vector<std::pair<float, RE::Actor*>> nearby;
    if (auto* pl = RE::ProcessLists::GetSingleton()) {
        const auto origin = player->GetPosition();
        for (auto& h : pl->highActorHandles) {
            auto  ptr = h.get();
            auto* a   = ptr.get();
            if (!RingCandidate(a) || a == aimed) continue;
            const float d = a->GetPosition().GetDistance(origin);
            if (d <= kRingRadius) nearby.emplace_back(d, a);
        }
    }
    std::sort(nearby.begin(), nearby.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
    for (const auto& [d, a] : nearby) { if (who.size() >= kRingMax) break; who.push_back(a); }

    using nlohmann::json;
    json targets = json::array(), cats = json::array();
    std::vector<RE::FormID> ids;
    for (auto* a : who) {
        ids.push_back(a ? a->GetFormID() : 0);
        if (a) targets.push_back({ { "label", a->GetDisplayFullName() }, { "deny", DenyFor(a) } });
        else   targets.push_back({ { "label", "You" }, { "you", true }, { "deny", json::array() } });
    }
    for (const auto& c : s_cats) {
        json poses = json::array();
        for (const auto& p : c.poses) {
            const auto e = p.value("e", std::string{});
            const auto d = p.value("d", std::string{});
            if (e.empty()) continue;
            poses.push_back({ { "label", d.empty() ? e : d }, { "pick", e + (d.empty() ? "" : "|" + d) + "|" + c.id } });
        }
        cats.push_back({ { "id", c.id }, { "label", c.name }, { "poses", poses } });
    }
    const auto script = "window.gsring_open(" + utf8safe::Dump(json{ { "targets", targets }, { "cats", cats } }) + ")";
    s_ringIds  = ids;
    s_ringOpen = true;
    if (!s_ui->OpenView(kModuleId, kRingView, script.c_str(), DeDUI::kOpenFocus | DeDUI::kOpenPause)) {
        s_ringOpen = false;
        SKSE::log::warn("[SNAnimGS][RING] OpenView {}.{} failed (descriptor older than S438, or the cursor is held) (S438).", kModuleId, kRingView);
        return false;
    }
    SKSE::log::info("[SNAnimGS][RING] opened: {} on step 1 (aimed: {}), policy {} (S438).",
        who.size(), aimed ? aimed->GetDisplayFullName() : "none", s_genderPolicy.load());
    return true;
}

bool DeDPanelClient::HandleRingKey(std::uint32_t code) noexcept {
    const auto key = s_ringKey.load();
    if (key <= 0 || code != static_cast<std::uint32_t>(key)) return false;
    if (s_ringOpen.load()) {
        SKSE::log::info("[SNAnimGS][RING] key pressed - confirm the slice under the cursor (S438).");
        if (!s_ui || !s_ui->InvokeView(kModuleId, kRingView, "window.gsring_press && window.gsring_press()")) {
            SKSE::log::warn("[SNAnimGS][RING] InvokeView failed - closing the ring (S438).");
            s_ringOpen = false;
            if (s_ui) s_ui->CloseView(kModuleId, kRingView);
        }
        return true;
    }
    return OpenRing();
}

bool DeDPanelClient::IsRingOpen() noexcept { return s_ringOpen.load(); }

void DeDPanelClient::OnRingClosed() noexcept { s_ringOpen = false; }

// Ask the controller to play the pick on the chosen target (None = the player).
static void DispatchRingPick(RE::Actor* tgt, const std::string& pose) {
    auto* vm      = RE::BSScript::Internal::VirtualMachine::GetSingleton();
    auto* handler = RE::TESDataHandler::GetSingleton();
    auto* quest   = handler ? handler->LookupForm<RE::TESQuest>(0x000D61, "SkyrimNet_AnimationsGS.esp") : nullptr;
    if (!vm || !quest) { SKSE::log::error("[SNAnimGS][RING] pick: VM or controller quest unavailable (S438)."); return; }
    auto* policy = vm->GetObjectHandlePolicy();
    const RE::VMHandle handle = policy->GetHandleForObject(RE::FormType::Quest, quest);
    if (handle == policy->EmptyHandle()) { SKSE::log::error("[SNAnimGS][RING] pick: VM handle invalid (S438)."); return; }
    auto* args = RE::MakeFunctionArguments(static_cast<RE::Actor*>(tgt), RE::BSFixedString(pose.c_str()));
    RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
    vm->DispatchMethodCall(handle, RE::BSFixedString("SkyrimNet_AnimationsGS"), RE::BSFixedString("RingPick"), args, cb);
    delete args;
}

// Game thread (DeDService pick handler).
void DeDPanelClient::OnRingPick(const std::string& pick) noexcept {
    const bool wasOpen = s_ringOpen.exchange(false);
    if (s_ui) s_ui->CloseView(kModuleId, kRingView);
    if (!wasOpen) {
        SKSE::log::info("[SNAnimGS][RING] late pick '{}' ignored (S438).", pick);
        return;
    }
    const auto bar = pick.find('|');
    if (bar == std::string::npos || bar == 0 || pick[0] < '0' || pick[0] > '9') {
        SKSE::log::info("[SNAnimGS][RING] pick '{}' - cancelled, no pose (S438).", pick);
        return;
    }
    const auto i = static_cast<std::size_t>(std::atoi(pick.substr(0, bar).c_str()));
    if (i >= s_ringIds.size()) {
        SKSE::log::warn("[SNAnimGS][RING] pick '{}' - no such slice (S438).", pick);
        return;
    }
    const auto id   = s_ringIds[i];
    auto*      tgt  = id ? RE::TESForm::LookupByID<RE::Actor>(id) : nullptr;
    const auto pose = pick.substr(bar + 1);
    if (id && !tgt) {
        SKSE::log::warn("[SNAnimGS][RING] pick '{}' - the actor is gone (S438).", pick);
        return;
    }
    s_watchMovement = (id == 0);   // the player's own pose ends when they move
    SKSE::log::info("[SNAnimGS][RING] pick '{}' -> {} (S438).", pose, tgt ? tgt->GetDisplayFullName() : "the player");
    DispatchRingPick(tgt, pose);
}
