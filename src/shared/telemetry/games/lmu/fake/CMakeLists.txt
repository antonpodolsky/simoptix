# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# The fake LMU, lmu_fake.exe beside its source: publishes a made-up lap (and with --race a race's
# start and finish) on LMU's telemetry interface, for checking the G-meter and race auto-record
# without the game. The lap is the G-meter's demo lap (src\shared\telemetry\demo_lap.cpp), and with
# --corners the Coach Overlay's corners (corner_scripts.cpp, with the corner analysis's grip limits). It
# needs LMU's telemetry headers (LMU_SDK, from src\shared\telemetry\CMakeLists.txt). Without them, it says
# so and isn't built, like the PVR layout check, so that a build of every part goes on.

if(NOT LMU_SDK)
    message(STATUS "lmu_fake.exe needs LMU's telemetry headers: not built.")
    return()
endif()

add_executable(
    lmu_fake
    lmu_fake.cpp
    corner_scripts.cpp
    "${SIMOPTIX_SRC}/shared/telemetry/demo_lap.cpp"
    "${SIMOPTIX_SRC}/shared/telemetry/analyses/corner_analysis.cpp"
    "${SIMOPTIX_SRC}/shared/telemetry/analyses/corner_reference.cpp"
)

target_compile_options(lmu_fake PRIVATE /std:c++17 /EHsc /O2 /W3)
target_compile_definitions(lmu_fake PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
target_include_directories(lmu_fake PRIVATE "${LMU_SDK}" "${SIMOPTIX_SRC}")
target_link_options(lmu_fake PRIVATE /MANIFEST:NO)
target_link_libraries(lmu_fake PRIVATE winmm.lib)
set_target_properties(lmu_fake PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
