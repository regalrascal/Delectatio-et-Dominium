// S487: the Baka interaction wheel - the GS pose ring's counterpart for Baka Interactions.
// The wheel key (DeD.Key.BakaWheel, set in the DeD MCM, unbound by default) opens view "wheel" (descriptor baka.json)
// on the crosshair target: step 1 what kind (Affection / Forced / Sexual, the panel's Interact tabs), step 2 which one.
// The key again or a click confirms the slice under the cursor; the centre or Escape goes back. The pick runs Papyrus
// _DispatchInteractActionWithActors(choice, player, target) - the interact menu's own dispatch, whose _Execute
// functions run Baka's full eligibility. Whatever the wheel is not for (no target, a creature, a downed or tied
// target, a fight, a sex scene) goes to Papyrus PowerPressed, Baka's own routing, exactly as the DeD power does.
// ASCII only.
#include "DeDPanelClient.h"
#include "DeDDowned_API.h"   // dll-source-ded/include

#include <format>
#include <functional>

namespace
{
    constexpr const char* kWheelView        = "wheel";
    constexpr const char* kWheelConfigEvent = "SNBaka_WheelConfig";
    constexpr const char* kWheelKeyStore    = "DeD.Key.BakaWheel";
    constexpr RE::FormID  kSexLabAnimatingFactionID = 0xE50F;

    std::atomic<std::int32_t> s_wheelKey{ -1 };

    class IntCall final : public RE::BSScript::IStackCallbackFunctor
    {
    public:
        IntCall(std::int32_t a_def, std::function<void(std::int32_t)> a_fn) : def(a_def), fn(std::move(a_fn)) {}
        void operator()(RE::BSScript::Variable a_result) override { fn(a_result.IsInt() ? a_result.GetSInt() : def); }
        void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&) override {}

    private:
        std::int32_t def;
        std::function<void(std::int32_t)> fn;
    };

    struct WheelConfigSink final : RE::BSTEventSink<SKSE::ModCallbackEvent>
    {
        RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent* a_event, RE::BSTEventSource<SKSE::ModCallbackEvent>*) override
        {
            if (a_event && a_event->eventName == kWheelConfigEvent)
                SKSE::GetTaskInterface()->AddTask([]() { DeDPanelClient::ReadWheelConfig(); });
            return RE::BSEventNotifyControl::kContinue;
        }
    };
    WheelConfigSink   s_wheelSink;
    std::atomic<bool> s_wheelSinkSet{ false };

    bool InSexScene(RE::Actor* a)
    {
        auto* dh = RE::TESDataHandler::GetSingleton();
        auto* f  = dh ? dh->LookupForm<RE::TESFaction>(kSexLabAnimatingFactionID, "SexLab.esm") : nullptr;
        return a && f && a->GetFactionRank(f, a->IsPlayerRef()) >= 0;
    }

    // Papyrus SkyrimNet_BakaIntegration.<fn>(<args>) on the Baka quest (0xD62).
    template <class... Args>
    bool CallBaka(const char* fn, Args... args)
    {
        auto* vm      = RE::BSScript::Internal::VirtualMachine::GetSingleton();
        auto* handler = RE::TESDataHandler::GetSingleton();
        auto* quest   = handler ? handler->LookupForm<RE::TESQuest>(0x000D62, "SkyrimNet_BakaIntegration.esp") : nullptr;
        if (!vm || !quest) {
            SKSE::log::error("[SNBaka][WHEEL] {}: VM or Baka quest unavailable (S487).", fn);
            return false;
        }
        auto* policy = vm->GetObjectHandlePolicy();
        const RE::VMHandle handle = policy->GetHandleForObject(RE::FormType::Quest, quest);
        if (handle == policy->EmptyHandle()) {
            SKSE::log::error("[SNBaka][WHEEL] {}: VM handle invalid (S487).", fn);
            return false;
        }
        auto* fa = RE::MakeFunctionArguments(std::forward<Args>(args)...);
        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
        vm->DispatchMethodCall(handle, RE::BSFixedString("SkyrimNet_BakaIntegration"), RE::BSFixedString(fn), fa, cb);
        delete fa;
        return true;
    }

    // Why the wheel hands this target to PowerPressed ("" = the wheel is for them).
    const char* NotForWheel(RE::Actor* player, RE::Actor* t)
    {
        if (InSexScene(player)) return "you are in a scene";
        if (!t) return "no target";
        if (t->IsDead() && !t->IsBleedingOut()) return "dead";
        if (!t->HasKeywordString("ActorTypeNPC")) return "creature";
        if (t->IsBleedingOut()) return "bleeding out";
        if (InSexScene(t)) return "target in a scene";
        if (t->IsInCombat() && t->IsHostileToActor(player)) return "hostile in a fight";
        if (const auto* dd = DeDDowned::RequestApi1(); dd && dd->apiVersion >= DeDDowned::kApiVersion1) {
            if (dd->IsPacified && dd->IsPacified(t->GetFormID())) return "downed / pacified / restrained";
        }
        return "";
    }
}

