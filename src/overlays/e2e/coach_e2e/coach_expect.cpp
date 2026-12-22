// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "coach_expect.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <iterator>
#include <vector>

#include "overlays/e2e/speech_log.h"

namespace {

    using testing::AllOf;
    using testing::EndsWith;
    using testing::HasSubstr;
    using testing::Not;
    using testing::StartsWith;

    // What the overlay must log for each corner script, in the scripts' order. corner_scripts.cpp has what
    // the car does in each script, under the same name.
    struct Expected {
        const char* script;
        bool counts;  // the script is a corner, which gets the next number
        // The finding as logged, without its share, and the action ("" for none).
        const char* finding;
        const char* action;
        double minTime;  // the corner's time, seconds, at least (0: any)
    };

    constexpr Expected kExpected[] = {
        {"at the limit", true, "At the limit", "", 0},
        {"spare grip under braking", true, "Spare grip under braking", "Brake harder and shorter", 0},
        {"spare grip on entry", true, "Spare grip on entry", "Turn in earlier, carry more speed", 0},
        {"a short lift", false, "", "", 0},
        {"understeer on entry", true, "Understeer on entry", "Less lock: the front is scrubbing", 0},
        {"spare grip on exit", true, "Spare grip on exit", "Full throttle sooner", 0},
        {"understeer on exit, braking", true, "Understeer on exit", "Brake off before the slowest point", 0},
        {"understeer on exit", true, "Understeer on exit", "Rotate the car, then full throttle", 0},
        {"low G", false, "", "", 0},
        {"front slide on entry", true, "Front slide on entry", "Turn in slower, with less lock", 0},
        {"front slide on exit", true, "Front slide on exit", "Less lock before the throttle", 0},
        {"rear slide under braking", true, "Rear slide under braking", "Release the brake more slowly", 0},
        {"rear slide on exit", true, "Rear slide on exit", "Less throttle, later", 0},
        {"rear breaks away on exit", true, "Rear slide on exit", "Less throttle, later", 0},
        {"off road on exit", true, "Off road on exit", "Less entry speed, or a later apex", 0},
        {"two lifts, one corner", true, "At the limit", "", 4.5},
        {"chicane at full throttle", true, "At the limit", "", 5.5},
        {"lap 1: first corner", true, "At the limit", "", 0},
        {"lap 1: second corner", true, "At the limit", "", 0},
        {"lap 1: third corner", true, "At the limit", "", 0},
        {"lap 2: first corner", true, "At the limit", "", 0},
        {"lap 2: second corner, slower", true, "At the limit", "", 0},
        {"lap 2: third corner", true, "At the limit", "", 0},
        {"lap 3: first corner", true, "At the limit", "", 0},
        {"lap 3: second corner, faster", true, "At the limit", "", 0},
        {"lap 3: third corner", true, "At the limit", "", 0},
    };

    // A zone that the car drives 3 m/s slower or faster at its slowest point, in which it loses or gains at
    // least this, with a slowest speed that differs by at least this (3 m/s is 10.8 km/h).
    constexpr double kMinTimeS = 0.05, kMinSpeedKmh = 5;

    // Full throttle comes at the same time after the lift in each lap. At a lower speed, that is this much
    // earlier on the track at most.
    constexpr double kMaxThrottleM = 5;

    // The scripts that are corners, in their order: the corner with the number n is at n - 1.
    std::vector<const Expected*> ExpectedCorners() {
        std::vector<const Expected*> corners;

        for (const Expected& row : kExpected) {
            if (row.counts) {
                corners.push_back(&row);
            }
        }

        return corners;
    }

    // The corner's line in the log, or null.
    const CoachCorner* CornerWithNumber(const CoachLog& log, size_t number) {
        for (const CoachCorner& corner : log.corners) {
            if (corner.number == number) {
                return &corner;
            }
        }

        return nullptr;
    }

    // The zone pass's line in the log, or null.
    const CoachPass* PassOf(const CoachLog& log, ScriptPass pass) {
        const size_t index = ScriptPassIndex(pass);

        return index < log.passes.size() ? &log.passes[index] : nullptr;
    }

}

void ExpectRowForEachScript() {
    ASSERT_EQ(std::size(kExpected), CornerScriptCount());

    for (size_t i = 0; i < CornerScriptCount(); i++) {
        EXPECT_STREQ(kExpected[i].script, CornerScriptName(i)) << "row " << i;
    }
}

