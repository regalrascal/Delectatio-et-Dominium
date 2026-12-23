cmake_minimum_required(VERSION 3.21)
project(DeD3DCumFXBridge VERSION 0.2.0 LANGUAGES CXX)

# DeD 3D CumFX bridge (spec docs/specs/ded-3dcumfx-bridge.md): events and per-actor controls for the author's own,
# unchanged 3D CumFX 0.6.0 (S521; 0.5.0 in S510), pinned by the DLL's SHA-256. Same overlay toolchain as dll-source-downed.

find_package(CommonLibSSE CONFIG REQUIRED)

add_commonlibsse_plugin(${PROJECT_NAME}
    SOURCES
        src/Plugin.cpp
)

target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_23)
target_precompile_headers(${PROJECT_NAME} PRIVATE src/PCH.h)
set_property(TARGET ${PROJECT_NAME} PROPERTY
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
target_link_libraries(${PROJECT_NAME} PRIVATE bcrypt)
