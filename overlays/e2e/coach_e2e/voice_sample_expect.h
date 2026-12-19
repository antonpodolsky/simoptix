// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The expectations of the voice sample test: which voice samples the Coach Overlay must speak in a step of
// select_voices.lua. `step`: the step's name, or "" for the time before the first step. Knows nothing about
// how the steps were taken.
#pragma once

#include <string>

#include "voice_sample_fixture.h"

// The voice of the step speaks the sample one time, to its end.
void ExpectOneSample(const VoiceSampleRun& run, const std::string& step);
// The overlay asks for the sample, and the next step replaces its voice.
void ExpectSampleReplaced(const VoiceSampleRun& run, const std::string& step);
// No sample starts, plays or ends.
void ExpectNoSample(const VoiceSampleRun& run, const std::string& step);
// The sample that played is cut off, and no other one starts.
void ExpectSampleCutOff(const VoiceSampleRun& run, const std::string& step);

// `times`: how many speech programs became ready in the step.
void ExpectSpeechReady(const VoiceSampleRun& run, const std::string& step, int times);
void ExpectNoSpeechFailure(const VoiceSampleRun& run);
