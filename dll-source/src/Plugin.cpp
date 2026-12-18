#include <spdlog/sinks/basic_file_sink.h>

#include "HitEventSink.h"
#include "PapyrusFunctions.h"
#include "DeDPanelClient.h"
#include "SkyrimNetBridge.h"
#include "PairCollision.h"
#include "PairedAlign.h"


// Closes the active DeD menu on ESC or Tab so the player isn't stuck (Magelight also reports
// Escape as a close; CancelMenu is idempotent, so a double signal cancels once).
class MenuInputHandler : public RE::BSTEventSink<RE::InputEvent*> {
public:
    static MenuInputHandler* GetSingleton() {
        static MenuInputHandler instance;
        return &instance;
    }

    RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_event,
                                          RE::BSTEventSource<RE::InputEvent*>*) override {
        if (!a_event)
            return RE::BSEventNotifyControl::kContinue;
        // S487: the interaction wheel key (MCM key codes: keyboard = DX scan code, mouse = 256 + button).
        for (auto* ev = *a_event; ev; ev = ev->next) {
            if (ev->GetEventType() != RE::INPUT_EVENT_TYPE::kButton) continue;
            const auto dev = ev->GetDevice();
            if (dev != RE::INPUT_DEVICE::kKeyboard && dev != RE::INPUT_DEVICE::kMouse) continue;
            auto* btn = ev->AsButtonEvent();
            if (!btn || !btn->IsDown()) continue;
            const std::uint32_t code = btn->GetIDCode() + (dev == RE::INPUT_DEVICE::kMouse ? 256u : 0u);
            if (DeDPanelClient::HandleWheelKey(code)) return RE::BSEventNotifyControl::kStop;
        }
        if (!DeDPanelClient::IsMenuOpen())
            return RE::BSEventNotifyControl::kContinue;

        for (auto* ev = *a_event; ev; ev = ev->next) {            
            if (ev->GetEventType() != RE::INPUT_EVENT_TYPE::kButton) continue;
            if (ev->GetDevice() != RE::INPUT_DEVICE::kKeyboard)   continue;
            auto* btn = ev->AsButtonEvent();
            if (!btn || !btn->IsDown()) continue;

            constexpr std::uint32_t kEscape = 1;
            constexpr std::uint32_t kTab    = 15;
            if (btn->GetIDCode() == kEscape || btn->GetIDCode() == kTab) {
                DeDPanelClient::CancelMenu();
                return RE::BSEventNotifyControl::kStop;
            }
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};

bool SetupLog() {
    auto logsFolder = SKSE::log::log_directory();
    if (!logsFolder) return false;

    auto pluginName = SKSE::PluginDeclaration::GetSingleton()->GetName();
    auto logPath = *logsFolder / std::format("{}.log", pluginName);
    std::shared_ptr<spdlog::logger> logger;
    try {
      auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(logPath.string(), true);
      logger = std::make_shared<spdlog::logger>(static_cast<std::string>(pluginName), std::move(sink));
    } catch (const std::exception& e) {
      SKSE::stl::report_and_fail(std::format("{} Failed to open log file '{}': {}",
                                           static_cast<std::string>(pluginName), logPath.string(), e.what()));
      return false;
    }
    logger->set_pattern("[%Y-%m-%d %T.%e] [%l] [%s:%#] %v");
    logger->set_level(spdlog::level::trace);
    logger->flush_on(spdlog::level::trace);
    spdlog::set_default_logger(std::move(logger));

    return true;
}

SKSEPluginLoad(const SKSE::LoadInterface* skse) {
    SKSE::Init(skse, false);
    if (!SetupLog()) {
        return false;
    }      
    SKSE::log::info("{} {} loaded", SKSE::GetPluginName(), SKSE::GetPluginVersion());
    SKSE::log::info(" CommonLibSSE-NG v{}", COMMONLIBSSE_VERSION);
    SKSE::log::info(" Running on Skyrim {} v{}", (REL::Module::IsVR() ? "VR" : (REL::Module::IsAE() ? "AE" : "SE")), REL::Module::get().version().string());

    SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* msg) {
        switch (msg->type) {
        case SKSE::MessagingInterface::kPostLoad:
            DeDPanelClient::RequestAPI();
            break;
        case SKSE::MessagingInterface::kDataLoaded:
            // View created exactly once here  -  never re-created on save load,
            // matching the known-good behaviour.  ShowInteractMenu self-heals
            // lazily: DeDService hosts the views (Magelight) and may finish kDataLoaded after us.
            DeDPanelClient::CreateMenuView();
            DeDPanelClient::CreateHudView();
            DeDPanelClient::CreateSlaveTatsView();   // REV-72 SlaveTats set-picker
            RE::BSInputDeviceManager::GetSingleton()->AddEventSink(MenuInputHandler::GetSingleton());
            SKSE::log::info("Input handler registered.");
            RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESHitEvent>(HitEventSink::GetSingleton());
            SKSE::log::info("Hit event sink registered.");
            // Resolve SkyrimNet's C++ API and register our action categories.
            SkyrimNetBridge::Init();
            PairCollision::Install();   // S496: the pair collision filter (SNBaka_Debug.ini bPairCollisionFilter=1)
            PairedAlign::Install();     // S507: Paired Align, merged (SNBaka_Debug.ini bPairedAlign=1)
            break;
        case SKSE::MessagingInterface::kPostLoadGame:
        case SKSE::MessagingInterface::kNewGame:
            // Clear any no-collision flags left dangling from a prior session.
            // No-op on a fresh process (tracking list is empty).
            DeDPanelClient::RestoreTrackedCollision();
            PairCollision::Clear();
            PairedAlign::Clear();       // S507
            // Magelight Phase 2 leg 5: the SlaveTats panel handler + the automatic pack rescan.
            DeDPanelClient::OnGameLoaded();
            DeDPanelClient::ReadWheelConfig();   // S487: the interaction wheel key of this save
            break;
        }
    });

    SKSE::GetPapyrusInterface()->Register(PapyrusFunctions::Register);
    return true;
}
