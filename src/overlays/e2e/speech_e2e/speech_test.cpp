// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The speech test: how the speech program (src\overlays\speech\, simoptix_speech.exe) speaks its lines and
// its sample, and how it ends, as built and without OBS. speech_download_test.cpp has its downloads, and
// speech_client_test.cpp the plugin's client. The speakers play the lines. OBS must be closed, because its
// Coach Overlay can run the program too. The first run downloads the voice model (366 MB).
//
// Usage: speech_e2e.exe [GoogleTest's options], from anywhere. It works in src\overlays\e2e\out\speech\.
#include "speech_expect.h"
#include "speech_fixture.h"

namespace {

    TEST_F(SpeechProgramTest, ShouldStartSpeakingQuickly_OnAverage) {
        // The program makes a whole line in this time. A line that comes earlier waits until the model has
        // made the sentence that it works on.
        constexpr double kBetweenLinesS = 2;

        SpeechSetup setup;

        for (const char* line : kVoiceLines) {
            setup.lines.push_back({line, kBetweenLinesS});
        }

        const SpeechRun run = RunSpeechProgram(setup);

        ASSERT_EQ(run.error, "");
        ExpectReportForEachLine(run);
        ExpectQuickFirstSounds(run);
    }

    TEST_F(SpeechProgramTest, ShouldCutOffLine_WhenNewLineComes) {
        SpeechSetup setup;
        setup.lines = {{kVoiceLines[5], 0}, {kVoiceLines[7], 1}};

        const SpeechRun run = RunSpeechProgram(setup);

        ASSERT_EQ(run.error, "");
        ExpectOnlyLastLineSpoken(run);
        ExpectQuickCut(run);
        ExpectNoError(run);
    }

    TEST_F(SpeechProgramTest, ShouldEnd_WhenInputClosesDuringLine) {
        SpeechSetup setup;
        setup.lines = {{kVoiceLines[0], 0}};
        setup.closeWhileSpeaking = true;

        const SpeechRun run = RunSpeechProgram(setup);

        ASSERT_EQ(run.error, "");
        ExpectQuickEnd(run);
        ExpectNoError(run);
    }

    TEST_F(SpeechProgramTest, ShouldSpeakSampleOnce_WhenReady) {
        SpeechSetup setup;
        setup.sample = kVoiceLines[0];
        setup.lines = {{kVoiceLines[1], 10}};  // the sample, about 5 s long, has ended by then

        const SpeechRun run = RunSpeechProgram(setup);

        ASSERT_EQ(run.error, "");
        ExpectSampleSpoken(run);
        ExpectOnlyLastLineSpoken(run);
    }

    // The program loads the model for about a second, so the line comes while the sample waits.
    TEST_F(SpeechProgramTest, ShouldSpeakLineInPlaceOfSample_WhileSampleWaits) {
        SpeechSetup setup;
        setup.sample = kVoiceLines[0];
        setup.lines = {{kVoiceLines[1], 0}};
        setup.waitForReady = false;

        const SpeechRun run = RunSpeechProgram(setup);

        ASSERT_EQ(run.error, "");
        ASSERT_LT(run.lineTimes[0], run.readyT) << "the line did not come while the sample waited";
        ExpectOnlyLastLineSpoken(run);
        ExpectNoSample(run);
    }

    TEST_F(SpeechProgramTest, ShouldCutOffSample_WhenLineComesBeforeItsFirstSound) {
        // The program reports that it is ready before it takes the sample. A line that comes before that
        // replaces the sample.
        constexpr double kAfterReadyS = 0.05;

        SpeechSetup setup;
        setup.sample = kVoiceLines[0];
        setup.lines = {{kVoiceLines[1], kAfterReadyS}};

        const SpeechRun run = RunSpeechProgram(setup);

        ASSERT_EQ(run.error, "");
        ExpectSampleCutOff(run);
        ExpectOnlyLastLineSpoken(run);
    }

    TEST_F(SpeechProgramTest, ShouldCutOffSample_WhenLineComesWhileItPlays) {
        SpeechSetup setup;
        setup.sample = kVoiceLines[0];
        setup.lines = {{kVoiceLines[1], 1}};

        const SpeechRun run = RunSpeechProgram(setup);

        ASSERT_EQ(run.error, "");
        ExpectSampleCutOff(run);
        ExpectOnlyLastLineSpoken(run);
    }

}
