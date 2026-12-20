# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# Clears the compiler and linker options that CMake adds to each target of MSVC by default
# (/DWIN32 /D_WINDOWS /GR /EHsc, /O2 /Ob2 /DNDEBUG for Release, /machine:x64, /INCREMENTAL:NO, and a
# list of Windows libraries). Each target of the repo sets all of its options itself, so its cl and
# link lines are the same in every configuration. The root CMakeLists.txt sets
# CMAKE_USER_MAKE_RULES_OVERRIDE to this file. CMake reads it after its own defaults, before it writes
# them into the cache. Knows nothing about the targets.

set(CMAKE_CXX_FLAGS_INIT "")
set(CMAKE_CXX_STANDARD_LIBRARIES_INIT "")
set(CMAKE_EXE_LINKER_FLAGS_INIT "")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "")
set(CMAKE_STATIC_LINKER_FLAGS_INIT "")

foreach(config DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
    set(CMAKE_CXX_FLAGS_${config}_INIT "")
    set(CMAKE_EXE_LINKER_FLAGS_${config}_INIT "")
    set(CMAKE_SHARED_LINKER_FLAGS_${config}_INIT "")
    set(CMAKE_MODULE_LINKER_FLAGS_${config}_INIT "")
    set(CMAKE_STATIC_LINKER_FLAGS_${config}_INIT "")
endforeach()
