cmake_minimum_required(VERSION 3.21)
project(DeDService VERSION 1.0.0 LANGUAGES CXX)

# REV-113: framework service DLL (docs/features/service-dll.md spec of record).
# Third chain: sibling of dll-source / dll-source-gs, same overlay toolchain.

find_package(CommonLibSSE CONFIG REQUIRED)

add_commonlibsse_plugin(${PROJECT_NAME}
    SOURCES
        src/Plugin.cpp
        src/PapyrusBinding.cpp
        src/ServiceState.cpp
        src/Scheduler.cpp
        src/EventPump.cpp
        src/ActorContextStore.cpp
        src/DDGuard.cpp
        src/ModuleRegistry.cpp
        src/UIHost.cpp
        src/PanelFlags.cpp
        src/PanelHost.cpp
        src/MySettings.cpp
        src/Preview.cpp
        src/Downed.cpp
        src/Struggle.cpp
        src/Registry.cpp
        src/ModuleBridge.cpp
        src/Director.cpp
        src/Dominance.cpp
        src/SlaveTatsNative.cpp
        src/TattooVision.cpp
        src/Choice.cpp
        src/SmallTalk.cpp
        src/Belly.cpp
        src/ModuleSignals.cpp
        src/BodyChart.cpp
)

target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_23)
target_precompile_headers(${PROJECT_NAME} PRIVATE src/PCH.h)

# Dynamic CRT (/MD) + static libs — matches the x64-windows-static-md vcpkg triplet
# (see CMakePresets.json; same ABI rationale as dll-source-gs).
set_property(TARGET ${PROJECT_NAME} PROPERTY
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")

target_include_directories(${PROJECT_NAME} PRIVATE include src external/magelight external/phantasm)

# Magelight workstream Phase 1: module descriptors are JSON.
find_package(nlohmann_json CONFIG REQUIRED)
target_link_libraries(${PROJECT_NAME} PRIVATE nlohmann_json::nlohmann_json)
