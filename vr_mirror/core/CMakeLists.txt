# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# VR Mirror's core, for the hosts (the OBS plugin, the mirror app) and pipeline_replay:
# - pipeline, pipeline_md: the frame pipeline, a static library of pure logic. Thus pipeline_replay
#   links it without the PVR libraries and the D3D libraries. pipeline has cl's default C runtime (/MT)
#   for the mirror app and pipeline_replay, and pipeline_md has /MD for the OBS plugin.
# - core_common, core_adapters: the other .cpp files of core, as source lists. Each host compiles them
#   with its own options.
# - warp_hlsli: warp.hlsli as a C++ header (embed_text.ps1), for the hosts' shaders.
# Each new .cpp file of core goes into one of these lists.

set(
    pipeline_sources
    pipeline/pipeline.cpp
    pipeline/pipeline_builder.cpp
    pipeline/1_arrival_timing/grid_arrival_timing.cpp
    pipeline/1_arrival_timing/reported_arrival_timing.cpp
    pipeline/2_drawn_pose/arrival_slot_drawn_pose.cpp
    pipeline/2_drawn_pose/slot_check_drawn_pose.cpp
    pipeline/2_drawn_pose/slot_check_drawn_pose_lag.cpp
    pipeline/2_drawn_pose/cockpit_drawn_pose.cpp
    pipeline/2_drawn_pose/cockpit_drawn_pose_shift.cpp
    pipeline/2_drawn_pose/reported_drawn_pose.cpp
    pipeline/3_frame_picker/fixed_delay_picker.cpp
    pipeline/3_frame_picker/fixed_delay_picker_ahead.cpp
    pipeline/3_frame_picker/newest_frame_picker.cpp
    pipeline/3_frame_picker/held_frame_picker.cpp
    pipeline/4_smoothing/instant_smoothing.cpp
    pipeline/4_smoothing/lookahead_smoothing.cpp
    pipeline/image_room/image_room.cpp
    pipeline/5_warp/rotation_warp.cpp
    pipeline/observer/stamp_trace_observer.cpp
)

foreach(variant pipeline pipeline_md)
    add_library(${variant} STATIC ${pipeline_sources})
    target_compile_options(${variant} PRIVATE /std:c++17 /EHsc /O2 /W3)
    target_compile_definitions(${variant} PRIVATE NOMINMAX)
    target_include_directories(${variant} PRIVATE "${SIMOPTIX_ROOT}" "${CMAKE_CURRENT_SOURCE_DIR}")
    set_target_properties(${variant} PROPERTIES STATIC_LIBRARY_OPTIONS /WX)
endforeach()

set_target_properties(pipeline_md PROPERTIES MSVC_RUNTIME_LIBRARY MultiThreadedDLL)

add_library(core_common INTERFACE)
target_sources(core_common INTERFACE "${SIMOPTIX_ROOT}/shared/log.cpp")

add_library(core_adapters INTERFACE)

target_sources(
    core_adapters
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/adapters/d3d/frame_copy.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/adapters/d3d/thumbnail.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/adapters/d3d/drawn_pose_feed.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/adapters/system/trace_writer.cpp"
)

set(warp_hlsli "${SIMOPTIX_GENERATED}/warp_hlsli.h")

add_custom_command(
    OUTPUT "${warp_hlsli}"
    COMMAND
        powershell -NoProfile -ExecutionPolicy Bypass -File "${CMAKE_CURRENT_SOURCE_DIR}/build/embed_text.ps1"
        "${CMAKE_CURRENT_SOURCE_DIR}/pipeline/5_warp/warp.hlsli" "${warp_hlsli}" kWarpHlsli
    DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/pipeline/5_warp/warp.hlsli"
        "${CMAKE_CURRENT_SOURCE_DIR}/build/embed_text.ps1"
    COMMENT "Writing warp_hlsli.h"
    VERBATIM
)

add_custom_target(warp_hlsli DEPENDS "${warp_hlsli}")
