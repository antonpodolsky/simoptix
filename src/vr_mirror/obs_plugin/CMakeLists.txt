# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# SimOptix: VR Mirror, bin\simoptix_vr_mirror.dll (vr_mirror_obs_plugin): the OBS source SimOptix:
# Pimax Mirror (plugin.cpp, its settings as OBS saves them in source_settings.cpp; drawn by
# mirror_view.cpp with the effect in warp_effect.cpp, its empty state by empty_state.cpp with
# src\shared\text_raster.cpp, its text by empty_state_text.cpp and the facts on it by setup_facts.cpp
# with video_memory.cpp, its frames copied by frame_ring.cpp, its frame source started and stopped by
# session_worker.cpp, the audio kept in step with its view by audio_sync.cpp, the game's sound by
# auto_sync\*.cpp, the file beside each recording by recording_notes.cpp), and its race auto-record
# (race_auto_record\race_recorder.cpp decides when, race_auto_record\auto_record.cpp starts and stops
# OBS's recording), the lap recorder for the demo (lap_recorder\: lap_finder.cpp finds the lap,
# lap_video.cpp encodes it, lap_recorder.cpp runs both). Plus the frame sources (Pimax, OpenXR and the
# demo), VR Mirror's core (src\vr_mirror\core) and src\shared\ (the view's delay the plugins share, the crash
# dump, the files kept in %LOCALAPPDATA%\simoptix, the writer of the debug trace files (for example
# the frame trace), and the game's telemetry, src\shared\telemetry, which also finds LMU's headers: without
# them the plugin builds without LMU, and race auto-record reads no game).
# Its version goes into the DLL's version resource (version.rc), and into bin\manifest.json from
# manifest.json, for OBS 32 and later.
# It links against OBS through the import library made from src\shared\obs_lib\obs.def (the functions
# OBS 32.2.2's obs.dll exports). cmake --install copies it into OBS's plugin folder
# (simoptix_install_obs_plugin).

set(bin "${CMAKE_CURRENT_SOURCE_DIR}/bin")

add_library(
    vr_mirror_obs_plugin SHARED
    plugin.cpp
    source_settings.cpp
    mirror_view.cpp
    video_memory.cpp
    setup_facts.cpp
    warp_effect.cpp
    empty_state.cpp
    empty_state_text.cpp
    frame_ring.cpp
    session_worker.cpp
    audio_sync.cpp
    recording_notes.cpp
    auto_sync/auto_sync.cpp
    auto_sync/auto_sync_values.cpp
    auto_sync/audio_tap.cpp
    auto_sync/tracking_grid.cpp
    auto_sync/sync_setup.cpp
    auto_sync/hover_sync_measure.cpp
    auto_sync/hover_highlight.cpp
    auto_sync/hover_tick.cpp
    auto_sync/hover_tally.cpp
    race_auto_record/race_recorder.cpp
    race_auto_record/auto_record.cpp
    lap_recorder/lap_finder.cpp
    lap_recorder/lap_video.cpp
    lap_recorder/lap_recorder.cpp
    "${SIMOPTIX_SRC}/shared/shared_memory.cpp"
    "${SIMOPTIX_SRC}/shared/program_delay.cpp"
    "${SIMOPTIX_SRC}/shared/crash_dump.cpp"
    "${SIMOPTIX_SRC}/shared/local_files.cpp"
    "${SIMOPTIX_SRC}/shared/text_raster.cpp"
    "${SIMOPTIX_SRC}/shared/trace_writer.cpp"
)

target_compile_options(vr_mirror_obs_plugin PRIVATE /std:c++17 /EHsc /O2 /W3)
target_compile_definitions(vr_mirror_obs_plugin PRIVATE UNICODE _UNICODE NOMINMAX _CRT_SECURE_NO_WARNINGS)

target_include_directories(
    vr_mirror_obs_plugin
    PRIVATE
        "${SIMOPTIX_SRC}"
        "${SIMOPTIX_SRC}/vr_mirror/core"
        "${SIMOPTIX_ROOT}/third_party/obs-32.2.2/libobs"
        "${SIMOPTIX_ROOT}/third_party/openxr"
        "${SIMOPTIX_GENERATED}"
)

target_link_options(vr_mirror_obs_plugin PRIVATE /MANIFEST:NO)

target_link_libraries(
    vr_mirror_obs_plugin
    PRIVATE
        telemetry
        core_common
        pipeline_md
        core_adapters
        pimax_frame_source
        openxr_frame_source
        demo_frame_source
        "${SIMOPTIX_OBS_LIB}"
        d3d11.lib
        dxgi.lib
        winmm.lib
        user32.lib
        d3dcompiler.lib
        dbghelp.lib
        dwrite.lib
        mfplat.lib
        mfreadwrite.lib
        mfuuid.lib
        ole32.lib
        propsys.lib
        advapi32.lib
        shell32.lib
)

set_target_properties(
    vr_mirror_obs_plugin
    PROPERTIES
        OUTPUT_NAME simoptix_vr_mirror
        RUNTIME_OUTPUT_DIRECTORY "${bin}"
        MSVC_RUNTIME_LIBRARY MultiThreadedDLL
)

add_dependencies(vr_mirror_obs_plugin version obs_lib warp_hlsli)

simoptix_resource(
    vr_mirror_obs_plugin version.rc
    INCLUDES "${SIMOPTIX_ROOT}" "${SIMOPTIX_GENERATED}"
    DEPENDS "${SIMOPTIX_BUILD}/version_info.rc" "${SIMOPTIX_VERSION_HEADER}"
)

simoptix_fill_version(vr_mirror_obs_plugin manifest.json "${bin}/manifest.json")
simoptix_install_obs_plugin(vr_mirror_obs_plugin simoptix_vr_mirror)
