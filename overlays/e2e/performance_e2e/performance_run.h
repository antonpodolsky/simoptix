// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// What the performance overlay test's fixture and its expectations share: a fake game's settings, and what a
// run of the overlay left. No code.
#pragma once

#include <string>
#include <vector>

#include "performance_readings.h"

struct PerformanceGame {
    double refreshHz = 0;
    int cpuMs = 0;            // the CPU time of a frame
    bool drawsScene = false;  // the layer knows the GPU time only of a game that draws a scene
};

// The overlay with one game, or with two: the older one starts first, and closes while the newer one still
// runs.
struct OverlayRun {
    PerformanceGame older, newer;        // set only in a run with two games
    double newerGameS = 0;               // how long the newer game ran
    std::string error;                   // why the run failed, or empty
    std::vector<DrawnReading> readings;  // from the moment that the recording shows the overlay
};
