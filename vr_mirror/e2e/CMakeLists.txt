# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# The e2e tests and their fakes, into bin\:
# - fake_pvr: the fake PVR runtime, libPVRClient64.dll
# - fake_openxr: the fake game with the OpenXR layer's frames, fake_openxr.exe
# - e2e_runner: the e2e runner, e2e_runner.exe
# - local_files_e2e: the local files test, local_files_e2e.exe, with its fake game that loads the
#   layer's DLL (fake_layer_game: fake_layer_game.exe)
# - auto_sync_e2e: the auto sync test, auto_sync_e2e.exe
# - pipeline_replay: the pipeline and its stages offline, the drawn pose's replay simulation included,
#   pipeline_replay.exe. It links the pipeline (vr_mirror\core) without the PVR and D3D libraries.
# - pipeline_output: the Pipeline output test, pipeline_output.exe: pipeline_replay's golden file
#   against golden_expected.txt
# CTest lists each GoogleTest test of the test programs, with the label of its program (simoptix_gtest):
# e2e, local_files, auto_sync and pipeline_output.

set(bin "${CMAKE_CURRENT_SOURCE_DIR}/bin")
set(core "${SIMOPTIX_ROOT}/vr_mirror/core")
set(openxr "${SIMOPTIX_ROOT}/vr_mirror/frame_sources/openxr")

add_library(
    fake_pvr SHARED
    fake_pvr/fake_pvr.cpp
    fake_pvr/fake_pvr_headset.cpp
    fake_game/fake_game_image.cpp
)

target_compile_options(fake_pvr PRIVATE /std:c++17 /EHsc /O2 /W3)
target_compile_definitions(fake_pvr PRIVATE NOMINMAX)

target_include_directories(
    fake_pvr
    PRIVATE
        "${SIMOPTIX_ROOT}"
        "${core}"
        "${CMAKE_CURRENT_SOURCE_DIR}/fake_pvr"
        "${CMAKE_CURRENT_SOURCE_DIR}/fake_game"
)

target_link_options(fake_pvr PRIVATE /MANIFEST:NO)

target_link_libraries(
    fake_pvr PRIVATE d3d11.lib dxgi.lib d3dcompiler.lib winmm.lib ole32.lib windowscodecs.lib
)

set_target_properties(fake_pvr PROPERTIES OUTPUT_NAME libPVRClient64 RUNTIME_OUTPUT_DIRECTORY "${bin}")

add_executable(
    fake_openxr
    fake_openxr/fake_openxr.cpp
    fake_openxr/fake_openxr_layer.cpp
    fake_openxr/fake_openxr_recording.cpp
    fake_openxr/fake_openxr_sound.cpp
    fake_game/fake_game_image.cpp
    "${SIMOPTIX_ROOT}/shared/e2e/openxr_test_lock.cpp"
    "${openxr}/openxr_layer_frames.cpp"
    "${openxr}/openxr_publisher.cpp"
    "${openxr}/openxr_layer_timing.cpp"
    "${openxr}/openxr_frame_timing.cpp"
    "${openxr}/openxr_layer_log.cpp"
    "${openxr}/openxr_program_path.cpp"
    "${openxr}/openxr_scene_check.cpp"
    "${openxr}/openxr_session_device.cpp"
    "${openxr}/check/openxr_check_scene.cpp"
    "${SIMOPTIX_ROOT}/shared/local_files.cpp"
    "${SIMOPTIX_ROOT}/shared/log.cpp"
)

target_compile_options(fake_openxr PRIVATE /std:c++17 /EHsc /O2 /W3)
target_compile_definitions(fake_openxr PRIVATE NOMINMAX)

target_include_directories(
    fake_openxr
    PRIVATE
        "${SIMOPTIX_ROOT}"
        "${core}"
        "${CMAKE_CURRENT_SOURCE_DIR}/fake_game"
        "${SIMOPTIX_ROOT}/third_party/openxr"
)

