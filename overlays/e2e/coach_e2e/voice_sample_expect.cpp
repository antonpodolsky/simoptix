// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "voice_sample_expect.h"

#include <gmock/gmock.h>

#include "overlays/e2e/speech_log.h"

namespace {

    using testing::ElementsAre;
    using testing::HasSubstr;
    using testing::IsEmpty;
    using testing::Not;

    constexpr const char* kSampleText = "Three tenths on entry. Braked twelve metres early. Brake harder and "
                                        "shorter.";

    // The step with the name `name`. Without one, the test fails, and the step is empty.
    VoiceSampleStep StepWithName(const VoiceSampleRun& run, const std::string& name) {
        for (const VoiceSampleStep& step : run.steps) {
            if (step.name == name) {
                return step;
            }
        }

        ADD_FAILURE() << "no step \"" << name << "\" in OBS's log";

        return {};
    }

    // For a test's message.
    std::string TextOf(const VoiceSampleStep& step) {
        return "in the step \"" + step.name + "\":\n" + step.log;
    }

}

void ExpectOneSample(const VoiceSampleRun& run, const std::string& step) {
    const VoiceSampleStep logged = StepWithName(run, step);

    EXPECT_THAT(logged.samples, ElementsAre(kSampleText)) << TextOf(logged);
    EXPECT_EQ(logged.spoken, 1) << TextOf(logged);
}

void ExpectSampleReplaced(const VoiceSampleRun& run, const std::string& step) {
    const VoiceSampleStep logged = StepWithName(run, step);

    EXPECT_THAT(logged.samples, ElementsAre(kSampleText)) << TextOf(logged);
    EXPECT_EQ(logged.spoken, 0) << TextOf(logged);
}

void ExpectNoSample(const VoiceSampleRun& run, const std::string& step) {
    const VoiceSampleStep logged = StepWithName(run, step);

    EXPECT_THAT(logged.samples, IsEmpty()) << TextOf(logged);
    EXPECT_EQ(logged.spoken, 0) << TextOf(logged);
    EXPECT_EQ(logged.cutOff, 0) << TextOf(logged);
}

void ExpectSampleCutOff(const VoiceSampleRun& run, const std::string& step) {
    const VoiceSampleStep logged = StepWithName(run, step);

    EXPECT_THAT(logged.samples, IsEmpty()) << TextOf(logged);
    EXPECT_EQ(logged.spoken, 0) << TextOf(logged);
    EXPECT_EQ(logged.cutOff, 1) << TextOf(logged);
}

void ExpectSpeechReady(const VoiceSampleRun& run, const std::string& step, int times) {
    const VoiceSampleStep logged = StepWithName(run, step);

    EXPECT_EQ(logged.ready, times) << TextOf(logged);
}

void ExpectNoSpeechFailure(const VoiceSampleRun& run) {
    EXPECT_THAT(run.obsLog, Not(HasSubstr(kSpeechFailed)));
}
