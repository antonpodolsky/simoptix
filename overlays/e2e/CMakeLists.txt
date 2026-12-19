# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# The Overlays plugin's e2e tests, into bin\: the performance overlay test, performance_e2e.exe, which
# runs the Performance Overlay in a private copy of OBS with two fake OpenXR games (README.md). Windows'
# Media Foundation decodes OBS's recording of the overlay.

set(bin "${CMAKE_CURRENT_SOURCE_DIR}/bin")

add_executable(
    performance_e2e
    performance_e2e/performance_e2e.cpp
    performance_e2e/drawn_readings.cpp
    "${SIMOPTIX_ROOT}/shared/e2e/private_obs.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/child_processes.cpp"
    "${SIMOPTIX_ROOT}/shared/text_raster.cpp"
    "${SIMOPTIX_ROOT}/shared/log.cpp"
    "${SIMOPTIX_ROOT}/vr_mirror/e2e/runner/tool_process.cpp"
)

target_compile_options(performance_e2e PRIVATE /std:c++17 /EHsc /O2 /W3)
target_compile_definitions(performance_e2e PRIVATE NOMINMAX UNICODE _UNICODE)
target_include_directories(performance_e2e PRIVATE "${SIMOPTIX_ROOT}" "${SIMOPTIX_ROOT}/vr_mirror/core")
target_link_options(performance_e2e PRIVATE /MANIFEST:NO)

target_link_libraries(
    performance_e2e
    PRIVATE user32.lib dwrite.lib mfplat.lib mfreadwrite.lib mfuuid.lib
)

set_target_properties(performance_e2e PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${bin}")

# The test runs the built plugins in OBS (private_obs.cpp copies both), and the fake OpenXR game.
add_dependencies(performance_e2e overlays_obs_plugin vr_mirror_obs_plugin fake_openxr)
