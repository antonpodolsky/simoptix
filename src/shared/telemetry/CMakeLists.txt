# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# The telemetry's .cpp files, as a source list for both plugins (telemetry), with the games whose SDK
# was found. Each plugin compiles them with its own options, and with the found games' options
# (HAVE_<GAME> and the SDK's folder). Also the fake LMU (games\lmu\fake\).
# LMU's headers stay in the game's folder (their licence doesn't allow copying them into this repo):
# the environment variable or the CMake variable LMU_SDK, if set, specifies the folder. If not,
# games\lmu\find_lmu_sdk.ps1 looks for the game in every Steam library, at each configuration. Without
# the headers, the plugins build without LMU (HAVE_LMU undefined) and read no game, and the fake LMU
# isn't built.

if(NOT LMU_SDK)
    set(LMU_SDK "$ENV{LMU_SDK}")
endif()

if(NOT LMU_SDK)
    execute_process(
        COMMAND
            powershell -NoProfile -ExecutionPolicy Bypass -File
            "${CMAKE_CURRENT_SOURCE_DIR}/games/lmu/find_lmu_sdk.ps1"
        OUTPUT_VARIABLE LMU_SDK
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )
endif()

add_library(telemetry INTERFACE)

target_sources(
    telemetry
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/telemetry.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/telemetry_ring.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/telemetry_area.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/telemetry_reader.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/game_registry.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/reference_file.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/analyses/car_analyses.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/analyses/g_force_analysis.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/analyses/lap_distance_analysis.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/analyses/corner_analysis.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/analyses/corner_reference.cpp"
)

if(EXISTS "${LMU_SDK}/SharedMemoryInterface.hpp")
    file(TO_NATIVE_PATH "${LMU_SDK}" lmu_sdk_shown)
    message(STATUS "LMU's telemetry headers: ${lmu_sdk_shown}")

    target_sources(
        telemetry
        INTERFACE
            "${CMAKE_CURRENT_SOURCE_DIR}/games/lmu/lmu_telemetry.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/games/lmu/lmu_full_telemetry.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/games/lmu/lmu_full_telemetry_columns.cpp"
    )

    target_compile_definitions(telemetry INTERFACE HAVE_LMU)
    target_include_directories(telemetry INTERFACE "${LMU_SDK}")
else()
    set(LMU_SDK "")
    message(
        STATUS
        "LMU's telemetry headers not found in any Steam library: building without LMU. "
        "Set LMU_SDK to the game's Support\\SharedMemoryInterface folder."
    )
endif()

add_subdirectory(games/lmu/fake)
