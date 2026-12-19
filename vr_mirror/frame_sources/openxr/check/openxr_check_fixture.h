// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The fixture of the OpenXR check: runs the OpenXR layer the way the game will, before it goes anywhere near
// the game. It loads a real OpenXR loader (SteamVR's, or the one given), turns the freshly built layer on for
// itself only (environment variables, no registry), and acts like Le Mans Ultimate: the same application
// name and extensions, a D3D11 session, one swapchain per eye in the game's format and usage, and frames
// whose eyes are each cleared to a colour that encodes the frame's number and the eye. Meanwhile it reads
// what the layer publishes, as two VR Mirror sources and the performance overlay do. Knows nothing about
// what the results must be (openxr_check_expect.h).
#pragma once

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "openxr_check_copies.h"
#include "shared/performance/performance_reading.h"

// The program's own options (openxr_check.cpp).
struct OpenXrCheckOptions {
    std::vector<std::wstring> loaders;  // --loader, tried before the usual places
    int frames = 450;                   // five seconds at 90 Hz (the layer makes its textures in the first)
    bool installed = false;             // the installed copy of the layer, not the freshly built one
};

extern OpenXrCheckOptions g_options;

// What a run of the game left.
struct GameResult {
    std::string notReady;             // why the runtime or the headset gave nothing to check, or empty
    std::vector<std::string> errors;  // the game's steps that failed
    int framesEnded = 0;
    CopyResults copies;
    PerformanceReading performance;  // the last reading the performance overlay would show
    std::vector<std::string> log;    // the lines of the layer's log of this run
};

// Skips the test when there is no OpenXR loader.
class OpenXrCheckTest : public testing::Test {
protected:
    void SetUp() override;

    GameResult PlayFrames(int frameCount);

private:
    PFN_xrGetInstanceProcAddr getProc_ = nullptr;
};
