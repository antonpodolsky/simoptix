# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# Copies one OBS plugin into OBS's plugin folder for all users: the DLL into <name>\bin\64bit,
# manifest.json into <name>\data and the sources' icons into <name>\data\icons. cmake --install runs it
# for each plugin, with the variables that simoptix_install_obs_plugin (simoptix.cmake) sets:
#   SIMOPTIX_PLUGIN_NAME    the plugin's name, simoptix_vr_mirror or simoptix_overlays
#   SIMOPTIX_PLUGIN_DLL     the built DLL
#   SIMOPTIX_PLUGIN_FOLDER  the plugin's folder in the repo, with bin\manifest.json and data\icons\
# OBS must be closed, because it holds the DLL. Knows nothing about what the plugin does.

set(plugin_folder "${CMAKE_INSTALL_PREFIX}/${SIMOPTIX_PLUGIN_NAME}")
file(TO_NATIVE_PATH "${plugin_folder}" plugin_folder_shown)

# Copies the files into the plugin's folder, or stops the install with the cause that is most likely.
function(copy_into destination)
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${plugin_folder}/${destination}"
        RESULT_VARIABLE made
    )

    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E copy ${ARGN} "${plugin_folder}/${destination}/"
        RESULT_VARIABLE copied
    )

    if(NOT made EQUAL 0 OR NOT copied EQUAL 0)
        message(NOTICE "cannot install to ${plugin_folder_shown}: close OBS, which holds the DLL.")
        message(NOTICE "If SimOptix Setup installed the plugin, its files belong to the administrators:")
        message(NOTICE "run this as administrator.")
        message(FATAL_ERROR "the install of ${SIMOPTIX_PLUGIN_NAME} stopped.")
    endif()
endfunction()

file(GLOB icons "${SIMOPTIX_PLUGIN_FOLDER}/data/icons/*.svg")
copy_into(bin/64bit "${SIMOPTIX_PLUGIN_DLL}")
copy_into(data/icons ${icons})
copy_into(data "${SIMOPTIX_PLUGIN_FOLDER}/bin/manifest.json")
message(STATUS "installed to ${plugin_folder_shown}")
