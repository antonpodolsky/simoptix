// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// What the Coach Overlay did in each step of the voice sample test, read from OBS's log. Before each step,
// the script in OBS (select_voices.lua) writes the step's name to the log. Knows nothing about what must
// happen in a step (voice_sample_expect.h).
#pragma once

#include <string>
#include <vector>

// Before each step's name in the log, and the name of the last step, which does nothing.
constexpr const char* kStepLine = "STEP ";
constexpr const char* kLastStep = "end";

struct VoiceSampleStep {
    std::string name;                  // "" before the script's first step
    std::vector<std::string> samples;  // the text of each voice sample that the overlay asked for
    int ready = 0;                     // how many times a speech program became ready
    int spoken = 0;                    // the voice samples spoken to their end
    int cutOff = 0;
    std::string log;  // the overlay's lines
};

std::vector<VoiceSampleStep> ReadVoiceSampleLog(const std::string& obsLog);
