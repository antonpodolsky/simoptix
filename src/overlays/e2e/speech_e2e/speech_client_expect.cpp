// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "speech_client_expect.h"

#include <algorithm>

namespace {

    constexpr double kCallS = 0.005;
    constexpr double kDestroyS = 2;

}

void ExpectOneProgram(const ClientRun& run) {
    for (size_t i = 0; i < run.steps.size(); i++) {
        EXPECT_EQ(run.steps[i].programs.size(), 1u) << "the speech programs after step " << i + 1;
    }
}

void ExpectSameProgram(const ClientRun& run, size_t step, size_t other) {
    ASSERT_GE(run.steps.size(), std::max(step, other));

    EXPECT_EQ(run.steps[step - 1].programs, run.steps[other - 1].programs);
}

void ExpectOtherProgram(const ClientRun& run, size_t step, size_t other) {
    ASSERT_GE(run.steps.size(), std::max(step, other));

    EXPECT_NE(run.steps[step - 1].programs, run.steps[other - 1].programs);
}

void ExpectLineRefused(const ClientRun& run, size_t step) {
    ASSERT_GE(run.steps.size(), step);

    EXPECT_FALSE(run.steps[step - 1].accepted) << TextOf(run.log);
}

void ExpectNoSampleLogged(const ClientRun& run) {
    EXPECT_TRUE(ReportsThatStartWith(run.log, kSpeechSample).empty()) << TextOf(run.log);
}

void ExpectOneSampleSpoken(const ClientRun& run) {
    EXPECT_EQ(ReportsThatStartWith(run.log, kSpeechSampleSpoken).size(), 1u) << TextOf(run.log);
}

void ExpectNoFailure(const ClientRun& run) {
    EXPECT_TRUE(ReportsThatStartWith(run.log, kSpeechFailed).empty()) << TextOf(run.log);
}

void ExpectNoCallWaits(const ClientRun& run) {
    double longest = 0;

    for (const ClientStepResult& step : run.steps) {
        longest = std::max(longest, step.callS);
    }

    testing::Test::RecordProperty("the longest call, ms", std::to_string(longest * 1000));
    EXPECT_LE(longest, kCallS);
}

void ExpectProgramEndedWithClient(const ClientRun& run) {
    testing::Test::RecordProperty("the destructor, s", std::to_string(run.destroyS));

    EXPECT_TRUE(run.programsAfter.empty());
    EXPECT_LE(run.destroyS, kDestroyS);
}