void DeDPanelClient::ReadWheelConfig() noexcept
{
    if (!s_wheelSinkSet.exchange(true)) {
        if (auto* src = SKSE::GetModCallbackEventSource()) src->AddEventSink(&s_wheelSink);
    }
    auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
    if (!vm) return;
    auto* args = RE::MakeFunctionArguments(static_cast<RE::TESForm*>(nullptr), RE::BSFixedString(kWheelKeyStore), std::int32_t{ -1 });
    RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb(new IntCall(-1, [](std::int32_t v) {
        const auto was = s_wheelKey.exchange(v);
        SKSE::log::info("[SNBaka][WHEEL] wheel key = {} (was {}) (S487).", v, was);
    }));
    vm->DispatchStaticCall(RE::BSFixedString("StorageUtil"), RE::BSFixedString("GetIntValue"), args, cb);
    delete args;
}

bool DeDPanelClient::HandleWheelKey(std::uint32_t code) noexcept
{
    const auto key = s_wheelKey.load();
    if (key <= 0 || code != static_cast<std::uint32_t>(key)) return false;

    if (s_wheelOpen.load()) {
        SKSE::log::info("[SNBaka][WHEEL] key pressed - confirm the slice under the cursor (S487).");
        if (!s_ui || !s_ui->InvokeView(kModuleId, kWheelView, "window.snbaka_wheel_press && window.snbaka_wheel_press()")) {
            SKSE::log::warn("[SNBaka][WHEEL] InvokeView failed - closing the wheel (S487).");
            s_wheelOpen = false;
            if (s_ui) s_ui->CloseView(kModuleId, kWheelView);
        }
        return true;
    }

    auto* ui = RE::UI::GetSingleton();
    if (!ui || ui->GameIsPaused() || ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME) || ui->IsMenuOpen(RE::Console::MENU_NAME)
        || IsMenuOpen() || s_ringOpen.load()) {
        SKSE::log::info("[SNBaka][WHEEL] key pressed - not now (a menu is open) (S487).");
        return false;
    }
    auto* player = RE::PlayerCharacter::GetSingleton();
    if (!player) return false;
    auto* target = GetInteractTarget();

    if (const char* why = NotForWheel(player, target); *why) {
        SKSE::log::info("[SNBaka][WHEEL] key pressed - {} -> PowerPressed, Baka's own routing (S487).", why);
        SKSE::GetTaskInterface()->AddTask([tid = target ? target->GetFormID() : 0]() {
            auto* pc = RE::PlayerCharacter::GetSingleton();
            auto* t  = tid ? RE::TESForm::LookupByID<RE::Actor>(tid) : nullptr;
            CallBaka("PowerPressed", static_cast<RE::Actor*>(pc), static_cast<RE::Actor*>(t));
        });
        return true;
    }

    if (!EnsureUI()) {
        SKSE::log::warn("[SNBaka][WHEEL] key pressed - UI unavailable (S487).");
        return false;
    }
    std::string name = target->GetDisplayFullName();
    std::string safe;
    for (const char c : name) {
        if (c == '"' || c == '\\') { safe += '\\'; safe += c; }
        else if (c == '\'') safe += '`';
        else if (static_cast<unsigned char>(c) >= 0x20) safe += c;
    }
    const auto script = std::format("window.snbaka_wheel_open('{{\"target\":\"{}\",\"groups\":{}}}')", safe, WheelGroupsJson());
    s_wheelTarget = target->GetFormID();
    s_wheelOpen   = true;
    if (!s_ui->OpenView(kModuleId, kWheelView, script.c_str(), DeDUI::kOpenFocus | DeDUI::kOpenPause)) {
        s_wheelOpen = false;
        SKSE::log::warn("[SNBaka][WHEEL] OpenView {}.{} failed (descriptor older than S487, or the cursor is held) (S487).", kModuleId, kWheelView);
        return false;
    }
    SKSE::log::info("[SNBaka][WHEEL] opened on '{}' (0x{:08X}) (S487).", name, s_wheelTarget);
    return true;
}

// Game thread (DeDService pick handler). pick: the interact choice id ("0".."24") or "-1".
void DeDPanelClient::OnWheelPick(const std::string& pick) noexcept
{
    const bool wasOpen = s_wheelOpen.exchange(false);
    if (s_ui) s_ui->CloseView(kModuleId, kWheelView);
    if (!wasOpen) {
        SKSE::log::info("[SNBaka][WHEEL] late pick '{}' ignored (S487).", pick);
        return;
    }
    if (pick.empty() || pick[0] < '0' || pick[0] > '9') {
        SKSE::log::info("[SNBaka][WHEEL] pick '{}' - cancelled, nothing done (S487).", pick);
        return;
    }
    const std::int32_t choice = std::atoi(pick.c_str());
    auto* player = RE::PlayerCharacter::GetSingleton();
    auto* target = RE::TESForm::LookupByID<RE::Actor>(s_wheelTarget);
    if (!player || !target) {
        SKSE::log::warn("[SNBaka][WHEEL] pick {} - the target is gone (0x{:08X}), nothing done (S487).", choice, s_wheelTarget);
        return;
    }
    SKSE::log::info("[SNBaka][WHEEL] pick {} on '{}' -> _DispatchInteractActionWithActors (S487).", choice, target->GetDisplayFullName());
    CallBaka("_DispatchInteractActionWithActors", choice, static_cast<RE::Actor*>(player), static_cast<RE::Actor*>(target));
}
