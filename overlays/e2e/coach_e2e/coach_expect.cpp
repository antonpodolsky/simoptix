// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "coach_expect.h"

#include <windows.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <iterator>
#include <memory>
#include <vector>

#include "shared/telemetry/games/lmu/fake/corner_scripts.h"
#include "shared/telemetry/reference_file.h"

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
    // least this, s, with a slowest speed that differs by at least this, km/h (3 m/s is 10.8 km/h).
    constexpr double kMinTime = 0.05, kMinSpeed = 5;

    // The scripts that are corners, in their order: the corner with the number n is at n - 1.
    std::vector<const Expected*> ExpectedCorners() {
        std::vector<const Expected*> corners;

        for (const Expected& e : kExpected) {
            if (e.counts) {
                corners.push_back(&e);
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

    // The place of a pass in the log, from 0.
    size_t PassIndex(unsigned lap, unsigned zone) {
        return static_cast<size_t>(lap - 1) * kZones + (zone - 1);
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
        const Expected& e = *corners[i];
        const CoachCorner* corner = CornerWithNumber(log, i + 1);

        if (!corner) {
            ADD_FAILURE() << e.script << ": no corner " << i + 1 << " in the log";
        } else if (*e.action == 0) {
            EXPECT_EQ(corner->verdict, e.finding) << e.script << ": " << corner->line;
        } else {
            // The finding's share stands between the two. It depends on the analysis's means at the edges
            // of a stage, so it isn't checked.
            EXPECT_THAT(
                corner->verdict,
                AllOf(StartsWith(std::string(e.finding) + ", "), EndsWith(std::string(": ") + e.action))
            ) << e.script
              << ": " << corner->line;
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
    ASSERT_EQ(log.passes.size(), kZones * kLaps);

    for (size_t i = 0; i < log.passes.size(); i++) {
        EXPECT_EQ(log.passes[i].zone, i % kZones + 1) << "zone pass " << i + 1 << ": " << log.passes[i].line;
    }
}

void ExpectOnlyFirstLapNotCompared(const CoachLog& log) {
    for (size_t i = 0; i < log.passes.size(); i++) {
        EXPECT_EQ(log.passes[i].compared, i >= kZones) << "zone pass " << i + 1 << ": " << log.passes[i].line;
    }
}

void ExpectSlowerPassWithLowerSpeed(const CoachLog& log, unsigned lap, unsigned zone) {
    ASSERT_GT(log.passes.size(), PassIndex(lap, zone));
    const CoachPass& pass = log.passes[PassIndex(lap, zone)];

    EXPECT_GE(pass.lost, kMinTime) << pass.line;
    EXPECT_GE(pass.slowerApex, kMinSpeed) << pass.line;
    EXPECT_FALSE(pass.best) << pass.line;
}

void ExpectFasterPassIsTheBest(const CoachLog& log, unsigned lap, unsigned zone) {
    ASSERT_GT(log.passes.size(), PassIndex(lap, zone));
    const CoachPass& pass = log.passes[PassIndex(lap, zone)];

    EXPECT_LE(pass.lost, -kMinTime) << pass.line;
    EXPECT_LE(pass.slowerApex, -kMinSpeed) << pass.line;
    EXPECT_TRUE(pass.best) << pass.line;
}

void ExpectOnlyPassSpoken(const CoachLog& log, unsigned lap, unsigned zone) {
    ASSERT_EQ(log.voiceLines.size(), 1u);
    const CoachVoiceLine& voice = log.voiceLines[0];

    EXPECT_EQ(voice.afterPass, PassIndex(lap, zone) + 1) << voice.line;
    EXPECT_THAT(voice.line, HasSubstr("kilometres an hour lower"));
    EXPECT_THAT(voice.line, Not(HasSubstr("not spoken")));
}

void ExpectSpeakerConnected(const std::string& obsLog) {
    EXPECT_NE(obsLog.find(kSpeakerReady), std::string::npos)
        << "the speaker did not connect to Windows' text-to-speech";
}

void ExpectNoSpeechFailure(const std::string& obsLog) {
    EXPECT_EQ(obsLog.find("ISpVoice::Speak failed"), std::string::npos) << "the text-to-speech failed";
}

void ExpectReferenceHasBestPasses(const std::filesystem::path& appData) {
    ASSERT_TRUE(SetEnvironmentVariableW(L"LOCALAPPDATA", appData.c_str()));

    const auto track = std::make_unique<CornerReference::Track>();  // about 160 kB: not on the stack
    ASSERT_TRUE(LoadReference(kScriptCar, kScriptTrack, track.get()))
        << "no corner reference of " << kScriptCar << " at " << kScriptTrack;
    ASSERT_EQ(track->zoneCount, kZones);

    for (unsigned i = 0; i < kZones; i++) {
        EXPECT_TRUE(track->zones[i].hasBest) << "zone " << i + 1 << " has no best pass";
    }
}
