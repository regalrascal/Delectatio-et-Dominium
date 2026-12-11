cmake_minimum_required(VERSION 3.25)
project(VRSceneBridge VERSION 0.2.3 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreadedDLL)
find_package(spdlog CONFIG REQUIRED)

find_path(RAPIDCSV_INCLUDE_DIRS rapidcsv.h REQUIRED)
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(SKSE_SUPPORT_PATCH_SAFETY OFF CACHE BOOL "" FORCE)
set(COMMONLIB_ENABLE_IPO OFF CACHE BOOL "" FORCE)
add_subdirectory(vendor/CommonLibVR)
add_library(VRSceneBridge SHARED src/main.cpp src/PoseTilt/PoseTilt.cpp)
target_include_directories(VRSceneBridge PRIVATE src vendor/vrik "${CMAKE_SOURCE_DIR}/vendor/CommonLibVR/include" "${CMAKE_SOURCE_DIR}/vendor/CommonLibVR/extern/openvr/headers" "${RAPIDCSV_INCLUDE_DIRS}" "${CMAKE_SOURCE_DIR}/vendor/DirectXTK/Inc")
target_compile_definitions(VRSceneBridge PRIVATE ENABLE_SKYRIM_SE=1 ENABLE_SKYRIM_AE=1 ENABLE_SKYRIM_VR=1 HAS_SKYRIM_MULTI_TARGETING=1 WINVER=0x0601 _WIN32_WINNT=0x0601 NOMINMAX)
target_compile_options(VRSceneBridge PRIVATE /Zc:preprocessor /permissive- /EHsc /W3 /utf-8 /bigobj)
target_link_libraries(VRSceneBridge PRIVATE CommonLibSSE::CommonLibSSE spdlog::spdlog version bcrypt dbghelp d3d11 dxgi d3dcompiler ole32 advapi32)
add_executable(policy_tests tests/policy.cpp)
enable_testing()
add_test(NAME policy COMMAND policy_tests)
# Release builds must still execute assertions in the policy tests.
target_compile_options(policy_tests PRIVATE /UNDEBUG)

add_executable(loader_tests tests/loader.cpp)
add_test(NAME dll_query COMMAND loader_tests $<TARGET_FILE:VRSceneBridge> vr)

add_executable(furniture_placement_tests tests/furniture-placement.cpp)
target_link_libraries(furniture_placement_tests PRIVATE CommonLibSSE::CommonLibSSE)
target_compile_options(furniture_placement_tests PRIVATE /UNDEBUG /Zc:preprocessor /EHsc /utf-8 /bigobj)
add_test(NAME furniture_placement COMMAND furniture_placement_tests)

add_executable(pose_pose_tilt_tests tests/pose-pose-tilt.cpp)
target_compile_options(pose_pose_tilt_tests PRIVATE /UNDEBUG)
add_test(NAME pose_pose_tilt COMMAND pose_pose_tilt_tests)

add_executable(pose_rotation_safety_tests tests/pose-rotation-safety.cpp)
target_compile_options(pose_rotation_safety_tests PRIVATE /UNDEBUG)
add_test(NAME pose_rotation_safety COMMAND pose_rotation_safety_tests)

add_executable(pose_owned_rotation_tests tests/pose-owned-rotation.cpp)
target_compile_options(pose_owned_rotation_tests PRIVATE /UNDEBUG)
add_test(NAME pose_owned_rotation COMMAND pose_owned_rotation_tests)

add_executable(pose_live_tracking_reset_tests tests/pose-live-tracking-reset.cpp)
target_compile_options(pose_live_tracking_reset_tests PRIVATE /UNDEBUG)
add_test(NAME pose_live_tracking_reset COMMAND pose_live_tracking_reset_tests)

add_executable(pose_eye_math_tests tests/pose-eye-math.cpp)
target_compile_options(pose_eye_math_tests PRIVATE /UNDEBUG)
add_test(NAME pose_eye_math COMMAND pose_eye_math_tests)

add_executable(pose_view_frame_tests tests/pose-view-frame.cpp)
target_compile_options(pose_view_frame_tests PRIVATE /UNDEBUG)
add_test(NAME pose_view_frame COMMAND pose_view_frame_tests)

add_executable(pose_pose_controls_tests tests/pose-pose-controls.cpp)
target_compile_options(pose_pose_controls_tests PRIVATE /UNDEBUG)
add_test(NAME pose_pose_controls COMMAND pose_pose_controls_tests)

add_executable(pose_tracking_gate_tests tests/pose-tracking-gate.cpp)
target_compile_options(pose_tracking_gate_tests PRIVATE /UNDEBUG)
add_test(NAME pose_tracking_gate COMMAND pose_tracking_gate_tests)

add_executable(pose_position_stability_tests tests/pose-position-stability.cpp)
target_compile_options(pose_position_stability_tests PRIVATE /UNDEBUG)
add_test(NAME pose_position_stability COMMAND pose_position_stability_tests)

add_executable(pose_return_recovery_tests tests/pose-return-recovery.cpp)
target_compile_options(pose_return_recovery_tests PRIVATE /UNDEBUG)
add_test(NAME pose_return_recovery COMMAND pose_return_recovery_tests)

add_executable(pose_engine_frame_tests tests/pose-engine-frame.cpp)
target_compile_options(pose_engine_frame_tests PRIVATE /UNDEBUG)
add_test(NAME pose_engine_frame COMMAND pose_engine_frame_tests)

add_executable(pose_late_head_tests tests/pose-late-head.cpp)
target_compile_options(pose_late_head_tests PRIVATE /UNDEBUG)
add_test(NAME pose_late_head COMMAND pose_late_head_tests)

add_executable(input_routing_tests tests/input-routing.cpp)
target_compile_options(input_routing_tests PRIVATE /UNDEBUG)
add_test(NAME input_routing COMMAND input_routing_tests)

add_executable(contact_policy_tests tests/contact-policy.cpp)
target_compile_options(contact_policy_tests PRIVATE /UNDEBUG)
add_test(NAME contact_policy COMMAND contact_policy_tests)