void ExpectOneLineForEachCorner(const CoachLog& log) {
    const std::vector<const Expected*> corners = ExpectedCorners();
    ASSERT_EQ(log.corners.size(), corners.size());

    for (size_t i = 0; i < corners.size(); i++) {
        EXPECT_EQ(log.corners[i].number, i + 1) << corners[i]->script << ": " << log.corners[i].line;
    }
}

void ExpectVerdictOfEachCorner(const CoachLog& log) {
    const std::vector<const Expected*> corners = ExpectedCorners();

    for (size_t i = 0; i < corners.size(); i++) {
        const Expected& expected = *corners[i];
        const CoachCorner* corner = CornerWithNumber(log, i + 1);

        if (!corner) {
            ADD_FAILURE() << expected.script << ": no corner " << i + 1 << " in the log";
        } else if (*expected.action == 0) {
            EXPECT_EQ(corner->verdict, expected.finding) << expected.script << ": " << corner->line;
        } else {
            // The finding's share stands between the two. It depends on the analysis's means at the edges
            // of a stage, so it isn't checked.
            const std::string start = std::string(expected.finding) + ", ";
            const std::string end = std::string(": ") + expected.action;

            EXPECT_THAT(corner->verdict, AllOf(StartsWith(start), EndsWith(end)))
                << expected.script << ": " << corner->line;
        }
    }
}

void ExpectLongCornersInOneLine(const CoachLog& log) {
    const std::vector<const Expected*> corners = ExpectedCorners();

    for (size_t i = 0; i < corners.size(); i++) {
        if (corners[i]->minTime == 0) {
            continue;
        }

        const CoachCorner* corner = CornerWithNumber(log, i + 1);

        if (corner) {
            EXPECT_GE(corner->time, corners[i]->minTime) << corners[i]->script << ": " << corner->line;
        } else {
            ADD_FAILURE() << corners[i]->script << ": no corner " << i + 1 << " in the log";
        }
    }
}

void ExpectEachZonePassedOnceALap(const CoachLog& log) {
    ASSERT_EQ(log.passes.size(), kScriptZones * kScriptLaps);

    for (size_t i = 0; i < log.passes.size(); i++) {
        EXPECT_EQ(log.passes[i].zone, i % kScriptZones + 1)
            << "zone pass " << i + 1 << ": " << log.passes[i].line;
    }
}

void ExpectOnlyFirstLapNotCompared(const CoachLog& log) {
    for (size_t i = 0; i < log.passes.size(); i++) {
        EXPECT_EQ(log.passes[i].compared, i >= kScriptZones)
            << "zone pass " << i + 1 << ": " << log.passes[i].line;
    }
}

void ExpectSlowerPassWithLowerSpeed(const CoachLog& log, ScriptPass pass) {
    const CoachPass* logged = PassOf(log, pass);
    ASSERT_NE(logged, nullptr) << "the log has no line for the zone pass";

    EXPECT_GE(logged->lost, kMinTimeS) << logged->line;
    EXPECT_GE(logged->slowestLowerKmh, kMinSpeedKmh) << logged->line;
    EXPECT_FALSE(logged->best) << logged->line;
}

void ExpectFasterPassIsTheBest(const CoachLog& log, ScriptPass pass) {
    const CoachPass* logged = PassOf(log, pass);
    ASSERT_NE(logged, nullptr) << "the log has no line for the zone pass";

    EXPECT_LE(logged->lost, -kMinTimeS) << logged->line;
    EXPECT_LE(logged->slowestLowerKmh, -kMinSpeedKmh) << logged->line;
    EXPECT_TRUE(logged->best) << logged->line;
}

void ExpectOnlyPassSpoken(const CoachLog& log, ScriptPass pass) {
    ASSERT_EQ(log.voiceLines.size(), 1u);
    const CoachVoiceLine& voice = log.voiceLines[0];

    EXPECT_EQ(voice.afterPass, ScriptPassIndex(pass) + 1) << voice.line;
    EXPECT_THAT(voice.line, HasSubstr("kilometres an hour lower"));
    EXPECT_THAT(voice.line, Not(HasSubstr("not spoken")));
}

