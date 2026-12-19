# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# The Overlays plugin's e2e tests, into bin\ (README.md). The coach test, coach_e2e.exe, runs the Coach
# Overlay in a private copy of OBS on the fake LMU's corner scripts. It also runs the scripts through
# the corner analysis on its own (--scripts), so it compiles the analyses, the fake LMU's scripts and
# the coach's view and voice. A second run in OBS checks the voice sample (voice_picks.cpp). The speech
# test, speech_e2e.exe, runs the speech program (overlays\speech\) without OBS, through its own pipes and
# through the plugin's client, which it compiles.

set(bin "${CMAKE_CURRENT_SOURCE_DIR}/bin")
set(telemetry "${SIMOPTIX_ROOT}/shared/telemetry")

add_executable(
    coach_e2e
    coach_e2e/coach_e2e.cpp
    coach_e2e/voice_picks.cpp
    "${SIMOPTIX_ROOT}/shared/e2e/private_obs.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/child_processes.cpp"
    "${telemetry}/games/lmu/fake/corner_scripts.cpp"
    "${telemetry}/demo_lap.cpp"
    "${telemetry}/analyses/car_analyses.cpp"
    "${telemetry}/analyses/g_force_analysis.cpp"
    "${telemetry}/analyses/lap_distance_analysis.cpp"
    "${telemetry}/analyses/corner_analysis.cpp"
    "${telemetry}/analyses/corner_reference.cpp"
    "${telemetry}/reference_file.cpp"
    "${SIMOPTIX_ROOT}/overlays/coach/coach_view.cpp"
    "${SIMOPTIX_ROOT}/overlays/coach/coach_voice.cpp"
    "${SIMOPTIX_ROOT}/shared/local_files.cpp"
)

target_compile_options(coach_e2e PRIVATE /std:c++17 /EHsc /O2 /W3)
target_compile_definitions(coach_e2e PRIVATE NOMINMAX UNICODE _UNICODE)
target_include_directories(coach_e2e PRIVATE "${SIMOPTIX_ROOT}")
target_link_options(coach_e2e PRIVATE /MANIFEST:NO)
target_link_libraries(coach_e2e PRIVATE user32.lib)
set_target_properties(coach_e2e PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${bin}")

# The test runs the built Overlays plugin in OBS, and the fake LMU when it is built.
add_dependencies(coach_e2e overlays_obs_plugin)

if(TARGET lmu_fake)
    add_dependencies(coach_e2e lmu_fake)
endif()

add_executable(
    speech_e2e
    speech_e2e/speech_e2e.cpp
    "${SIMOPTIX_ROOT}/overlays/coach/speech_client.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/child_processes.cpp"
    "${SIMOPTIX_ROOT}/shared/log.cpp"
)

target_compile_options(speech_e2e PRIVATE /std:c++17 /EHsc /O2 /W3)
# windows.h without winsock.h, which clashes with winsock2.h.
target_compile_definitions(speech_e2e PRIVATE NOMINMAX UNICODE _UNICODE WIN32_LEAN_AND_MEAN)
target_include_directories(speech_e2e PRIVATE "${SIMOPTIX_ROOT}")
target_link_options(speech_e2e PRIVATE /MANIFEST:NO)
target_link_libraries(speech_e2e PRIVATE ws2_32.lib)
set_target_properties(speech_e2e PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${bin}")
add_dependencies(speech_e2e speech)
