// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The fixture of the performance overlay test: OBS (src\shared\e2e\private_obs.h) shows the Performance
// Overlay and records it, while one or two fake OpenXR games (src\vr_mirror\e2e\fake_openxr) run. A run
// returns the numbers read back from the recording (performance_readings.h). Knows nothing about what the
// overlay must show (performance_expect.h).
#pragma once

#include <windows.h>
#include <gtest/gtest.h>

#include <filesystem>
#include <string>
#include <vector>

#include "performance_run.h"
#include "shared/e2e/background_step.h"
#include "shared/e2e/private_obs.h"

// OBS, LMU, and the VR games and apps that use OpenXR must be closed.
class PerformanceOverlayTest : public testing::Test {
protected:
    void SetUp() override;

    // Runs `game`, and then no game.
    OverlayRun RecordOverlayWithOneGame(const PerformanceGame& game) const;
    // Runs `older` alone, then both games, then `newer` alone, then no game.
    OverlayRun RecordOverlayWithTwoGames(const PerformanceGame& older, const PerformanceGame& newer) const;

private:
    // Runs OBS for `holdMs` after its sources started, beside `play`, which runs the games. `run` gets what
    // the recording shows from the moment that it shows the overlay, or why the run failed.
    void RecordOverlay(DWORD holdMs, const BackgroundStep::Step& play, OverlayRun* run) const;
    // Runs OBS, and reads its recording.
    bool ReadOverlay(DWORD holdMs, std::vector<DrawnReading>* readings, std::string* error) const;

    fs::path dir_;  // of the test's files
    ObsCopy obs_;
};
