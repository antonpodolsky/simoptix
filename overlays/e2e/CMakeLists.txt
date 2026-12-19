# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# The Overlays plugin's tests, into bin\ (README.md):
# - coach_e2e: the coach test, coach_e2e.exe, which runs the Coach Overlay in a private copy of OBS on
#   the fake LMU's corner scripts
# - coach_scripts: the coach scripts test, coach_scripts.exe, which runs the scripts through the corner
#   analysis alone
# CTest lists each GoogleTest test of the test programs, with the label of its program (simoptix_gtest):
# coach_obs and coach_scripts.

set(bin "${CMAKE_CURRENT_SOURCE_DIR}/bin")
set(telemetry "${SIMOPTIX_ROOT}/shared/telemetry")

# What both programs expect of the overlay's lines, and the scripts and the reference that they compare
# them with.
set(
    coach_expectations
    coach_e2e/coach_expect.cpp
    coach_e2e/coach_log.cpp
    "${telemetry}/games/lmu/fake/corner_scripts.cpp"
    "${telemetry}/analyses/corner_analysis.cpp"
    "${telemetry}/analyses/corner_reference.cpp"
    "${telemetry}/demo_lap.cpp"
    "${telemetry}/reference_file.cpp"
    "${SIMOPTIX_ROOT}/shared/local_files.cpp"
)

add_executable(
    coach_e2e
    coach_e2e/coach_test.cpp
    coach_e2e/coach_fixture.cpp
    ${coach_expectations}
    "${SIMOPTIX_ROOT}/shared/e2e/obs_test_main.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/private_obs.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/fake_lmu.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/test_processes.cpp"
)

target_compile_options(coach_e2e PRIVATE /std:c++17 /EHsc /O2 /W3)
target_compile_definitions(coach_e2e PRIVATE NOMINMAX UNICODE _UNICODE)
target_include_directories(coach_e2e PRIVATE "${SIMOPTIX_ROOT}")
target_link_options(coach_e2e PRIVATE /MANIFEST:NO)
target_link_libraries(coach_e2e PRIVATE user32.lib)
set_target_properties(coach_e2e PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${bin}")

# The test runs OBS, as the tests with the OpenXR test lock do, and only one test may run OBS at a time. Its
# label is not coach_e2e, because `ctest -L e2e`, which runs the e2e suite, would also select it.
simoptix_gtest(
    coach_e2e
    LABEL coach_obs
    TIMEOUT 600
    PROPERTIES RESOURCE_LOCK simoptix_openxr_test_lock
)

add_executable(
    coach_scripts
    coach_e2e/coach_scripts_test.cpp
    coach_e2e/coach_scripts_fixture.cpp
    ${coach_expectations}
    "${telemetry}/analyses/car_analyses.cpp"
    "${telemetry}/analyses/g_force_analysis.cpp"
    "${telemetry}/analyses/lap_distance_analysis.cpp"
    "${SIMOPTIX_ROOT}/overlays/coach/coach_view.cpp"
    "${SIMOPTIX_ROOT}/overlays/coach/coach_voice.cpp"
    "${googletest_root}/googletest/src/gtest_main.cc"
)

target_compile_options(coach_scripts PRIVATE /std:c++17 /EHsc /O2 /W3)
target_compile_definitions(coach_scripts PRIVATE NOMINMAX UNICODE _UNICODE)
target_include_directories(coach_scripts PRIVATE "${SIMOPTIX_ROOT}")
target_link_options(coach_scripts PRIVATE /MANIFEST:NO)
set_target_properties(coach_scripts PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${bin}")
simoptix_gtest(coach_scripts LABEL coach_scripts TIMEOUT 60)

# The coach test runs the built Overlays plugin in OBS, with the VR Mirror plugin beside it, and the fake
# LMU when it is built.
add_dependencies(coach_e2e overlays_obs_plugin vr_mirror_obs_plugin)

if(TARGET lmu_fake)
    add_dependencies(coach_e2e lmu_fake)
    target_compile_definitions(coach_e2e PRIVATE HAVE_LMU_FAKE)
endif()
