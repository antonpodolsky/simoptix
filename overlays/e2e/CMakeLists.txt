# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# The Overlays plugin's e2e tests, into bin\: the performance overlay test, performance_e2e.exe, which
# runs the Performance Overlay in a private copy of OBS with fake OpenXR games (README.md). Windows' Media
# Foundation decodes OBS's recording of the overlay.

set(bin "${CMAKE_CURRENT_SOURCE_DIR}/bin")

add_executable(
    performance_e2e
    performance_e2e/performance_test.cpp
    performance_e2e/performance_fixture.cpp
    performance_e2e/performance_expect.cpp
    performance_e2e/performance_readings.cpp
    performance_e2e/performance_recording.cpp
    "${SIMOPTIX_ROOT}/shared/e2e/obs_test_main.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/obs_test_setup.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/private_obs.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/fake_game_process.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/background_step.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/test_environment.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/test_files.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/test_requirements.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/openxr_test_lock.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/child_processes.cpp"
    "${SIMOPTIX_ROOT}/shared/text_raster.cpp"
    "${SIMOPTIX_ROOT}/shared/log.cpp"
)

target_compile_options(performance_e2e PRIVATE /std:c++17 /EHsc /O2 /W3)
target_compile_definitions(performance_e2e PRIVATE NOMINMAX UNICODE _UNICODE)

target_include_directories(performance_e2e PRIVATE "${SIMOPTIX_ROOT}")

target_link_options(performance_e2e PRIVATE /MANIFEST:NO)

target_link_libraries(
    performance_e2e
    PRIVATE user32.lib dwrite.lib mfplat.lib mfreadwrite.lib mfuuid.lib
)

set_target_properties(performance_e2e PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${bin}")

# Alone on the PC: another test's load would change the games' frame rates and CPU times.
simoptix_gtest(
    performance_e2e
    LABEL performance
    TIMEOUT 300
    PROPERTIES RUN_SERIAL TRUE RESOURCE_LOCK simoptix_openxr_test_lock
)

# The test runs the built plugins in OBS (private_obs.cpp copies both), and the fake OpenXR game.
add_dependencies(performance_e2e overlays_obs_plugin vr_mirror_obs_plugin fake_openxr)