void ExpectOnlyPassNotLogged(const CoachLog& log, ScriptPass pass) {
    ASSERT_EQ(log.passes.size(), kScriptZones * kScriptLaps - 1);

    for (size_t i = 0; i < log.passes.size(); i++) {
        const size_t index = i < ScriptPassIndex(pass) ? i : i + 1;

        EXPECT_EQ(log.passes[i].zone, index % kScriptZones + 1)
            << "zone pass " << i + 1 << ": " << log.passes[i].line;
    }
}

void ExpectAllDifferences(const CoachLog& log, ScriptPass pass) {
    const CoachPass* logged = PassOf(log, pass);
    ASSERT_NE(logged, nullptr) << "the log has no line for the zone pass";

    EXPECT_TRUE(logged->hasSides) << logged->line;
    EXPECT_TRUE(logged->hasBrakeEarlier) << logged->line;
    EXPECT_TRUE(logged->hasSlowestLower) << logged->line;
    EXPECT_TRUE(logged->hasThrottleLater) << logged->line;
}

void ExpectNoBrakeDifference(const CoachLog& log, ScriptPass pass) {
    const CoachPass* logged = PassOf(log, pass);
    ASSERT_NE(logged, nullptr) << "the log has no line for the zone pass";

    EXPECT_TRUE(logged->compared) << logged->line;
    EXPECT_FALSE(logged->hasBrakeEarlier) << logged->line;
}

void ExpectNoThrottleDifference(const CoachLog& log, ScriptPass pass) {
    const CoachPass* logged = PassOf(log, pass);
    ASSERT_NE(logged, nullptr) << "the log has no line for the zone pass";

    EXPECT_TRUE(logged->compared) << logged->line;
    EXPECT_FALSE(logged->hasThrottleLater) << logged->line;
}

void ExpectNoDifferences(const CoachLog& log, ScriptPass pass) {
    const CoachPass* logged = PassOf(log, pass);
    ASSERT_NE(logged, nullptr) << "the log has no line for the zone pass";

    EXPECT_TRUE(logged->compared) << logged->line;
    EXPECT_FALSE(logged->hasSides) << logged->line;
    EXPECT_FALSE(logged->hasBrakeEarlier) << logged->line;
    EXPECT_FALSE(logged->hasSlowestLower) << logged->line;
    EXPECT_FALSE(logged->hasThrottleLater) << logged->line;
}

void ExpectSameFullThrottle(const CoachLog& log, ScriptPass pass) {
    const CoachPass* logged = PassOf(log, pass);
    ASSERT_NE(logged, nullptr) << "the log has no line for the zone pass";

    EXPECT_TRUE(logged->hasThrottleLater) << logged->line;
    EXPECT_NEAR(logged->throttleLaterM, 0, kMaxThrottleM) << logged->line;
}

void ExpectIncident(const CoachLog& log, ScriptPass pass) {
    const CoachPass* logged = PassOf(log, pass);
    ASSERT_NE(logged, nullptr) << "the log has no line for the zone pass";

    EXPECT_TRUE(logged->incident) << logged->line;
}

void ExpectNoActionSpoken(const CoachLog& log) {
    for (const CoachVoiceLine& voice : log.voiceLines) {
        EXPECT_THAT(voice.line, EndsWith("kilometres an hour lower."));
    }
}

void ExpectNothingSpoken(const CoachLog& log) {
    for (const CoachVoiceLine& voice : log.voiceLines) {
        ADD_FAILURE() << "voice line: " << voice.line;
    }
}

void ExpectSpeechReady(const std::string& obsLog) {
    EXPECT_NE(obsLog.find(kSpeechReady), std::string::npos) << "the speech program was not ready";
}

void ExpectVoiceLineSpokenToItsEnd(const std::string& obsLog) {
    EXPECT_NE(obsLog.find(kSpeechSpoken), std::string::npos) << "the voice line was not spoken to its end";
}

void ExpectNoSpeechFailure(const std::string& obsLog) {
    EXPECT_EQ(obsLog.find(kSpeechFailed), std::string::npos) << "the speech failed";
}

void ExpectReferenceHasBestPasses(const std::vector<bool>& hasBest) {
    ASSERT_EQ(hasBest.size(), kScriptZones)
        << "zones in the corner reference of " << kScriptCar << " at " << kScriptTrack << " (0: no file)";

    for (size_t i = 0; i < hasBest.size(); i++) {
        EXPECT_TRUE(hasBest[i]) << "zone " << i + 1 << " has no best pass";
    }
}
