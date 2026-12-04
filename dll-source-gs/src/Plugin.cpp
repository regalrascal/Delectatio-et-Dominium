#include "PCH.h"
#include "DeDPanelClient.h"
#include "PapyrusFunctions.h"

// REV-103 (S1 pack-split): SNGS_Pose fallback bridge. FORWARD DECLARATION ONLY —
// SkyrimNetBridge.h pulls SkyrimNet_PublicAPI.h, whose extern "C" function-pointer
// globals (33 definitions) must not be defined in more than one TU: including it here
// AND in SkyrimNetBridge.cpp yields LNK2005 multiply-defined symbols at link time.
// SkyrimNetBridge.cpp is the single TU that defines/resolves the API pointers.
namespace SkyrimNetBridge {
    void Init();
}
#include <spdlog/sinks/basic_file_sink.h>
#include <RE/B/BSInputDeviceManager.h>
#include <RE/I/InputEvent.h>
#include <RE/B/ButtonEvent.h>

// Closes the pose grid on ESC or Tab so the player can't get stuck with it focused.
class MenuInputHandler : public RE::BSTEventSink<RE::InputEvent*> {
public:
    static MenuInputHandler* GetSingleton() {
        static MenuInputHandler instance;
        return &instance;
    }

    RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_event,
                                          RE::BSTEventSource<RE::InputEvent*>*) override {
        if (!a_event) return RE::BSEventNotifyControl::kContinue;
        const bool menuOpen = DeDPanelClient::IsMenuOpen();
        const bool watching = DeDPanelClient::IsWatchingMovement();

        for (auto* ev = *a_event; ev; ev = ev->next) {
            if (ev->GetEventType() != RE::INPUT_EVENT_TYPE::kButton) continue;
            const auto dev = ev->GetDevice();
            if (dev != RE::INPUT_DEVICE::kKeyboard && dev != RE::INPUT_DEVICE::kMouse) continue;
            auto* btn = ev->AsButtonEvent();
            if (!btn) continue;
            // S438: the Pose ring key (MCM key codes: keyboard = DX scan code, mouse = 256 + button).
            if (btn->IsDown()) {
                const std::uint32_t code = btn->GetIDCode() + (dev == RE::INPUT_DEVICE::kMouse ? 256u : 0u);
                if (DeDPanelClient::HandleRingKey(code)) return RE::BSEventNotifyControl::kStop;
            }
            if (dev != RE::INPUT_DEVICE::kKeyboard || (!menuOpen && !watching)) continue;

            constexpr std::uint32_t kEscape = 1;
            constexpr std::uint32_t kTab    = 15;
            // Grid open: Esc/Tab cancels (consume the key).
            if (menuOpen && btn->IsDown() && (btn->GetIDCode() == kEscape || btn->GetIDCode() == kTab)) {
                DeDPanelClient::CancelMenu();
                return RE::BSEventNotifyControl::kStop;
            }
            // Posing: WASD / jump / sprint / sneak ends the held pose. Use IsPressed (held OR
            // tapped) since a held movement key only reports "down" on its first frame. Don't
            // consume the key — let the player actually move; we just drop the idle.
            if (watching && btn->IsPressed()) {
                constexpr std::uint32_t kW = 17, kA = 30, kS = 31, kD = 32, kSpace = 57, kLShift = 42, kC = 46;
                const std::uint32_t c = btn->GetIDCode();
                if (c == kW || c == kA || c == kS || c == kD || c == kSpace || c == kLShift || c == kC)
                    DeDPanelClient::StopPoseFromMovement();
            }
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};

static void SetupLog() {
    auto logsFolder = SKSE::log::log_directory();
    if (!logsFolder) return;
    auto logPath = *logsFolder / "SNAnimGS_UI.log";
    auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(logPath.string(), true);
    auto logger = std::make_shared<spdlog::logger>("SNAnimGS_UI", std::move(sink));
    logger->set_level(spdlog::level::trace);
    logger->flush_on(spdlog::level::trace);
    spdlog::set_default_logger(std::move(logger));
}

SKSEPluginLoad(const SKSE::LoadInterface* skse) {
    SKSE::Init(skse);
    SetupLog();
    SKSE::log::info("[SNAnimGS] Plugin loaded. Runtime: Skyrim {} {}.", (REL::Module::IsVR() ? "VR" : (REL::Module::IsAE() ? "AE" : "SE")), REL::Module::get().version().string());

    SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* msg) {
        switch (msg->type) {
        case SKSE::MessagingInterface::kPostLoad:
            DeDPanelClient::RequestAPI();
            break;
        case SKSE::MessagingInterface::kDataLoaded:
            DeDPanelClient::CreatePoseView();
            RE::BSInputDeviceManager::GetSingleton()->AddEventSink(MenuInputHandler::GetSingleton());
            SKSE::log::info("[SNAnimGS] Input handler registered.");
            // REV-103 (S1 pack-split): SNGS_Pose fallback registration for GS-only
            // installs (esp-probe; silent when the Baka integration owns the def).
            SkyrimNetBridge::Init();
            break;
        case SKSE::MessagingInterface::kPostLoadGame:
        case SKSE::MessagingInterface::kNewGame:
            DeDPanelClient::PanelInit();
            break;
        }
    });

    SKSE::GetPapyrusInterface()->Register(PapyrusFunctions::Register);
    return true;
}
