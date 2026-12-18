# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# Runs the resource compiler, and stops the build when it shows a warning ("warning RC4005:"), as /WX
# does for cl and link. rc has no such option. simoptix_resource (simoptix.cmake) runs each .rc file of
# the repo through this script. Knows nothing about the resources.
# Usage: cmake -P rc.cmake -- <rc.exe> <rc's arguments>

set(command "")
math(EXPR last "${CMAKE_ARGC} - 1")

# CMAKE_ARGV0 to 3 are cmake, -P, this script and --.
foreach(i RANGE 4 ${last})
    list(APPEND command "${CMAKE_ARGV${i}}")
endforeach()

execute_process(COMMAND ${command} OUTPUT_VARIABLE output ERROR_VARIABLE output RESULT_VARIABLE result)

if(NOT output STREQUAL "")
    message("${output}")
endif()

if(NOT result EQUAL 0)
    message(FATAL_ERROR "error: the resource compiler failed (${result}).")
endif()

if(output MATCHES "warning [A-Z]+[0-9]+:")
    # The .res file that rc wrote stays out of the next build, as link /WX writes no output.
    list(FIND command /fo fo_index)
    math(EXPR res_index "${fo_index} + 1")
    list(GET command ${res_index} res)
    file(REMOVE "${res}")
    message(FATAL_ERROR "error: a warning of the resource compiler stops the build.")
endif()
