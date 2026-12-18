# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# Writes a copy of a text file with the build's version filled in, from the simoptix_version.h that
# version.cmake wrote: @SIMOPTIX_VERSION@ becomes SIMOPTIX_VERSION, and @SIMOPTIX_VERSION_NUMBER@
# becomes major * 1000000 + minor * 1000 + patch, one decimal number (0.1.0 is 1000). The copy has the
# bytes of the file, with only these two changes. It is written only when it changes.
# Used for the OBS plugins' manifest.json and the OpenXR layer's manifest.
# Usage: cmake -DTEMPLATE=<file> -DOUTPUT=<copy> -DHEADER=<simoptix_version.h> -P fill_version.cmake

file(READ "${HEADER}" header)

if(NOT header MATCHES "#define SIMOPTIX_VERSION \"([^\"]+)\"")
    message(FATAL_ERROR "error: ${HEADER} has no SIMOPTIX_VERSION: run shared\\build\\version.cmake first.")
endif()

set(version "${CMAKE_MATCH_1}")
set(parts "")

foreach(part MAJOR MINOR PATCH)
    string(REGEX MATCH "#define SIMOPTIX_VERSION_${part} ([0-9]+)" ignored "${header}")
    list(APPEND parts "${CMAKE_MATCH_1}")
endforeach()

list(GET parts 0 major)
list(GET parts 1 minor)
list(GET parts 2 patch)
math(EXPR version_number "${major} * 1000000 + ${minor} * 1000 + ${patch}")

file(READ "${TEMPLATE}" text)
string(REPLACE "@SIMOPTIX_VERSION_NUMBER@" "${version_number}" text "${text}")
string(REPLACE "@SIMOPTIX_VERSION@" "${version}" text "${text}")

if(text MATCHES "@SIMOPTIX_")
    message(FATAL_ERROR "error: ${TEMPLATE} has a placeholder that fill_version.cmake doesn't know.")
endif()

set(old_text "")

if(EXISTS "${OUTPUT}")
    file(READ "${OUTPUT}" old_text)
endif()

if(NOT text STREQUAL old_text)
    file(WRITE "${OUTPUT}" "${text}")
endif()
