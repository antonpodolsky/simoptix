# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# The test game, bin\simoptix_test_game.exe (test_game), from test_game_main.cpp and the files beside
# it. It links the C runtime in (/MT) and loads an installed OpenXR loader at run time. The shader
# compiler it uses, d3dcompiler_47.dll, comes with Windows. So it needs nothing beside it.

add_executable(
    test_game
    test_game_main.cpp
    test_game_settings.cpp
    test_game_view.cpp
    test_game_grid.cpp
    test_game_openxr.cpp
)

target_compile_options(test_game PRIVATE /std:c++17 /EHsc /O2 /W3)
target_compile_definitions(test_game PRIVATE UNICODE _UNICODE NOMINMAX _CRT_SECURE_NO_WARNINGS)
target_include_directories(test_game PRIVATE "${SIMOPTIX_SRC}" "${SIMOPTIX_ROOT}/third_party/openxr")
target_link_options(test_game PRIVATE /MANIFEST:NO)
target_link_libraries(test_game PRIVATE d3d11.lib dxgi.lib d3dcompiler.lib)

set_target_properties(
    test_game
    PROPERTIES OUTPUT_NAME simoptix_test_game RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/bin"
)
