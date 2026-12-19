# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# SimOptix: Overlays, bin\simoptix_overlays.dll (overlays_obs_plugin): plugin.cpp registers the
# G-meter (overlays\gmeter\gmeter_source.cpp: SimOptix: G-Meter Overlay, drawn by meter_chrono.cpp or
# meter_oled.cpp with meter_dot.cpp, its image layers embedded by gmeter.rc from its design folder),
# the performance overlay (overlays\performance\performance_source.cpp: SimOptix: Performance Overlay,
# drawn by performance_theme.cpp, its image layers embedded by performance.rc, the frame times it
# reads from shared\performance) and the Coach Overlay (overlays\coach\coach_source.cpp: SimOptix:
# Coach Overlay, drawn by coach_theme.cpp from coach_view.cpp, its image layers embedded by coach.rc,
# what it logs, speaks and shows from coach_reports.cpp, its Voice setting in coach_voice_setting.cpp, its
# voice's lines from coach_voice.cpp, spoken by the speech program in overlays\speech, which
# speech_client.cpp starts). What any overlay uses is in overlays\common: shapes (meter_draw.cpp), labels
# (meter_text.cpp, their text rasterised by shared\text_raster.cpp with DirectWrite), image layers
# (meter_image.cpp), the box on the canvas (overlay_box.cpp) and the Properties preview
# (properties_preview.cpp).
# Telemetry is shared\telemetry (the model, the one reader both plugins share and the games it reads),
# which also finds LMU's headers (without them the plugin builds without LMU and reads no game). The
# G-meter's demo lap is shared\telemetry\demo_lap.cpp, and demo_telemetry.cpp beside it adds the computed
# data to the lap's samples. Plus the rest of shared\ (logging, the view's delay the plugins share, the
# crash dump, the files kept in %LOCALAPPDATA%\simoptix, and the writer of the debug trace files, for
# example for LMU's full telemetry).
# Its version goes into the DLL's version resource (version.rc), and into bin\manifest.json from
# manifest.json, for OBS 32 and later.
# It links against OBS through the import library made from shared\obs_lib\obs.def (the functions
# OBS 32.2.2's obs.dll exports). cmake --install copies it into OBS's plugin folder
# (simoptix_install_obs_plugin).

set(bin "${CMAKE_CURRENT_SOURCE_DIR}/bin")
set(gmeter "${SIMOPTIX_ROOT}/overlays/gmeter")
set(common "${SIMOPTIX_ROOT}/overlays/common")
set(performance "${SIMOPTIX_ROOT}/overlays/performance")
set(coach "${SIMOPTIX_ROOT}/overlays/coach")

add_library(
    overlays_obs_plugin SHARED
    plugin.cpp
    "${SIMOPTIX_ROOT}/shared/telemetry/demo_lap.cpp"
    "${SIMOPTIX_ROOT}/shared/telemetry/demo_telemetry.cpp"
    "${gmeter}/gmeter_source.cpp"
    "${gmeter}/meter_chrono.cpp"
    "${gmeter}/meter_oled.cpp"
    "${gmeter}/meter_dot.cpp"
    "${performance}/performance_source.cpp"
    "${performance}/performance_theme.cpp"
    "${performance}/performance_view.cpp"
    "${coach}/coach_reports.cpp"
    "${coach}/coach_source.cpp"
    "${coach}/coach_theme.cpp"
    "${coach}/coach_view.cpp"
    "${coach}/coach_voice.cpp"
    "${coach}/coach_voice_setting.cpp"
    "${coach}/speech_client.cpp"
    "${SIMOPTIX_ROOT}/shared/performance/performance_reader.cpp"
    "${SIMOPTIX_ROOT}/shared/performance/performance_reading.cpp"
    "${common}/meter_draw.cpp"
    "${common}/meter_text.cpp"
    "${common}/meter_image.cpp"
    "${common}/overlay_box.cpp"
    "${common}/properties_preview.cpp"
    "${SIMOPTIX_ROOT}/shared/text_raster.cpp"
    "${SIMOPTIX_ROOT}/shared/log.cpp"
    "${SIMOPTIX_ROOT}/shared/shared_memory.cpp"
    "${SIMOPTIX_ROOT}/shared/program_delay.cpp"
    "${SIMOPTIX_ROOT}/shared/crash_dump.cpp"
    "${SIMOPTIX_ROOT}/shared/local_files.cpp"
    "${SIMOPTIX_ROOT}/shared/trace_writer.cpp"
)

target_compile_options(overlays_obs_plugin PRIVATE /std:c++17 /EHsc /O2 /W3)
target_compile_definitions(overlays_obs_plugin PRIVATE UNICODE _UNICODE NOMINMAX _CRT_SECURE_NO_WARNINGS)

target_include_directories(
    overlays_obs_plugin
    PRIVATE
        "${SIMOPTIX_ROOT}"
        "${gmeter}"
        "${common}"
        "${performance}"
        "${coach}"
        "${SIMOPTIX_GENERATED}"
        "${SIMOPTIX_ROOT}/third_party/obs-32.2.2/libobs"
)

target_link_options(overlays_obs_plugin PRIVATE /MANIFEST:NO)

target_link_libraries(
    overlays_obs_plugin
    PRIVATE
        telemetry
        "${SIMOPTIX_OBS_LIB}"
        shlwapi.lib
        dwrite.lib
        d3d11.lib
        user32.lib
        gdi32.lib
        gdiplus.lib
        dbghelp.lib
        ole32.lib
)

set_target_properties(
    overlays_obs_plugin
    PROPERTIES
        OUTPUT_NAME simoptix_overlays
        RUNTIME_OUTPUT_DIRECTORY "${bin}"
        MSVC_RUNTIME_LIBRARY MultiThreadedDLL
)

# The plugin starts the speech program, which an install puts into its data\speech\
# (overlays\speech\CMakeLists.txt).
add_dependencies(overlays_obs_plugin version obs_lib speech)

simoptix_resource(
    overlays_obs_plugin "${gmeter}/gmeter.rc"
    INCLUDES "${gmeter}"
    DEPENDS
        "${gmeter}/design/gmeter_base.png"
        "${gmeter}/design/gmeter_glass.png"
        "${gmeter}/design/gmeter_oled_base.png"
)

simoptix_resource(
    overlays_obs_plugin "${performance}/performance.rc"
    INCLUDES "${performance}"
    DEPENDS
        "${performance}/design/perf_chrono_base.png"
        "${performance}/design/perf_chrono_glass.png"
        "${performance}/design/perf_oled_base.png"
)

simoptix_resource(
    overlays_obs_plugin "${coach}/coach.rc"
    INCLUDES "${coach}"
    DEPENDS
        "${coach}/design/coach_chrono_base.png"
        "${coach}/design/coach_chrono_glass.png"
        "${coach}/design/coach_oled_base.png"
)

simoptix_resource(
    overlays_obs_plugin version.rc
    INCLUDES "${SIMOPTIX_ROOT}" "${SIMOPTIX_GENERATED}"
    DEPENDS "${SIMOPTIX_BUILD}/version_info.rc" "${SIMOPTIX_VERSION_HEADER}"
)

simoptix_fill_version(overlays_obs_plugin manifest.json "${bin}/manifest.json")
simoptix_install_obs_plugin(overlays_obs_plugin simoptix_overlays)
