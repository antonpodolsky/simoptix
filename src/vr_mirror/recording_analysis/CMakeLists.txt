# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# The recording analysis's programs, beside their sources: patch_shift.exe (used by window.py) and
# grid_shift.exe (used by analyse_recording.py, with OpenMP).

foreach(target patch_shift grid_shift)
    add_executable(${target} ${target}.cpp)
    target_compile_options(${target} PRIVATE /std:c++17 /EHsc /O2 /W3)
    target_link_options(${target} PRIVATE /MANIFEST:NO)
    set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endforeach()

target_compile_options(grid_shift PRIVATE /openmp)
