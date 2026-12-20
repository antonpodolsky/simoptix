// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The voice sample test: when the Coach Overlay speaks its voice sample, in the built Overlays plugin in OBS.
// Needs no game. OBS and LMU must be closed. The speakers play 6 voice samples.
//
// Usage: coach_e2e.exe --gtest_filter=VoiceSampleTest.*, from anywhere. It works in
// src\overlays\e2e\out\voice_sample\.
#include "voice_sample_expect.h"
#include "voice_sample_fixture.h"

namespace {

    TEST_F(VoiceSampleTest, ShouldSpeakSampleOnce_OnlyWhenUserSelectsVoice) {
        const VoiceSampleRun run = RunObsWithVoiceSelections();

        ASSERT_EQ(run.error, "");
        ExpectNoSample(run, "");
        ExpectSpeechReady(run, "", 1);

        for (const char* step : {"open", "theme", "debug off", "debug on"}) {
            ExpectNoSample(run, step);
            ExpectSpeechReady(run, step, 0);
        }

        ExpectOneSample(run, "select");
        ExpectSampleReplaced(run, "select two: the first");
        ExpectOneSample(run, "select two: the second");
        ExpectOneSample(run, "late callback");

        ExpectSampleCutOff(run, "cancel");
        ExpectSpeechReady(run, "cancel", 1);
        ExpectSampleCutOff(run, "undo");
        ExpectSpeechReady(run, "undo", 1);
        ExpectSampleCutOff(run, "off");
        ExpectSpeechReady(run, "off", 0);

        ExpectNoSpeechFailure(run);
    }

}
