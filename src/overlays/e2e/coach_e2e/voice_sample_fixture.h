// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The fixture of the voice sample test: the built Overlays plugin in a private copy of OBS
// (src\shared\e2e\private_obs.h), without a game. A script in OBS (select_voices.lua) makes the calls that
// OBS makes when the user changes a setting in the properties window, or presses Cancel or Undo. Knows
// nothing about what the overlay must do (voice_sample_expect.h).
#pragma once

#include <gtest/gtest.h>

#include <filesystem>
#include <string>
#include <vector>

#include "shared/e2e/private_obs.h"
#include "voice_sample_log.h"

struct VoiceSampleRun {
    std::vector<VoiceSampleStep> steps;
    std::string obsLog;
    std::string error;  // why the run failed, or empty
};

// OBS, LMU, and the VR games and apps that use OpenXR must be closed (SetUpObsTest). Needs the tests' copy of
// the voice model (speech_model.h).
class VoiceSampleTest : public testing::Test {
protected:
    void SetUp() override;

    // Runs OBS until the script's last step, with the voice af_heart selected from the start.
    VoiceSampleRun RunObsWithVoiceSelections() const;

private:
    ObsCopy obs_;
    std::filesystem::path dir_;      // of the test's files
    std::filesystem::path appData_;  // the test %LOCALAPPDATA%
};
