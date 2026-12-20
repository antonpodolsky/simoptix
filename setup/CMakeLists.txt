# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# SimOptix Setup, bin\simoptix_setup.exe (setup): one file that carries VR Mirror, Overlays and the
# OpenXR layer inside it, each with its manifest, the plugins with their sources' icons, and Overlays
# with the speech program and the files beside it (setup.rc), and installs them. setup_main.cpp starts
# it, setup_window.cpp is its window and setup_look.cpp draws it, setup_status.cpp decides from what
# setup_probe.cpp reads, and setup_install.cpp and setup_uninstall.cpp make the changes, through
# setup_payload.cpp, setup_signature.cpp, setup_registry.cpp and setup_system.cpp. setup_places.cpp
# says where each part goes.
# It depends on both plugins, because they check that they come from one build, on the speech program
# and on the layer. It carries the layer as it is in vr_mirror\frame_sources\openxr\bin. A signed layer
# there stays as it is while nothing that the layer is built from changes, because the build then
# doesn't link it again. If the build links the layer again (a new commit changes the version), that
# DLL is unsigned. After each build of setup, check_layer.ps1 shows a warning when the layer in it is
# not validly signed, or has a different version from setup. It links the C runtime in (/MT), so the
# exe needs nothing beside it. Its version goes into the exe's version resource (setup.rc) and the
# entry in Windows' installed apps.

set(bin "${CMAKE_CURRENT_SOURCE_DIR}/bin")
set(vr_mirror "${SIMOPTIX_ROOT}/vr_mirror/obs_plugin")
set(overlays "${SIMOPTIX_ROOT}/overlays/obs_plugin")
set(speech "${SIMOPTIX_ROOT}/overlays/speech/bin")
set(layer "${SIMOPTIX_ROOT}/vr_mirror/frame_sources/openxr/bin/XR_APILAYER_SIMOPTIX_frame_source")

add_executable(
    setup
    setup_main.cpp
    setup_window.cpp
    setup_controls.cpp
    setup_look.cpp
    setup_buttons.cpp
    setup_dialog.cpp
    setup_draw.cpp
    setup_theme.cpp
    setup_run.cpp
    setup_progress.cpp
    setup_questions.cpp
    setup_status.cpp
    setup_probe.cpp
    setup_install.cpp
    setup_uninstall.cpp
    setup_places.cpp
    setup_payload.cpp
    setup_signature.cpp
    setup_registry.cpp
    setup_system.cpp
)

target_compile_options(setup PRIVATE /std:c++17 /EHsc /O2 /W3)
target_compile_definitions(setup PRIVATE UNICODE _UNICODE NOMINMAX _CRT_SECURE_NO_WARNINGS)
target_include_directories(setup PRIVATE "${SIMOPTIX_ROOT}" "${SIMOPTIX_GENERATED}")

target_link_options(
    setup
    PRIVATE /MANIFEST:EMBED "/MANIFESTINPUT:${CMAKE_CURRENT_SOURCE_DIR}/setup.manifest" /MANIFESTUAC:NO
)

target_link_libraries(
    setup
    PRIVATE
        user32.lib
        gdi32.lib
        gdiplus.lib
        dwmapi.lib
        shell32.lib
        ole32.lib
        advapi32.lib
        version.lib
        wintrust.lib
        crypt32.lib
)

set_target_properties(
    setup
    PROPERTIES
        OUTPUT_NAME simoptix_setup
        RUNTIME_OUTPUT_DIRECTORY "${bin}"
        WIN32_EXECUTABLE TRUE
        LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/setup.manifest"
)

add_dependencies(setup version vr_mirror_obs_plugin overlays_obs_plugin speech openxr_layer)

set(icon "${CMAKE_CURRENT_BINARY_DIR}/setup.ico")

add_custom_command(
    OUTPUT "${icon}"
    COMMAND
        powershell -NoProfile -ExecutionPolicy Bypass -File "${CMAKE_CURRENT_SOURCE_DIR}/make_icon.ps1"
        "${icon}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/make_icon.ps1"
    COMMENT "Writing setup.ico"
    VERBATIM
)

# setup.rc and setup_parts.h list the icons by hand. This stops the configure step when one of a plugin's
# icons is missing from either list: each <name>.svg needs its resource, <part>_ICON_<NAME>, in setup.rc,
# and its entry with that resource in setup_parts.h. Both files escape each backslash of a path.
function(simoptix_check_setup_icons part)
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/setup.rc" rc_text)
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/setup_parts.h" parts_header_text)
    set(escaped_backslash [[\\]])
    set(missing "")

    foreach(svg IN LISTS ARGN)
        get_filename_component(name "${svg}" NAME_WE)
        string(TOUPPER "${part}_ICON_${name}" resource)
        file(RELATIVE_PATH svg_path "${CMAKE_CURRENT_SOURCE_DIR}" "${svg}")
        string(REPLACE "/" "${escaped_backslash}" svg_path "${svg_path}")

        set(resource_line "${resource} RCDATA \"${svg_path}\"")
        string(FIND "${rc_text}" "${resource_line}" resource_at)

        if(resource_at EQUAL -1)
            string(APPEND missing "\n  setup.rc: ${resource_line}")
        endif()

        set(entry "{L\"icons${escaped_backslash}${name}.svg\", L\"${resource}\"}")
        string(FIND "${parts_header_text}" "${entry}" entry_at)

        if(entry_at EQUAL -1)
            string(APPEND missing "\n  setup_parts.h: ${entry}")
        endif()
    endforeach()

    if(missing)
        message(FATAL_ERROR "SimOptix Setup doesn't have all of the plugins' icons. Add:${missing}")
    endif()
endfunction()

file(GLOB vr_mirror_icons CONFIGURE_DEPENDS "${vr_mirror}/data/icons/*.svg")
file(GLOB overlays_icons CONFIGURE_DEPENDS "${overlays}/data/icons/*.svg")

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS setup.rc setup_parts.h)
simoptix_check_setup_icons(VR_MIRROR ${vr_mirror_icons})
simoptix_check_setup_icons(OVERLAYS ${overlays_icons})

simoptix_resource(
    setup setup.rc
    INCLUDES "${SIMOPTIX_ROOT}" "${SIMOPTIX_GENERATED}" "${CMAKE_CURRENT_BINARY_DIR}"
    DEPENDS
        "${SIMOPTIX_BUILD}/version_info.rc"
        "${SIMOPTIX_VERSION_HEADER}"
        "${icon}"
        "$<TARGET_FILE:vr_mirror_obs_plugin>"
        "${vr_mirror}/bin/manifest.json"
        ${vr_mirror_icons}
        "$<TARGET_FILE:overlays_obs_plugin>"
        "${overlays}/bin/manifest.json"
        ${overlays_icons}
        "$<TARGET_FILE:speech>"
        "${speech}/sherpa-onnx-c-api.dll"
        "${speech}/onnxruntime.dll"
        "${speech}/onnxruntime_providers_shared.dll"
        "${speech}/coach_lexicon_us.txt"
        "${speech}/coach_lexicon_gb.txt"
        "${speech}/LICENSE.txt"
        "${speech}/THIRD_PARTY_LICENSES.txt"
        "${speech}/ONNXRUNTIME_NOTICES.txt"
        "${layer}.dll"
        "${layer}.json"
)

add_custom_command(
    TARGET setup POST_BUILD
    COMMAND
        powershell -NoProfile -ExecutionPolicy Bypass -File "${CMAKE_CURRENT_SOURCE_DIR}/check_layer.ps1"
        "${layer}.dll" "${SIMOPTIX_VERSION_HEADER}"
    VERBATIM
)
