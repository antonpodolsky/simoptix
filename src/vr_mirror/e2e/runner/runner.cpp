// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The main function of the e2e tests, e2e_runner.exe: the mirror app end to end, against fake games. The
// tests are in pimax_scenarios_test.cpp, openxr_scenarios_test.cpp and replay_test.cpp.
//
// Usage: e2e_runner.exe [GoogleTest's options] [--background] [--tool <exe>] [--set key=value]
//   [--fake key=value] [--output WxH]
// (.agents\skills\dev\reference\e2e.md.)
#include <windows.h>
#include <gtest/gtest.h>

#include "capture.h"
#include "runner_options.h"
#include "shared/e2e/child_processes.h"
#include "shared/e2e/test_requirements.h"

namespace {

    // OBS's own OpenXR Mirror source, or the real mirror app's OpenXR source, reads the same shared
    // memory as the fake game's frames (src\vr_mirror\frame_sources\openxr\openxr_share.h) and would take
    // some of them, making the OpenXR scenarios miss frames for a reason that has nothing to do with
    // the build under test (seen with OBS open: reference\e2e_results.md, run 10). A game in VR with the
    // installed layer writes its own frames into that memory.
    void WarnIfCompetingForFrames() {
        if (IsRunning(L"obs64.exe")) {
            printf("WARNING: OBS (obs64.exe) is running. If it has an OpenXR Mirror source, the OpenXR\n");
            printf("  scenarios will miss frames to it. Close OBS before running them.\n\n");
        }

        if (IsRunning(L"simoptix_vr_mirror.exe")) {
            printf("WARNING: the mirror app (simoptix_vr_mirror.exe) is running. If its source reads the\n");

            printf(
                "  OpenXR layer, the OpenXR scenarios will miss frames to it. Close it before running "
                "them.\n\n"
            );
        }

        if (LayerMemoryExists()) {
            printf("WARNING: a program has the OpenXR layer in VR. Its frames go into the same memory\n");
            printf("  as the fake game's. Close the VR games and apps that use OpenXR before running\n");
            printf("  the OpenXR scenarios.\n\n");
        }
    }

}

int wmain(int argc, wchar_t** argv) {
    testing::InitGoogleTest(&argc, argv);

    if (!ParseArguments(argc, argv)) {
        return 1;
    }

    // A list of the tests (gtest_discover_tests reads it) holds nothing else.
    if (GTEST_FLAG_GET(list_tests)) {
        return RUN_ALL_TESTS();
    }

    if (!EndChildrenWithThisProcess()) {
        printf("warning: a run stopped midway may leave the mirror app or the fake game running\n");
    }

    winrt::init_apartment(winrt::apartment_type::multi_threaded);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WarnIfCompetingForFrames();

    return RUN_ALL_TESTS();
}
