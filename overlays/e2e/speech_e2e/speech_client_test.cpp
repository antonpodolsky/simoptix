// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The speech test's client: how the plugin's client starts, changes and ends the speech program as built.
// speech_test.cpp says how to run it.
#include "speech_client_expect.h"
#include "speech_client_fixture.h"

namespace {

    TEST_F(SpeechClientTest, ShouldRefuseLine_BeforeItsStart) {
        const ClientRun run = RunClient({SayLineInVain()});

        ASSERT_EQ(run.error, "");
        ExpectLineRefused(run, 1);
    }

    TEST_F(SpeechClientTest, ShouldSpeakLine_WhenProgramIsReady) {
        const ClientRun run = RunClient({StartVoice("af_heart"), SayLine()});

        ASSERT_EQ(run.error, "");
        ExpectOneProgram(run);
        ExpectNoFailure(run);
    }

    TEST_F(SpeechClientTest, ShouldKeepProgram_WhenVoiceStaysTheSame) {
        ClientStep again = StartVoice("af_heart");
        again.waitFor = "";
        again.thenWaitS = 1;

        const ClientRun run = RunClient({StartVoice("af_heart"), again});

        ASSERT_EQ(run.error, "");
        ExpectSameProgram(run, 2, 1);
    }

    TEST_F(SpeechClientTest, ShouldStartOtherProgram_WhenVoiceChanges) {
        const ClientRun run = RunClient({StartVoice("af_heart"), StartVoice("bm_george")});

        ASSERT_EQ(run.error, "");
        ExpectOneProgram(run);
        ExpectOtherProgram(run, 2, 1);
        ExpectNoSampleLogged(run);
        ExpectNoFailure(run);
    }

    TEST_F(SpeechClientTest, ShouldRefuseLine_AfterProgramEndedByItself) {
        const ClientRun run = RunClient({StartVoice("af_heart"), EndProgram(), SayLineInVain()});

        ASSERT_EQ(run.error, "");
        ExpectLineRefused(run, 3);
    }

    TEST_F(SpeechClientTest, ShouldStartAgain_AfterProgramEndedByItself) {
        const ClientRun run = RunClient({StartVoice("af_heart"), EndProgram(), StartVoice("af_heart")});

        ASSERT_EQ(run.error, "");
        ExpectOtherProgram(run, 3, 1);
    }

    TEST_F(SpeechClientTest, ShouldSpeakSample_WhenVoiceChanges) {
        const ClientRun run = RunClient({StartVoice("af_heart"), StartVoiceWithSample("bf_emma")});

        ASSERT_EQ(run.error, "");
        ExpectOneProgram(run);
        ExpectOneSampleSpoken(run);
        ExpectNoFailure(run);
    }

    TEST_F(SpeechClientTest, ShouldSpeakSample_WhenVoiceStaysTheSame) {
        const ClientRun run = RunClient({StartVoice("bf_emma"), StartVoiceWithSample("bf_emma")});

        ASSERT_EQ(run.error, "");
        ExpectOneProgram(run);
        ExpectOneSampleSpoken(run);
        ExpectNoFailure(run);
    }

    // The first voice is replaced while its sample plays, and the next ones before their programs are ready.
    TEST_F(SpeechClientTest, ShouldSpeakOnlyLastSample_WhenVoicesChangeQuickly) {
        ClientStep first = StartVoiceWithSample("bm_fable");
        first.waitFor = kSpeechReady;
        first.thenWaitS = 1;

        ClientStep second = StartVoiceWithSample("af_bella");
        second.waitFor = "";
        second.thenWaitS = 0.1;

        ClientStep third = second;
        third.voice = "am_michael";

        ClientStep last = StartVoiceWithSample("bm_george");
        last.thenWaitS = 2;  // for a second sample, which must not come

        const ClientRun run = RunClient({first, second, third, last});

        ASSERT_EQ(run.error, "");
        ExpectOneSampleSpoken(run);
        ExpectNoFailure(run);
    }

    TEST_F(SpeechClientTest, ShouldNotMakeCallerWait) {
        ClientStep whileSpeaking = StartVoiceWithSample("bm_fable");
        whileSpeaking.waitFor = kSpeechReady;
        whileSpeaking.thenWaitS = 1;

        ClientStep whileStarting = StartVoice("bm_george");
        whileStarting.waitFor = "";
        whileStarting.thenWaitS = 0.1;

        const ClientRun run = RunClient(
            {StartVoice("af_heart"), SayLine(), whileSpeaking, whileStarting, whileStarting, StopVoice()}
        );

        ASSERT_EQ(run.error, "");
        ExpectNoCallWaits(run);
        ExpectNoFailure(run);
    }

    TEST_F(SpeechClientTest, ShouldEndProgram_WhenDestroyed) {
        const ClientRun run = RunClient({StartVoice("af_heart")});

        ASSERT_EQ(run.error, "");
        ExpectProgramEndedWithClient(run);
        ExpectNoFailure(run);
    }

}
