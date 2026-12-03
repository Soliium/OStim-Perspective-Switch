#include "Config.h"
#include "Hooks.h"
#include "Input.h"
#include "Menu.h"
#include "OStim/ISceneProvider.h"
#include "POV.h"

namespace
{
    void InitLog()
    {
        auto directory = logger::log_directory();
        if (!directory) {
            return;
        }
        *directory /= MOD_NAME ".log";
        auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(directory->string(), true);
        auto log = std::make_shared<spdlog::logger>("global log", std::move(sink));
        log->set_level(spdlog::level::info);
        log->flush_on(spdlog::level::info);
        spdlog::set_default_logger(std::move(log));
        spdlog::set_pattern("[%H:%M:%S.%e] [%l] %v");
    }

    void ReloadConfig()
    {
        ops::Config::Load();
        ops::Config::ApplyLogLevel();
    }

    void OnMessage(SKSE::MessagingInterface::Message* a_message)
    {
        switch (a_message->type) {
        case SKSE::MessagingInterface::kPostLoad:
            ops::Menu::Register();
            break;
        case SKSE::MessagingInterface::kPostPostLoad:
            // Every plugin is loaded, so OStim.dll can hand out its interface.
            ops::Scene::RequestNativeInterface();
            break;
        case SKSE::MessagingInterface::kDataLoaded:
            ops::Scene::Initialize();
            ops::Input::Register();
            ops::POV::Register();
            break;
        case SKSE::MessagingInterface::kPreLoadGame:
            ops::POV::OnGameLoad();
            // OStim drops its threads during the load without ending them, so forget them here too.
            ops::Scene::Get().Reset();
            ReloadConfig();
            break;
        case SKSE::MessagingInterface::kNewGame:
            ReloadConfig();
            [[fallthrough]];
        case SKSE::MessagingInterface::kPostLoadGame:
            ops::Scene::Get().Reset();
            // OImmersive Camera and SmoothCam wrap the free camera's Update during this message, some from a
            // task. A task that queues another runs after all of those, so this mod's hook ends up outermost
            // and sets the final POV position.
            SKSE::GetTaskInterface()->AddTask([] {
                SKSE::GetTaskInterface()->AddTask([] { ops::Hooks::Install(); });
            });
            break;
        default:
            break;
        }
    }
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    SKSE::Init(a_skse, { .log = false });
    InitLog();
    logger::info("{} {} loaded", MOD_NAME, MOD_VERSION_STRING);

    ReloadConfig();

    if (!SKSE::GetMessagingInterface()->RegisterListener(OnMessage)) {
        logger::error("Messaging registration failed");
        return false;
    }
    return true;
}
