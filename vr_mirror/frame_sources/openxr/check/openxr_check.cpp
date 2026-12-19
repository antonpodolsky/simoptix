// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The main function of the OpenXR check (openxr_check_test.cpp). The layer only wakes up in a program called
// "Le Mans Ultimate.exe", which is why the build gives this program that name. It is not the game and touches
// no game file.
//
// Usage: "Le Mans Ultimate.exe" [GoogleTest's options] [--loader <path to openxr_loader.dll>]
// [--frames <count>] [--installed]
// (--frames 1100 runs past the layer's first 10 s frame-rate and frame source lines. --installed checks
// the installed copy instead, found through the registry as the game finds it: install.bat first.)
#include <windows.h>
#include <gtest/gtest.h>

#include "openxr_check_options.h"

int wmain(int argc, wchar_t** argv) {
    testing::InitGoogleTest(&argc, argv);

    if (!ParseCheckArguments(argc, argv)) {
        return 1;
    }

    return RUN_ALL_TESTS();
}
