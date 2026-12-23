cmake_minimum_required(VERSION 3.21)
project(DeDDirtyTalk VERSION 0.0.1 LANGUAGES CXX)

# DeD Dirty Talk module DLL (spec docs/specs/ded-dirty-talk-spec.md). Legs DT-1 .. DT-3: relationship tags, kinks, the cue card, the panel section.
# Same overlay toolchain as dll-source-downed.

find_package(CommonLibSSE CONFIG REQUIRED)

add_commonlibsse_plugin(${PROJECT_NAME}
    SOURCES
        src/Plugin.cpp
        src/Tags.cpp
        src/Bio.cpp
        src/Dynamic.cpp
        src/Maras.cpp
        src/Checks.cpp
        src/Cues.cpp
        src/Sources.cpp
        src/Kinks.cpp
        src/Custom.cpp
        src/Approach.cpp
        src/InputAudit.cpp
        src/Scene.cpp
        src/Card.cpp
        src/Turns.cpp
        src/Panel.cpp
        src/Probe.cpp
)

target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_23)
target_precompile_headers(${PROJECT_NAME} PRIVATE src/PCH.h)
set_property(TARGET ${PROJECT_NAME} PROPERTY
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
target_include_directories(${PROJECT_NAME} PRIVATE src ../dll-source-ded/include external/skyrimnet)

find_package(nlohmann_json CONFIG REQUIRED)
target_link_libraries(${PROJECT_NAME} PRIVATE nlohmann_json::nlohmann_json)
