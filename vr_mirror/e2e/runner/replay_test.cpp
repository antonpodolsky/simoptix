// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The e2e tests on replays of real sessions (replays.h): one test for each file in vr_mirror\e2e\replay\.
// With Look-ahead each held frame must still get the matcher's decision, though it is shown about half a
// second after the matcher's short memory moved on (vr_mirror\mirror_app\frame_hold.h).
#include <cctype>

#include "replays.h"
#include "scenario_expect.h"
#include "scenario_fixture.h"

namespace {

    class ReplayTest : public ScenarioTest, public testing::WithParamInterface<std::string> {};

    // The share of frames from the wrong pose that a replay may have at each smoothing (percent).
    struct WrongPoseLimits {
        double instant, lookahead;
    };

    constexpr WrongPoseLimits kTarget = {1.0, 1.0};

    // Limits above the target where the 64x32 thumbnails can't tell the lags apart
    // (.agents\skills\dev\findings\e2e.md, "Why the dust replay fails"), each just above its worst
    // measured run. Instant decides from the frames before each one only; Look-ahead in hindsight.
    const std::map<std::string, WrongPoseLimits> kOtherLimits = {
        // Target 4%. Lag 1 and lag 2 look alike in the thumbnails while the head barely moves,
        // and at two of the queue's three changes they fit "no change" better (pipeline_replay
        // --stage frame_matching: 4.3% even with a second of hindsight). Measured 6.9-9.7% (Instant)
        // and 4.4-5.5% (Look-ahead).
        {"queued_late_frames", {12.0, 7.0}},
        // Target 1%, met with hindsight (0.1-0.2%); from the frames before each, the dark
        // cockpit's noise re-times 1.3-1.9% (pipeline_replay --stage frame_matching: 1.6%).
        {"false_retiming_featureless_cockpit", {2.5, 1.0}},
        // One late frame that the arrival timing rounded onto the next frame's slot: the bug is a
        // single frame (0.1% of the run, 0.17 degree), so no frame may come out from the wrong pose.
        {"late_frame_same_slot", {0.0, 0.0}},
    };

    WrongPoseLimits WrongPoseLimitsOf(const std::string& replay) {
        const auto other = kOtherLimits.find(replay);

        return other == kOtherLimits.end() ? kTarget : other->second;
    }

    // The replay's name, where GoogleTest permits only letters, digits and underscores.
    std::string TestName(const testing::TestParamInfo<std::string>& info) {
        std::string name = info.param;

        for (char& letter : name) {
            if (!std::isalnum(static_cast<unsigned char>(letter))) {
                letter = '_';
            }
        }

        return name;
    }

    TEST_P(ReplayTest, FramesKeepThePosesTheyWereDrawnWith) {
        const Scenario scenario = ReplayScenario(GetParam());

        ASSERT_TRUE(fs::exists(scenario.fake.at("thumbs")))
            << "no real thumbnails (vr_mirror\\recording_analysis\\export_thumbs.py)";

        Limits instant;
        instant.minToolFps = 85;
        instant.maxMissedPct = 1;
        instant.maxWrongPosePct = WrongPoseLimitsOf(GetParam()).instant;

        Limits lookahead = instant;
        lookahead.maxWrongPosePct = WrongPoseLimitsOf(GetParam()).lookahead;

        const ScenarioRuns runs = RunAtBothSmoothings(scenario, instant, lookahead);

        ExpectCompleted(runs);
        ExpectWithinLimits(runs);
        ExpectLookaheadNoWorseThanInstant(runs);
    }

    INSTANTIATE_TEST_SUITE_P(Replays, ReplayTest, testing::ValuesIn(ReplayNames()), TestName);

}
