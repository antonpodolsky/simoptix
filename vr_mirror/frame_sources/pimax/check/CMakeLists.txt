# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# The layout check, bin\pvr_layout_check.exe (pvr_layout_check): compares the project's own PVR
# declarations (vr_mirror\frame_sources\pimax\pvr_interface.h) with the headers of Pimax's public PC
# SDK, and runs after each build of it. Only where that SDK is installed: by default in
# C:\Program Files\Pimax\Sdk\Include. The environment variable or the CMake variable PVR_SDK
# specifies another folder. Without it, says so and isn't built. Nothing else in the repo needs the SDK.

if(NOT PVR_SDK)
    set(PVR_SDK "$ENV{PVR_SDK}")
endif()

if(NOT PVR_SDK)
    set(PVR_SDK "C:/Program Files/Pimax/Sdk/Include")
endif()

if(NOT EXISTS "${PVR_SDK}/PVR_Interface.h")
    file(TO_NATIVE_PATH "${PVR_SDK}" pvr_sdk_shown)
    message(STATUS "Pimax's SDK headers not found in \"${pvr_sdk_shown}\": layout check skipped.")
    return()
endif()

add_executable(pvr_layout_check pvr_layout_check.cpp)
target_compile_options(pvr_layout_check PRIVATE /std:c++17 /EHsc /W3)
target_compile_definitions(pvr_layout_check PRIVATE NOMINMAX)
target_include_directories(pvr_layout_check PRIVATE "${SIMOPTIX_ROOT}" "${PVR_SDK}")
target_link_options(pvr_layout_check PRIVATE /MANIFEST:NO)
set_target_properties(pvr_layout_check PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/bin")
add_custom_command(TARGET pvr_layout_check POST_BUILD COMMAND pvr_layout_check VERBATIM)
