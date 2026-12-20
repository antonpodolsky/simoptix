// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The fixture of the coach test: the built Overlays plugin in a private copy of OBS
// (src\shared\e2e\private_obs.h), with the fake LMU (src\shared\e2e\fake_lmu_process.h) playing the corner
// scripts. Knows nothing about what the overlay must log (coach_expect.h).
#pragma once

#include <gtest/gtest.h>

#include <filesystem>
#include <string>
#include <vector>

#include "coach_log.h"
#include "shared/e2e/private_obs.h"

// The test's folder, and what its run left.
struct CoachFiles {
    std::filesystem::path dir;
    std::filesystem::path appData;  // the test %LOCALAPPDATA%
    std::string obsLog;
    CoachLog log;  // the overlay's lines in obsLog
    // Whether each zone of the reference file of the scripts' car and track has a best pass. Empty without a
    // file that this build can read.
    std::vector<bool> referenceHasBest;
    std::string error;  // why the run failed, or empty
};

// OBS, LMU, and the VR games and apps that use OpenXR must be closed (SetUpObsTest). Skips the test
// without the fake LMU: a build without LMU's headers has none, and its plugins read no game. Needs the
// tests' copy of the voice model (speech_model.h).
class CoachOverlayTest : public testing::Test {
protected:
    void SetUp() override;

    // Plays each corner script once, and ends the run in the lap after the scripts' last one.
    CoachFiles RunObsWithCornerScripts(ObsRun setup) const;

private:
    ObsCopy obs_;
    CoachFiles files_;
};
