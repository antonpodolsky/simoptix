# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# The build steps that the parts of the repo share, as CMake functions. The root CMakeLists.txt
# includes this file, and sets SIMOPTIX_BUILD (this folder) and SIMOPTIX_GENERATED (the build's folder
# for generated files) before it. simoptix_gtest also needs enable_testing(), include(GoogleTest) and the
# googletest target of the root CMakeLists.txt. Knows nothing about the parts.

# Compiles a .rc file into <target>_<name>.res in the build, and links it into the target. rc runs in
# the folder of the .rc file, so its relative paths stay as they are. A warning stops the build
# (rc.cmake). INCLUDES are rc's /i folders. DEPENDS are the files that the .rc file reads, which rc
# cannot report: the included .rc and .h files, and the files that it embeds.
function(simoptix_resource target rc_file)
    cmake_parse_arguments(PARSE_ARGV 2 arg "" "" "INCLUDES;DEPENDS")
    get_filename_component(rc_path "${rc_file}" ABSOLUTE)
    get_filename_component(rc_folder "${rc_path}" DIRECTORY)
    get_filename_component(name "${rc_path}" NAME_WE)
    set(res "${CMAKE_CURRENT_BINARY_DIR}/${target}_${name}.res")
    set(include_options "")

    foreach(folder IN LISTS arg_INCLUDES)
        list(APPEND include_options /i "${folder}")
    endforeach()

    add_custom_command(
        OUTPUT "${res}"
        COMMAND
            "${CMAKE_COMMAND}" -P "${SIMOPTIX_BUILD}/rc.cmake" --
            "${CMAKE_RC_COMPILER}" /nologo ${include_options} /fo "${res}" "${rc_path}"
        WORKING_DIRECTORY "${rc_folder}"
        DEPENDS "${rc_path}" ${arg_DEPENDS} "${SIMOPTIX_BUILD}/rc.cmake"
        COMMENT "Compiling the resources of ${name}.rc"
        VERBATIM
    )

    set_source_files_properties("${res}" PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
    target_sources(${target} PRIVATE "${res}")
endfunction()

# Writes a copy of a text file with the build's version filled in (fill_version.cmake), as part of the
# target's build.
function(simoptix_fill_version target template output)
    get_filename_component(template_path "${template}" ABSOLUTE)

    add_custom_command(
        OUTPUT "${output}"
        COMMAND
            "${CMAKE_COMMAND}" -DTEMPLATE=${template_path} -DOUTPUT=${output}
            -DHEADER=${SIMOPTIX_VERSION_HEADER} -P "${SIMOPTIX_BUILD}/fill_version.cmake"
        DEPENDS "${template_path}" "${SIMOPTIX_VERSION_HEADER}" "${SIMOPTIX_BUILD}/fill_version.cmake"
        COMMENT "Writing ${output}"
        VERBATIM
    )

    target_sources(${target} PRIVATE "${output}")
endfunction()

# An install step that copies an OBS plugin into OBS's plugin folder for all users, the install prefix
# (C:\ProgramData\obs-studio\plugins by default): the DLL into <name>\bin\64bit, and the manifest.json
# that the build wrote into the plugin's bin\, with the sources' icons from its data\icons, into
# <name>\data, where OBS 32 and later read them (install_obs_plugin.cmake). The install component is
# the plugin's name.
function(simoptix_install_obs_plugin target name)
    string(
        CONCAT code
        "set(SIMOPTIX_PLUGIN_NAME \"${name}\")\n"
        "set(SIMOPTIX_PLUGIN_DLL \"$<TARGET_FILE:${target}>\")\n"
        "set(SIMOPTIX_PLUGIN_FOLDER \"${CMAKE_CURRENT_SOURCE_DIR}\")\n"
        "include(\"${SIMOPTIX_BUILD}/install_obs_plugin.cmake\")\n"
    )

    install(CODE "${code}" COMPONENT ${name})
endfunction()

# Builds GoogleTest into the test program `target`, and makes each of its GoogleTest tests a CTest test
# when the build links it (gtest_discover_tests, which runs it with --gtest_list_tests). LABEL is the
# tests' CTest label (ctest -L <label>), TIMEOUT the seconds each may take, and PROPERTIES more CTest
# properties of each test (RUN_SERIAL TRUE, RESOURCE_LOCK <name>), with one value each. Each test writes
# its JUnit XML into the build folder's test_results\<label>\. A CTest test whose GoogleTest test no longer
# exists fails, where GoogleTest by default runs no test and passes.
function(simoptix_gtest target)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "LABEL;TIMEOUT" "PROPERTIES")
    target_link_libraries(${target} PRIVATE googletest)

    gtest_discover_tests(
        ${target}
        EXTRA_ARGS --gtest_fail_if_no_test_selected
        XML_OUTPUT_DIR "${CMAKE_BINARY_DIR}/test_results/${arg_LABEL}"
        DISCOVERY_TIMEOUT 30
        PROPERTIES LABELS ${arg_LABEL} TIMEOUT ${arg_TIMEOUT} ${arg_PROPERTIES}
    )
endfunction()
