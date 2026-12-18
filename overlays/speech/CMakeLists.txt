# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# The Coach Overlay's speech program, bin\simoptix_speech.exe (speech): it speaks the overlay's lines with
# the Kokoro model (speech_main.cpp, README.md). kokoro_engine.cpp runs the model with sherpa-onnx,
# wasapi_player.cpp plays the sound, and model_files.cpp downloads the model.
# The configuration downloads sherpa-onnx's build for Windows, with ONNX Runtime, into the build folder,
# and checks its SHA-256. The program uses its C API, so the C runtimes of the two don't have to agree.
# The build copies into bin\ what the program needs beside it: their DLLs, the coach's lexicons and the
# licences. cmake --install copies all of it into the Overlays plugin's data\speech\, where the plugin
# looks for it.

set(bin "${CMAKE_CURRENT_SOURCE_DIR}/bin")
set(licenses "${SIMOPTIX_ROOT}/third_party/sherpa-onnx-2.0.4")

include(FetchContent)

# The address has the archive's SHA-256 beside it, so its file times don't matter.
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

FetchContent_Declare(
    sherpa_onnx
    URL
        https://github.com/k2-fsa/sherpa-onnx/releases/download/v2.0.4/sherpa-onnx-v2.0.4-win-x64-shared-MD-Release.tar.bz2
    URL_HASH SHA256=5a1ad01f99cc4ccb4dfd2078d55bd96a3b22b369e9c55d293202f5851919a84a
)

FetchContent_MakeAvailable(sherpa_onnx)

add_executable(
    speech
    speech_main.cpp
    kokoro_engine.cpp
    model_files.cpp
    wasapi_player.cpp
)

target_compile_options(speech PRIVATE /std:c++17 /EHsc /O2 /W3)
target_compile_definitions(speech PRIVATE UNICODE _UNICODE NOMINMAX)

target_include_directories(
    speech
    PRIVATE "${SIMOPTIX_ROOT}" "${sherpa_onnx_SOURCE_DIR}/include"
)

target_link_options(
    speech
    PRIVATE /MANIFEST:EMBED "/MANIFESTINPUT:${CMAKE_CURRENT_SOURCE_DIR}/speech.manifest"
)

target_link_libraries(
    speech
    PRIVATE
        "${sherpa_onnx_SOURCE_DIR}/lib/sherpa-onnx-c-api.lib"
        avrt.lib
        bcrypt.lib
        ole32.lib
        winhttp.lib
)

set_target_properties(
    speech
    PROPERTIES
        OUTPUT_NAME simoptix_speech
        RUNTIME_OUTPUT_DIRECTORY "${bin}"
        LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/speech.manifest"
)

add_dependencies(speech version)

simoptix_resource(
    speech speech.rc
    INCLUDES "${SIMOPTIX_ROOT}" "${SIMOPTIX_GENERATED}"
    DEPENDS "${SIMOPTIX_BUILD}/version_info.rc" "${SIMOPTIX_VERSION_HEADER}"
)

# Each file that the program needs beside it.
set(
    companions
    "${sherpa_onnx_SOURCE_DIR}/lib/sherpa-onnx-c-api.dll"
    "${sherpa_onnx_SOURCE_DIR}/lib/onnxruntime.dll"
    "${sherpa_onnx_SOURCE_DIR}/lib/onnxruntime_providers_shared.dll"
    "${CMAKE_CURRENT_SOURCE_DIR}/coach_lexicon_us.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/coach_lexicon_gb.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE.txt"
    "${licenses}/THIRD_PARTY_LICENSES.txt"
    "${licenses}/ONNXRUNTIME_NOTICES.txt"
)

set(copies "")

foreach(companion IN LISTS companions)
    get_filename_component(name "${companion}" NAME)
    list(APPEND copies "${bin}/${name}")

    add_custom_command(
        OUTPUT "${bin}/${name}"
        COMMAND "${CMAKE_COMMAND}" -E copy "${companion}" "${bin}/${name}"
        DEPENDS "${companion}"
        COMMENT "Copying ${name}"
        VERBATIM
    )
endforeach()

target_sources(speech PRIVATE ${copies})

install(TARGETS speech RUNTIME DESTINATION simoptix_overlays/data/speech COMPONENT simoptix_overlays)
install(FILES ${copies} DESTINATION simoptix_overlays/data/speech COMPONENT simoptix_overlays)
