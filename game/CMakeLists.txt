# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# The demo game, bin\simoptix_game.exe (game), from game_main.cpp and the files beside it. It links the
# C runtime in (/MT) and loads an installed OpenXR loader at run time. The shader compiler it uses,
# d3dcompiler_47.dll, comes with Windows. So it needs nothing beside it.

add_executable(game game_main.cpp game_settings.cpp game_view.cpp game_grid.cpp game_openxr.cpp)
target_compile_options(game PRIVATE /std:c++17 /EHsc /O2 /W3)
target_compile_definitions(game PRIVATE UNICODE _UNICODE NOMINMAX _CRT_SECURE_NO_WARNINGS)
target_include_directories(game PRIVATE "${SIMOPTIX_ROOT}" "${SIMOPTIX_ROOT}/third_party/openxr")
target_link_options(game PRIVATE /MANIFEST:NO)
target_link_libraries(game PRIVATE d3d11.lib dxgi.lib d3dcompiler.lib)

set_target_properties(
    game
    PROPERTIES OUTPUT_NAME simoptix_game RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/bin"
)
