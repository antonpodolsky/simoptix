# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# The Overlays plugin's tests, into bin\ (README.md):
# - performance_e2e: the performance overlay test, performance_e2e.exe, which runs the Performance Overlay
#   in a private copy of OBS with fake OpenXR games. Windows' Media Foundation decodes OBS's recording of
#   the overlay.
# - coach_e2e: the coach test, coach_e2e.exe, which runs the Coach Overlay in a private copy of OBS on
#   the fake LMU's corner scripts. It also has the voice sample test, which needs no game.
# - coach_scripts: the coach scripts test, coach_scripts.exe, which runs the scripts through the
#   telemetry's analyses, without OBS. It also has the voice words test.
# - speech_e2e: the speech test, speech_e2e.exe, which runs the speech program (overlays\speech\) without
#   OBS, through its own pipes and through the plugin's client, which it compiles
# CTest lists each GoogleTest test of the test programs, with the label of its program (simoptix_gtest):
# performance, coach_obs, coach_scripts and speech.

set(bin "${CMAKE_CURRENT_SOURCE_DIR}/bin")
set(telemetry "${SIMOPTIX_ROOT}/shared/telemetry")

# What the coach test and the coach scripts test expect of the overlay's lines, and the scripts that they
# compare them with.
set(
    coach_expectations
    coach_e2e/coach_expect.cpp
    coach_e2e/coach_log.cpp
    "${telemetry}/games/lmu/fake/corner_scripts.cpp"
    "${telemetry}/analyses/corner_analysis.cpp"
    "${telemetry}/analyses/corner_reference.cpp"
    "${telemetry}/demo_lap.cpp"
)

add_executable(
    coach_e2e
    coach_e2e/coach_test.cpp
    coach_e2e/coach_fixture.cpp
    coach_e2e/voice_sample_test.cpp
    coach_e2e/voice_sample_fixture.cpp
    coach_e2e/voice_sample_expect.cpp
    coach_e2e/voice_sample_log.cpp
    speech_model.cpp
    ${coach_expectations}
    "${telemetry}/reference_file.cpp"
    "${SIMOPTIX_ROOT}/shared/local_files.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/obs_test_main.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/obs_test_setup.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/private_obs.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/fake_lmu_process.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/test_environment.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/test_files.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/test_requirements.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/openxr_test_lock.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/child_processes.cpp"
)

target_compile_options(coach_e2e PRIVATE /std:c++17 /EHsc /O2 /W3)
target_compile_definitions(coach_e2e PRIVATE NOMINMAX UNICODE _UNICODE)
target_include_directories(coach_e2e PRIVATE "${SIMOPTIX_ROOT}")
target_link_options(coach_e2e PRIVATE /MANIFEST:NO)
target_link_libraries(coach_e2e PRIVATE user32.lib)
set_target_properties(coach_e2e PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${bin}")

# The test takes the OpenXR test lock, because only one test may run OBS at a time. Its label is not
# coach_e2e, because `ctest -L e2e`, which runs the e2e suite, would also select it.
simoptix_gtest(
    coach_e2e
    LABEL coach_obs
    TIMEOUT 600
    PROPERTIES RESOURCE_LOCK simoptix_openxr_test_lock
)

# The coach test runs the built Overlays plugin in OBS, with the VR Mirror plugin beside it, and the fake
# LMU when it is built.
add_dependencies(coach_e2e overlays_obs_plugin vr_mirror_obs_plugin)

if(TARGET lmu_fake)
    add_dependencies(coach_e2e lmu_fake)
    target_compile_definitions(coach_e2e PRIVATE HAVE_LMU_FAKE)
endif()

add_executable(
    coach_scripts
    coach_e2e/coach_scripts_test.cpp
    coach_e2e/coach_reports_test.cpp
    coach_e2e/coach_scripts_fixture.cpp
    coach_e2e/voice_words_test.cpp
    coach_e2e/voice_words_fixture.cpp
    speech_model.cpp
    ${coach_expectations}
    "${telemetry}/analyses/car_analyses.cpp"
    "${telemetry}/analyses/g_force_analysis.cpp"
    "${telemetry}/analyses/lap_distance_analysis.cpp"
    "${SIMOPTIX_ROOT}/overlays/coach/coach_reports.cpp"
    "${SIMOPTIX_ROOT}/overlays/coach/coach_view.cpp"
    "${SIMOPTIX_ROOT}/overlays/coach/coach_voice.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/test_files.cpp"
    "${googletest_root}/googletest/src/gtest_main.cc"
)

target_compile_options(coach_scripts PRIVATE /std:c++17 /EHsc /O2 /W3)
target_compile_definitions(coach_scripts PRIVATE NOMINMAX UNICODE _UNICODE)
target_include_directories(coach_scripts PRIVATE "${SIMOPTIX_ROOT}")
target_link_options(coach_scripts PRIVATE /MANIFEST:NO)
set_target_properties(coach_scripts PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${bin}")
simoptix_gtest(coach_scripts LABEL coach_scripts TIMEOUT 60)

add_executable(
    speech_e2e
    speech_e2e/speech_test.cpp
    speech_e2e/speech_download_test.cpp
    speech_e2e/speech_client_test.cpp
    speech_e2e/speech_fixture.cpp
    speech_e2e/speech_download_fixture.cpp
    speech_e2e/speech_client_fixture.cpp
    speech_e2e/speech_expect.cpp
    speech_e2e/speech_client_expect.cpp
    speech_e2e/speech_file_server.cpp
    speech_e2e/speech_process.cpp
    speech_e2e/speech_reports.cpp
    speech_model.cpp
    "${SIMOPTIX_ROOT}/overlays/coach/speech_client.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/openxr_test_lock.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/test_environment.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/test_files.cpp"
    "${SIMOPTIX_ROOT}/shared/e2e/test_requirements.cpp"
    "${SIMOPTIX_ROOT}/shared/log.cpp"
    "${googletest_root}/googletest/src/gtest_main.cc"
)

target_compile_options(speech_e2e PRIVATE /std:c++17 /EHsc /O2 /W3)

# windows.h without winsock.h, which clashes with winsock2.h.
target_compile_definitions(speech_e2e PRIVATE NOMINMAX UNICODE _UNICODE WIN32_LEAN_AND_MEAN)

target_include_directories(speech_e2e PRIVATE "${SIMOPTIX_ROOT}")
target_link_options(speech_e2e PRIVATE /MANIFEST:NO)
target_link_libraries(speech_e2e PRIVATE ws2_32.lib)
set_target_properties(speech_e2e PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${bin}")

# Alone on the PC: another test's load would change the time to the first sound, and the speech program must
# not run in another test's OBS. The time is enough for the first run, which downloads the voice model. The
# label is not speech_e2e, because `ctest -L e2e`, which runs the e2e suite, would also select it.
simoptix_gtest(speech_e2e LABEL speech TIMEOUT 1800 PROPERTIES RUN_SERIAL TRUE)

add_dependencies(speech_e2e speech)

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
