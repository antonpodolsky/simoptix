# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# The mirror app, simoptix_vr_mirror.exe beside its sources (mirror_app): the window host (main.cpp:
# the loop; window_output.cpp: the device, swap chain and warp shader; mirror_app_settings.cpp:
# simoptix_vr_mirror.ini; frame_hold.cpp: the held frames; precise_wait.cpp: the timer waits) plus the
# frame sources (Pimax, OpenXR and the demo), VR Mirror's core (src\vr_mirror\core) and src\shared\.
# mirror_app_dev builds the same program as simoptix_vr_mirror_dev.exe, to test a build while
# simoptix_vr_mirror.exe is running. Only a build of that target builds it.

set(sources main.cpp window_output.cpp mirror_app_settings.cpp frame_hold.cpp precise_wait.cpp)

foreach(target mirror_app mirror_app_dev)
    add_executable(
        ${target}
        ${sources}
        "${SIMOPTIX_SRC}/shared/local_files.cpp"
        "${SIMOPTIX_SRC}/shared/text_raster.cpp"
        "${SIMOPTIX_SRC}/shared/trace_writer.cpp"
    )

    target_compile_options(${target} PRIVATE /std:c++17 /EHsc /O2 /W3)
    target_compile_definitions(${target} PRIVATE UNICODE _UNICODE NOMINMAX)

    target_include_directories(
        ${target}
        PRIVATE
            "${SIMOPTIX_SRC}"
            "${SIMOPTIX_SRC}/vr_mirror/core"
            "${SIMOPTIX_ROOT}/third_party/openxr"
            "${SIMOPTIX_GENERATED}"
    )

    target_link_options(${target} PRIVATE /MANIFEST:NO)

    target_link_libraries(
        ${target}
        PRIVATE
            core_common
            pipeline
            core_adapters
            pimax_frame_source
            openxr_frame_source
            demo_frame_source
            d3d11.lib
            dxgi.lib
            d3dcompiler.lib
            winmm.lib
            user32.lib
            dwmapi.lib
            mfplat.lib
            mfreadwrite.lib
            mfuuid.lib
            ole32.lib
            propsys.lib
            advapi32.lib
            dwrite.lib
    )

    set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
    add_dependencies(${target} warp_hlsli)
endforeach()

set_target_properties(
    mirror_app
    PROPERTIES OUTPUT_NAME simoptix_vr_mirror
)

set_target_properties(
    mirror_app_dev
    PROPERTIES OUTPUT_NAME simoptix_vr_mirror_dev EXCLUDE_FROM_ALL TRUE
)