target_link_options(fake_openxr PRIVATE /MANIFEST:NO)
target_link_libraries(fake_openxr PRIVATE d3d11.lib dxgi.lib d3dcompiler.lib winmm.lib ole32.lib)
set_target_properties(fake_openxr PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${bin}")

# The runner captures windows with the Windows SDK's C++/WinRT. A C++/WinRT that includes C++20's
# <coroutine> gets C++20, because under C++17 it includes <experimental/coroutine>, which MSVC 14.51
# and later refuse (STL1011). An older one includes only <experimental/coroutine>, and gets C++17. The
# C++/WinRT is the one in the compiler's include folders (INCLUDE), from the Windows SDK that
# vcvars64.bat selects.
set(runner_std /std:c++17)
set(cppwinrt_sdk "")
file(TO_CMAKE_PATH "$ENV{INCLUDE}" include_folders)

foreach(folder IN LISTS include_folders)
    if(EXISTS "${folder}/winrt/base.h")
        file(STRINGS "${folder}/winrt/base.h" coroutine REGEX "#include <coroutine>")
        get_filename_component(cppwinrt_sdk "${folder}/.." ABSOLUTE)
        get_filename_component(cppwinrt_sdk "${cppwinrt_sdk}" NAME)

        if(coroutine)
            set(runner_std /std:c++20)
        endif()

        break()
    endif()
endforeach()

message(STATUS "e2e_runner: ${runner_std}, for the C++/WinRT of Windows SDK ${cppwinrt_sdk}")

add_executable(
    e2e_runner
    runner/runner.cpp
    runner/runner_options.cpp
    runner/pimax_scenarios_test.cpp
    runner/openxr_scenarios_test.cpp
    runner/replay_test.cpp
    runner/replay_fixture.cpp
    runner/replays.cpp
    runner/scenario.cpp
    runner/scenario_fixture.cpp
    runner/scenario_expect.cpp
    runner/measures.cpp
    runner/analysis.cpp
    runner/compare.cpp
    runner/tool_process.cpp
    fake_pvr/fake_pvr_scenario.cpp
    "${SIMOPTIX_ROOT}/shared/e2e/fake_game_process.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/test_environment.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/test_files.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/test_requirements.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/openxr_test_lock.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/child_processes.cpp"
)

target_compile_options(e2e_runner PRIVATE ${runner_std} /EHsc /O2 /Zi /W3)
target_compile_definitions(e2e_runner PRIVATE NOMINMAX UNICODE _UNICODE)

target_include_directories(
    e2e_runner
    PRIVATE "${SIMOPTIX_ROOT}" "${core}" "${CMAKE_CURRENT_SOURCE_DIR}/fake_pvr"
)

target_link_options(
    e2e_runner
    PRIVATE /MANIFEST:NO /DEBUG "/MAP:${CMAKE_CURRENT_BINARY_DIR}/e2e_runner.map"
)

target_link_libraries(e2e_runner PRIVATE d3d11.lib dxgi.lib dwmapi.lib windowsapp.lib user32.lib)
set_target_properties(e2e_runner PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${bin}")

# Each replay is a scenario, which the runner finds when it starts, so the list of its tests changes with
# the replays. replays.txt holds the replays' paths, and CMake writes it only when they change: a replay
# that is added, renamed or removed then links the runner again, which lists its tests again
# (simoptix_gtest).
file(GLOB replays CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/replay/*.csv")
set(replay_list "${CMAKE_CURRENT_BINARY_DIR}/replays.txt")
file(CONFIGURE OUTPUT "${replay_list}" CONTENT "${replays}" @ONLY)
set_property(TARGET e2e_runner APPEND PROPERTY LINK_DEPENDS "${replay_list}")

# One scenario at a time, alone on the PC: a test beside it would change its timing. Its OpenXR
# scenarios are OpenXR tests, which run one at a time (shared/e2e/openxr_test_lock.h).
simoptix_gtest(
    e2e_runner
    LABEL e2e
    TIMEOUT 300
    PROPERTIES RUN_SERIAL TRUE RESOURCE_LOCK simoptix_openxr_test_lock
)

add_executable(
    local_files_e2e
    local_files/local_files_test.cpp
    local_files/local_files_fixture.cpp
    local_files/local_files_expect.cpp
    local_files/full_telemetry_expect.cpp
    local_files/corner_reference_expect.cpp
    local_files/local_files_folder.cpp
    fake_pvr/fake_pvr_scenario.cpp
    "${SIMOPTIX_ROOT}/shared/e2e/fake_game_process.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/fake_lmu_process.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/background_step.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/test_environment.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/test_files.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/test_requirements.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/openxr_test_lock.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/obs_test_main.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/private_obs.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/child_processes.cpp"
    "${SIMOPTIX_ROOT}/shared/telemetry/games/lmu/fake/corner_scripts.cpp"
    "${SIMOPTIX_ROOT}/shared/telemetry/analyses/corner_analysis.cpp"
    "${SIMOPTIX_ROOT}/shared/telemetry/analyses/corner_reference.cpp"
    "${SIMOPTIX_ROOT}/shared/telemetry/demo_lap.cpp"
)

target_compile_options(local_files_e2e PRIVATE /std:c++17 /EHsc /O2 /W3)
target_compile_definitions(local_files_e2e PRIVATE NOMINMAX UNICODE _UNICODE)

target_include_directories(
    local_files_e2e
    PRIVATE "${SIMOPTIX_ROOT}" "${CMAKE_CURRENT_SOURCE_DIR}/fake_pvr"
)

target_link_options(local_files_e2e PRIVATE /MANIFEST:NO)
target_link_libraries(local_files_e2e PRIVATE user32.lib)
set_target_properties(local_files_e2e PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${bin}")

# Each test runs OBS or a fake game: one test at a time.
simoptix_gtest(
    local_files_e2e
    LABEL local_files
    TIMEOUT 300
    PROPERTIES RESOURCE_LOCK simoptix_openxr_test_lock
)

add_executable(
    auto_sync_e2e
    auto_sync_e2e/auto_sync_test.cpp
    auto_sync_e2e/auto_sync_fixture.cpp
    auto_sync_e2e/auto_sync_expect.cpp
    auto_sync_e2e/auto_sync_log.cpp
    auto_sync_e2e/auto_sync_menu_cut.cpp
    local_files/local_files_folder.cpp
    fake_pvr/fake_pvr_scenario.cpp
    "${SIMOPTIX_ROOT}/shared/e2e/fake_game_process.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/test_environment.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/test_files.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/test_requirements.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/openxr_test_lock.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/obs_test_main.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/obs_test_setup.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/private_obs.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/child_processes.cpp"
)

target_compile_options(auto_sync_e2e PRIVATE /std:c++17 /EHsc /O2 /W3)
target_compile_definitions(auto_sync_e2e PRIVATE NOMINMAX UNICODE _UNICODE)

target_include_directories(
    auto_sync_e2e
    PRIVATE
        "${SIMOPTIX_ROOT}"
        "${CMAKE_CURRENT_SOURCE_DIR}/fake_pvr"
        "${CMAKE_CURRENT_SOURCE_DIR}/local_files"
)

target_link_options(auto_sync_e2e PRIVATE /MANIFEST:NO)
target_link_libraries(auto_sync_e2e PRIVATE user32.lib)
set_target_properties(auto_sync_e2e PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${bin}")

# Alone on the PC: auto sync measures the game's sound against its frames, so another test's load or
# sound would change what it measures.
simoptix_gtest(
    auto_sync_e2e
    LABEL auto_sync
    TIMEOUT 300
    PROPERTIES RUN_SERIAL TRUE RESOURCE_LOCK simoptix_openxr_test_lock
)

add_executable(
    fake_layer_game fake_layer_game/fake_layer_game.cpp "${SIMOPTIX_ROOT}/shared/e2e/openxr_test_lock.cpp"
)

target_compile_options(fake_layer_game PRIVATE /std:c++17 /EHsc /O2 /W3)
target_compile_definitions(fake_layer_game PRIVATE NOMINMAX UNICODE _UNICODE)
target_include_directories(fake_layer_game PRIVATE "${SIMOPTIX_ROOT}" "${SIMOPTIX_ROOT}/third_party/openxr")
target_link_options(fake_layer_game PRIVATE /MANIFEST:NO)

set_target_properties(fake_layer_game PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${bin}")

add_executable(
    pipeline_replay
    pipeline_replay/pipeline_replay.cpp
    pipeline_replay/golden.cpp
    pipeline_replay/runs_pipeline.cpp
    pipeline_replay/scores.cpp
    pipeline_replay/runs_frame_picker.cpp
    pipeline_replay/runs_arrival.cpp
    pipeline_replay/runs_drawn_pose.cpp
)

target_compile_options(pipeline_replay PRIVATE /std:c++17 /EHsc /O2 /W3)
target_compile_definitions(pipeline_replay PRIVATE NOMINMAX)

target_include_directories(
    pipeline_replay
    PRIVATE
        "${SIMOPTIX_ROOT}"
        "${core}"
        "${CMAKE_CURRENT_SOURCE_DIR}/fake_pvr"
        "${CMAKE_CURRENT_SOURCE_DIR}/fake_game"
)

target_link_options(pipeline_replay PRIVATE /MANIFEST:NO)
target_link_libraries(pipeline_replay PRIVATE pipeline ole32.lib windowscodecs.lib)
set_target_properties(pipeline_replay PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${bin}")

add_executable(
    pipeline_output
    pipeline_replay/pipeline_output_test.cpp
    pipeline_replay/pipeline_output_fixture.cpp
    pipeline_replay/pipeline_output_expect.cpp
    pipeline_replay/golden.cpp
    pipeline_replay/runs_pipeline.cpp
    pipeline_replay/scores.cpp
    "${googletest_root}/googletest/src/gtest_main.cc"
)

target_compile_options(pipeline_output PRIVATE /std:c++17 /EHsc /O2 /W3)
target_compile_definitions(pipeline_output PRIVATE NOMINMAX)

target_include_directories(
    pipeline_output
    PRIVATE
        "${SIMOPTIX_ROOT}"
        "${core}"
        "${CMAKE_CURRENT_SOURCE_DIR}/fake_pvr"
        "${CMAKE_CURRENT_SOURCE_DIR}/fake_game"
)

target_link_options(pipeline_output PRIVATE /MANIFEST:NO)
target_link_libraries(pipeline_output PRIVATE pipeline ole32.lib windowscodecs.lib bcrypt.lib)
set_target_properties(pipeline_output PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${bin}")
simoptix_gtest(pipeline_output LABEL pipeline_output TIMEOUT 900)

# Each test builds the programs that it runs: its fakes, and the mirror app, the plugins or the layer
# that it tests, and for the local files test the fake LMU when LMU's headers are found. A build of only
# one test (build.ps1 -Target local_files_e2e) is then complete.
add_dependencies(e2e_runner mirror_app fake_pvr fake_openxr)

add_dependencies(
    local_files_e2e
    fake_pvr
    fake_openxr
    fake_layer_game
    openxr_layer
    vr_mirror_obs_plugin
    overlays_obs_plugin
)

if(TARGET lmu_fake)
    add_dependencies(local_files_e2e lmu_fake)
    target_compile_definitions(local_files_e2e PRIVATE HAVE_LMU_FAKE)
endif()

add_dependencies(auto_sync_e2e fake_pvr fake_openxr vr_mirror_obs_plugin overlays_obs_plugin)
