// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The fixture of the e2e tests: runs a copy of the real mirror app against a fake game, captures its window
// with Windows Graphics Capture (the method OBS uses for "Windows 10 (1903 and up)" window capture), and
// measures what the run left (measures.h). Knows nothing about grading (scenario_expect.h).
#pragma once

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "analysis.h"
#include "capture.h"
#include "scenario.h"
#include "shared/e2e/fake_game_process.h"
#include "tool_process.h"

// A scenario's two runs: at Instant (0) and at Look-ahead (1).
struct ScenarioRuns {
    Scenario scenario;
    Result results[kSmoothings];
};

// A value as the JUnit XML holds it: enough digits to tell runs apart.
std::string Formatted(double value);
// The name of measure `i` in the JUnit XML: the smoothing, and for a measure that belongs to the one before
// it, that one's name too ("Instant: arrival to present: its spread").
std::string MeasureName(int smoothing, const std::vector<Measure>& measures, size_t i);

// Runs the mirror app against the fake PVR runtime (src\vr_mirror\e2e\fake_pvr), or, where the scenario has
// frame_source=openxr, against the fake game with the OpenXR layer's frames (src\vr_mirror\e2e\fake_openxr).
class ScenarioTest : public testing::Test {
protected:
    void SetUp() override;
    // Stops what a run that ended midway left running.
    void TearDown() override;

    // `instant` and `lookahead` are the limits of each run's measures. It also records every measure in the
    // JUnit XML.
    ScenarioRuns
    RunAtBothSmoothings(const Scenario& scenario, const Limits& instant, const Limits& lookahead);

private:
    // Runs the scenario at its smoothing, and measures what the run left.
    Result Run(const Scenario& sc);
    // Runs the mirror app (and, for OpenXR, the fake game) for the scenario's time while its window is
    // captured. False, with the reason in the result, when something didn't start.
    bool Record(const Scenario& sc, const fs::path& dir, std::vector<ViewSample>* caps, Result& r);
    // Starts the scenario's older game in a folder of its own in `dir`, and waits until the layer in it has
    // shared its frames for 1 s. False, with the reason in `error`, if the game didn't start or didn't share
    // its frames within 10 s.
    bool LaunchOlderGame(const Scenario& scenario, const fs::path& dir, std::string* error);
    // Closes the mirror app, then stops the fake games; each only if it runs.
    void StopProcesses();

    FakeGameProcess olderGame_;
    FakeGameProcess game_;
    ToolProcess tool_;
};
