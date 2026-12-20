// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "speech_expect.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

    constexpr double kMeanFirstSoundS = 0.3;
    constexpr double kCutS = 0.2;
    constexpr double kEndS = 2;

    // The reports of the lines, without those of the sample.
    std::vector<SpeechReport> LineReports(const SpeechRun& run) {
        std::vector<SpeechReport> lines = ReportsThatStartWith(run.reports, kCutOff);
        const std::vector<SpeechReport> spoken = ReportsThatStartWith(run.reports, kSpoken);
        lines.insert(lines.end(), spoken.begin(), spoken.end());

        return lines;
    }

    // The seconds in "... (first sound after 0.17 s)", or a large number for a report without them.
    double FirstSoundS(const SpeechReport& report) {
        const size_t at = report.text.find(kFirstSound);

        return at == std::string::npos ? 1000
                                       : strtod(report.text.c_str() + at + strlen(kFirstSound), nullptr);
    }

}

void ExpectReportForEachLine(const SpeechRun& run) {
    EXPECT_EQ(LineReports(run).size(), run.lineTimes.size()) << TextOf(run.reports);
}

void ExpectQuickFirstSounds(const SpeechRun& run) {
    const std::vector<SpeechReport> lines = LineReports(run);
    ASSERT_FALSE(lines.empty()) << TextOf(run.reports);
    double total = 0, longest = 0;

    for (const SpeechReport& line : lines) {
        total += FirstSoundS(line);
        longest = std::max(longest, FirstSoundS(line));
    }

    const double mean = total / lines.size();
    testing::Test::RecordProperty("the mean first sound, s", std::to_string(mean));
    testing::Test::RecordProperty("the longest first sound, s", std::to_string(longest));

    EXPECT_LE(mean, kMeanFirstSoundS) << TextOf(run.reports);
}

void ExpectOnlyLastLineSpoken(const SpeechRun& run) {
    EXPECT_EQ(ReportsThatStartWith(run.reports, kSpoken).size(), 1u) << TextOf(run.reports);
    EXPECT_EQ(ReportsThatStartWith(run.reports, kCutOff).size(), run.lineTimes.size() - 1)
        << TextOf(run.reports);
}

void ExpectQuickCut(const SpeechRun& run) {
    const std::vector<SpeechReport> cuts = ReportsThatStartWith(run.reports, kCutOff);
    ASSERT_FALSE(cuts.empty()) << TextOf(run.reports);
    ASSERT_GE(run.lineTimes.size(), 2u);

    EXPECT_LE(cuts[0].t - run.lineTimes[1], kCutS) << TextOf(run.reports);
}

void ExpectNoSample(const SpeechRun& run) {
    EXPECT_TRUE(ReportsThatStartWith(run.reports, kSample).empty()) << TextOf(run.reports);
}

void ExpectSampleSpoken(const SpeechRun& run) {
    EXPECT_EQ(ReportsThatStartWith(run.reports, kSampleSpoken).size(), 1u) << TextOf(run.reports);
    EXPECT_EQ(ReportsThatStartWith(run.reports, kSample).size(), 1u) << TextOf(run.reports);
}

void ExpectSampleCutOff(const SpeechRun& run) {
    EXPECT_EQ(ReportsThatStartWith(run.reports, kSampleCutOff).size(), 1u) << TextOf(run.reports);
    EXPECT_EQ(ReportsThatStartWith(run.reports, kSample).size(), 1u) << TextOf(run.reports);
}

void ExpectQuickEnd(const SpeechRun& run) {
    testing::Test::RecordProperty("the end after the input closed, s", std::to_string(run.endS));

    EXPECT_EQ(run.exitCode, 0u) << TextOf(run.reports);
    EXPECT_LE(run.endS, kEndS);
}

void ExpectNoError(const SpeechRun& run) {
    EXPECT_TRUE(ReportsThatStartWith(run.reports, kError).empty()) << TextOf(run.reports);
}
