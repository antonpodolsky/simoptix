# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# The layout check, bin\pvr_layout_check.exe (pvr_layout_check): compares the project's own PVR
# declarations (src\vr_mirror\frame_sources\pimax\pvr_interface.h) with the headers of Pimax's public
# PC SDK while it compiles, where that SDK is installed: by default in C:\Program
# Files\Pimax\Sdk\Include. The environment variable or the CMake variable PVR_SDK specifies another
# folder. Its GoogleTest test (label layout_check) passes when it compiled with the SDK's headers.
# Without them it is built with no check, and its test is skipped. Nothing else in the repo needs the
# SDK.

if(NOT PVR_SDK)
    set(PVR_SDK "$ENV{PVR_SDK}")
endif()

if(NOT PVR_SDK)
    set(PVR_SDK "C:/Program Files/Pimax/Sdk/Include")
endif()

add_executable(pvr_layout_check pvr_layout_test.cpp "${googletest_root}/googletest/src/gtest_main.cc")
target_compile_options(pvr_layout_check PRIVATE /std:c++17 /EHsc /W3)
target_compile_definitions(pvr_layout_check PRIVATE NOMINMAX)
target_include_directories(pvr_layout_check PRIVATE "${SIMOPTIX_SRC}")

if(EXISTS "${PVR_SDK}/PVR_Interface.h")
    target_compile_definitions(pvr_layout_check PRIVATE SIMOPTIX_PVR_SDK)
    target_include_directories(pvr_layout_check PRIVATE "${PVR_SDK}")
else()
    file(TO_NATIVE_PATH "${PVR_SDK}" pvr_sdk_shown)
    message(STATUS "Pimax's SDK headers not found in \"${pvr_sdk_shown}\": the layout check is skipped.")
endif()

target_link_options(pvr_layout_check PRIVATE /MANIFEST:NO)
set_target_properties(pvr_layout_check PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/bin")
simoptix_gtest(pvr_layout_check LABEL layout_check TIMEOUT 60)
