# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# Writes SimOptix's version as a C header, simoptix_version.h, for the build. The root CMakeLists.txt
# runs it at each build (the target version), and the targets that make a shipped file include the
# header: both plugins, the speech program, the OpenXR layer and setup. It writes the header only when
# the version changes, so a build with no change compiles nothing again.
# The version is the number in version.txt at the repo's root, major.minor.patch (SemVer). A build that
# isn't exactly on that version's release tag, v<version>, adds the commits since the newest release
# tag and the commit as SemVer build metadata: 0.1.0+12.gabc1234, as git describe --tags prints them.
# Before the first release tag, the commits are counted from the first. Changes to tracked files
# that aren't committed add .dirty. A copy of the repo without git has the version 0.1.0+unknown.
# The header defines:
#   SIMOPTIX_VERSION             that string
#   SIMOPTIX_VERSION_MAJOR, SIMOPTIX_VERSION_MINOR, SIMOPTIX_VERSION_PATCH
#   SIMOPTIX_VERSION_COMMITS     the commits since the release tag, the file version's fourth number
#   SIMOPTIX_FILE_VERSION        the file version, major.minor.patch.commits, as Windows shows it
#   SIMOPTIX_FILE_VERSION_PARTS  the same four numbers with commas, for a VERSIONINFO resource
# Stops the build and says why when version.txt isn't three numbers (minor and patch below 1000), or
# when the commit carries the release tag of another version and nothing is changed.
# Knows nothing about what is built.
# Usage: cmake -DROOT=<repo> -DHEADER=<simoptix_version.h> -P version.cmake

file(TO_NATIVE_PATH "${ROOT}/version.txt" version_file)
file(READ "${ROOT}/version.txt" version_text)
string(REGEX REPLACE "[\r\n]+$" "" version_text "${version_text}")

set(number "(0|[1-9][0-9]*)")

if(NOT version_text MATCHES "^${number}\\.${number}\\.${number}$")
    message(FATAL_ERROR "error: \"${version_file}\" must hold one version, three numbers like 0.1.0.")
endif()

set(major ${CMAKE_MATCH_1})
set(minor ${CMAKE_MATCH_2})
set(patch ${CMAKE_MATCH_3})

if(major GREATER_EQUAL 2000 OR minor GREATER_EQUAL 1000 OR patch GREATER_EQUAL 1000)
    message(
        FATAL_ERROR
        "error: the version in \"${version_file}\" is too large.\n"
        "The major number must be below 2000, the minor and patch numbers below 1000."
    )
endif()

set(release "${major}.${minor}.${patch}")

# Each git command that fails (no git, or a copy of the repo without its history) leaves its value
# empty.
function(read_git out_var)
    execute_process(
        COMMAND git -C "${ROOT}" ${ARGN}
        OUTPUT_VARIABLE output
        RESULT_VARIABLE result
        ERROR_QUIET
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )

    if(NOT result EQUAL 0)
        set(output "")
    endif()

    set(${out_var} "${output}" PARENT_SCOPE)
endfunction()

read_git(commit rev-parse --short HEAD)
read_git(tag describe --tags --match "v[0-9]*" --abbrev=0)
read_git(changes status --porcelain --untracked-files=no)
set(commits 0)

if(tag)
    read_git(commits rev-list --count ${tag}..HEAD)
elseif(commit)
    read_git(commits rev-list --count HEAD)
endif()

if(commits STREQUAL "")
    set(commits 0)
endif()

if(tag AND commits EQUAL 0 AND changes STREQUAL "" AND NOT tag STREQUAL "v${release}")
    message(FATAL_ERROR "error: this commit is tagged ${tag}, but version.txt says ${release}.")
endif()

set(meta "")

if(NOT commit)
    set(meta "unknown")
elseif(NOT changes STREQUAL "")
    set(meta "${commits}.g${commit}.dirty")
elseif(NOT commits EQUAL 0)
    set(meta "${commits}.g${commit}")
endif()

set(version "${release}")

if(meta)
    set(version "${release}+${meta}")
endif()

set(file_version "${release}.${commits}")
string(REPLACE "." "," file_version_parts "${file_version}")

string(
    CONCAT header
    "// Written by shared\\build\\version.cmake for this build, from version.txt and git. Not committed.\n"
    "#pragma once\n"
    "#define SIMOPTIX_VERSION \"${version}\"\n"
    "#define SIMOPTIX_VERSION_MAJOR ${major}\n"
    "#define SIMOPTIX_VERSION_MINOR ${minor}\n"
    "#define SIMOPTIX_VERSION_PATCH ${patch}\n"
    "#define SIMOPTIX_VERSION_COMMITS ${commits}\n"
    "#define SIMOPTIX_FILE_VERSION \"${file_version}\"\n"
    "#define SIMOPTIX_FILE_VERSION_PARTS ${file_version_parts}\n"
)

set(old_header "")

if(EXISTS "${HEADER}")
    file(READ "${HEADER}" old_header)
endif()

if(NOT header STREQUAL old_header)
    file(WRITE "${HEADER}" "${header}")
endif()

message("SimOptix ${version}")
