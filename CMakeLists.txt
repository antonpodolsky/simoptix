# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# Builds every part of SimOptix: both OBS plugins, the Coach Overlay's speech program, the mirror app,
# the e2e tests and their fakes, the fake LMU, the OpenXR layer and its check program, SimOptix Setup,
# the recording analysis's programs, the test game and the PVR layout check. Each part's
# CMakeLists.txt builds its own files with the same cl and link options for each target. Visual Studio
# 2019 or later, 64-bit, with the Ninja generator (CMakePresets.json). tools\build\build.ps1 sets up
# the compiler and runs the build.
# What each part builds stays in its own folder, where the tests, setup and the install steps read
# it: in its bin\, or for the mirror app, the fake LMU and the analysis programs, beside its sources.
# The objects and the generated files go into the build folder, with CTest's list of the tests:
# each test program's GoogleTest tests (third_party\googletest), with its label.
# A warning of the compiler, the linker or the resource compiler stops the build (/WX, rc.cmake).
cmake_minimum_required(VERSION 3.21)

set(CMAKE_USER_MAKE_RULES_OVERRIDE "${CMAKE_CURRENT_SOURCE_DIR}/tools/build/msvc_flags.cmake")
project(SimOptix LANGUAGES CXX RC)

if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "SimOptix builds only with 64-bit MSVC: Visual Studio 2019 or later.")
endif()

if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX "C:/ProgramData/obs-studio/plugins" CACHE PATH "OBS's plugin folder" FORCE)
endif()

set(SIMOPTIX_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
set(SIMOPTIX_SRC "${SIMOPTIX_ROOT}/src")
set(SIMOPTIX_BUILD "${SIMOPTIX_ROOT}/tools/build")
set(SIMOPTIX_GENERATED "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(SIMOPTIX_VERSION_HEADER "${SIMOPTIX_GENERATED}/simoptix_version.h")
include("${SIMOPTIX_BUILD}/simoptix.cmake")

# cl's default C runtime, /MT. The OBS plugins set /MD, as OBS does.
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
add_compile_options(/WX)
add_link_options(/WX)

# The version header, at each build (version.cmake). Each target that includes it depends on this
# target.
add_custom_target(
    version ALL
    COMMAND "${CMAKE_COMMAND}" -DROOT=${SIMOPTIX_ROOT} -DHEADER=${SIMOPTIX_VERSION_HEADER}
            -P "${SIMOPTIX_BUILD}/version.cmake"
    BYPRODUCTS "${SIMOPTIX_VERSION_HEADER}"
    COMMENT "Writing the version"
    VERBATIM
)

# OBS's import library, from the functions that the plugins can call.
set(SIMOPTIX_OBS_LIB "${SIMOPTIX_GENERATED}/obs.lib")

add_custom_command(
    OUTPUT "${SIMOPTIX_OBS_LIB}"
    COMMAND
        "${CMAKE_AR}" /nologo /WX /def:${SIMOPTIX_SRC}/shared/obs_lib/obs.def /machine:x64
        /out:${SIMOPTIX_OBS_LIB}
    DEPENDS "${SIMOPTIX_SRC}/shared/obs_lib/obs.def"
    COMMENT "Writing OBS's import library"
    VERBATIM
)

add_custom_target(obs_lib DEPENDS "${SIMOPTIX_OBS_LIB}")

# The tests. CTest runs them (ctest --test-dir build), each GoogleTest test as a test of its own
# (simoptix_gtest, simoptix.cmake).
enable_testing()
include(GoogleTest)

# GoogleTest and its matchers (third_party\googletest), as a source list for the tests. Each test
# compiles them with its own options, so the e2e runner gets them as C++20 where it is built as C++20.
# A test program with no options of its own also compiles GoogleTest's main function (gtest_main.cc).
set(googletest_root "${SIMOPTIX_ROOT}/third_party/googletest")
add_library(googletest INTERFACE)

target_sources(
    googletest
    INTERFACE
        "${googletest_root}/googletest/src/gtest-all.cc"
        "${googletest_root}/googlemock/src/gmock-all.cc"
)

target_include_directories(
    googletest
    INTERFACE
        "${googletest_root}/googletest/include"
        "${googletest_root}/googletest"
        "${googletest_root}/googlemock/include"
        "${googletest_root}/googlemock"
)

# In the sequence of the dev skill's build table.
add_subdirectory(src/vr_mirror/core)
add_subdirectory(src/vr_mirror/frame_sources/pimax)
add_subdirectory(src/vr_mirror/frame_sources/openxr)
add_subdirectory(src/vr_mirror/frame_sources/demo)
add_subdirectory(src/shared/telemetry)
add_subdirectory(src/vr_mirror/obs_plugin)
add_subdirectory(src/overlays/speech)
add_subdirectory(src/overlays/obs_plugin)
add_subdirectory(src/vr_mirror/mirror_app)
add_subdirectory(src/vr_mirror/e2e)
add_subdirectory(src/overlays/e2e)
add_subdirectory(src/vr_mirror/frame_sources/pimax/check)
add_subdirectory(src/vr_mirror/recording_analysis)
add_subdirectory(tools/test_game)
add_subdirectory(setup)
