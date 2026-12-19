// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The fixture of the performance overlay test: OBS (shared\e2e\private_obs.h) shows the Performance Overlay
// and records it, while two fake OpenXR games (vr_mirror\e2e\fake_openxr) run. A run returns the numbers
// read back from the recording (drawn_readings.h). Knows nothing about what the overlay must show
// (performance_expect.h).
#pragma once

#include <gtest/gtest.h>

#include "performance_run.h"
#include "shared/e2e/private_obs.h"

// OBS, LMU, and the VR games and apps that use OpenXR must be closed.
class PerformanceOverlayTest : public testing::Test {
protected:
    void SetUp() override;

    // Runs `older` alone, then both games, then `newer` alone, then no game.
    OverlayRun RecordOverlayWithTwoGames(const PerformanceGame& older, const PerformanceGame& newer) const;

private:
    fs::path dir_;  // of the test's files
    ObsCopy obs_;
};
