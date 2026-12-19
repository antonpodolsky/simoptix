# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# The OpenXR frame source and the OpenXR layer:
# - openxr_frame_source: the reader's .cpp files, as a source list for the hosts. Each host compiles
#   them with its own options.
# - openxr_layer: the layer, bin\XR_APILAYER_SIMOPTIX_frame_source.dll, unsigned, with its manifest
#   beside it (implementation_version filled in by fill_version.cmake: one decimal number, as the
#   OpenXR loader reads it, 0.1.0 is 1000). It links the C runtime in (/MT), so it needs nothing else to
#   load. Its version resource is openxr_layer_version.rc.
# - openxr_check: the check program, bin\check\Le Mans Ultimate.exe (check\, which also
#   reads the performance overlay's frame times with shared\performance\). It has the game's file
#   name because the layer only wakes up in a program of that name. It is not the game. Its
#   GoogleTest test has the label openxr_check.
# Installing the layer for the game: install.bat (install.ps1 as administrator, README.md).

add_library(openxr_frame_source INTERFACE)

target_sources(
    openxr_frame_source
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/openxr_source.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/openxr_images.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/openxr_headset_test.cpp"
)

set(bin "${CMAKE_CURRENT_SOURCE_DIR}/bin")

add_library(
    openxr_layer SHARED
    openxr_layer_entry.cpp
    openxr_layer_calls.cpp
    openxr_layer_frames.cpp
    openxr_publisher.cpp
    openxr_layer_timing.cpp
    openxr_frame_timing.cpp
    openxr_layer_log.cpp
    openxr_frame_layout.cpp
    "${SIMOPTIX_ROOT}/shared/log.cpp"
    "${SIMOPTIX_ROOT}/shared/local_files.cpp"
)

target_compile_options(openxr_layer PRIVATE /std:c++17 /EHsc /O2 /W3)
target_compile_definitions(openxr_layer PRIVATE UNICODE _UNICODE NOMINMAX _CRT_SECURE_NO_WARNINGS)

target_include_directories(
    openxr_layer
    PRIVATE "${SIMOPTIX_ROOT}" "${SIMOPTIX_ROOT}/third_party/openxr" "${SIMOPTIX_GENERATED}"
)

target_link_options(openxr_layer PRIVATE /MANIFEST:NO "/DEF:${CMAKE_CURRENT_SOURCE_DIR}/frame_source.def")
target_link_libraries(openxr_layer PRIVATE d3d11.lib dxgi.lib)

set_target_properties(
    openxr_layer
    PROPERTIES
        OUTPUT_NAME XR_APILAYER_SIMOPTIX_frame_source
        RUNTIME_OUTPUT_DIRECTORY "${bin}"
        LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/frame_source.def"
)

add_dependencies(openxr_layer version)

simoptix_resource(
    openxr_layer openxr_layer_version.rc
    INCLUDES "${SIMOPTIX_ROOT}" "${SIMOPTIX_GENERATED}"
    DEPENDS "${SIMOPTIX_BUILD}/version_info.rc" "${SIMOPTIX_VERSION_HEADER}"
)

simoptix_fill_version(
    openxr_layer XR_APILAYER_SIMOPTIX_frame_source.json "${bin}/XR_APILAYER_SIMOPTIX_frame_source.json"
)

add_executable(
    openxr_check
    check/openxr_check.cpp
    check/openxr_check_test.cpp
    check/openxr_check_fixture.cpp
    check/openxr_check_options.cpp
    check/openxr_check_expect.cpp
    check/openxr_check_copies.cpp
    check/openxr_check_game.cpp
    check/openxr_check_log.cpp
    "${SIMOPTIX_ROOT}/vr_mirror/e2e/fake_game/openxr_test_lock.cpp"
    "${SIMOPTIX_ROOT}/shared/local_files.cpp"
    "${SIMOPTIX_ROOT}/shared/log.cpp"
    "${SIMOPTIX_ROOT}/shared/performance/performance_reader.cpp"
    "${SIMOPTIX_ROOT}/shared/performance/performance_reading.cpp"
)

target_compile_options(openxr_check PRIVATE /std:c++17 /EHsc /O2 /W3)
target_compile_definitions(openxr_check PRIVATE UNICODE _UNICODE NOMINMAX _CRT_SECURE_NO_WARNINGS)

target_include_directories(
    openxr_check
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${SIMOPTIX_ROOT}" "${SIMOPTIX_ROOT}/third_party/openxr"
)

target_link_options(openxr_check PRIVATE /MANIFEST:NO)
target_link_libraries(openxr_check PRIVATE d3d11.lib dxgi.lib)

set_target_properties(
    openxr_check
    PROPERTIES OUTPUT_NAME "Le Mans Ultimate" RUNTIME_OUTPUT_DIRECTORY "${bin}/check"
)

# Alone on the PC, with the headset and its runtime: it runs the layer as the game does.
simoptix_gtest(
    openxr_check
    LABEL openxr_check
    TIMEOUT 120
    PROPERTIES RUN_SERIAL TRUE RESOURCE_LOCK simoptix_openxr_test_lock
)
