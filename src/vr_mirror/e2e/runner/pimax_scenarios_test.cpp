// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The e2e tests on the Pimax source's frames, with synthetic head motion. The table in
// src\vr_mirror\e2e\README.md ("Scenarios") says what each scenario is, by its name.
// .agents\skills\dev\reference\e2e.md says how to run them.
#include "scenario_expect.h"
#include "scenario_fixture.h"

namespace {

    class PimaxScenarioTest : public ScenarioTest {};

    TEST_F(PimaxScenarioTest, ShouldSmoothRacingShake_AndNotStall) {
        Scenario scenario;
        scenario.name = "stabilization";
        scenario.motion = "racing+heartbeat";
        scenario.seconds = 15;

        Limits instant;
        instant.minToolFps = 85;
        instant.maxMissedPct = 1;
        instant.minValidPct = 95;
        instant.maxMismatchDeg = 1.5;
        instant.maxViewWidthErrorDeg = 0.2;
        instant.maxBlackEdgePct = 0;
        instant.maxStalls = 0;
        // The shake while glancing: ~0.4 at Instant (pinned to the head: 0.65).
        instant.maxSmoothedRatio = 0.5;

        Limits lookahead = instant;
        lookahead.maxSmoothedRatio = 0.1;  // ~0.02

        const ScenarioRuns runs = RunAtBothSmoothings(scenario, instant, lookahead);

        ExpectCompleted(runs);
        ExpectWithinLimits(runs);
        ExpectLookaheadNoWorseThanInstant(runs);
    }

    TEST_F(PimaxScenarioTest, ShouldNotStall_WhenFramesAreDropped) {
        Scenario scenario;
        scenario.name = "dropped_frames";
        scenario.motion = "racing+heartbeat";
        scenario.seconds = 15;
        scenario.fake["drop_rate"] = "0.05";

        Limits instant;
        instant.minToolFps = 80;  // 95% of 90 fps arrive
        instant.maxMissedPct = 1;
        instant.minValidPct = 95;
        instant.maxMismatchDeg = 1.5;
        instant.maxViewWidthErrorDeg = 0.2;
        instant.maxBlackEdgePct = 0;
        instant.maxStalls = 0;
        // Instant's view gets shakier with drops: 0.49-0.57 of the head's (without: 0.39-0.44).
        instant.maxSmoothedRatio = 0.7;

        Limits lookahead = instant;
        lookahead.maxSmoothedRatio = 0.1;

        const ScenarioRuns runs = RunAtBothSmoothings(scenario, instant, lookahead);

        ExpectCompleted(runs);
        ExpectWithinLimits(runs);
        ExpectLookaheadNoWorseThanInstant(runs);
    }

    TEST_F(PimaxScenarioTest, ShouldHidePulseAndTremor_WhenHeadIsStill) {
        Scenario scenario;
        scenario.name = "head_still";
        scenario.motion = "heartbeat+head_tremor";
        scenario.seconds = 12;

        Limits limits;
        limits.minToolFps = 85;
        limits.maxMissedPct = 1;
        limits.minValidPct = 95;
        limits.maxMismatchDeg = 1.5;
        limits.maxViewWidthErrorDeg = 0.2;
        limits.maxBlackEdgePct = 0;
        limits.maxStalls = 0;
        limits.maxRollDeg = 0.2;
        // What's left of the pulse and tremor: under a tenth of a pixel.
        limits.maxSmoothedJitterDeg = 0.005;

        const ScenarioRuns runs = RunAtBothSmoothings(scenario, limits, limits);

        ExpectCompleted(runs);
        ExpectWithinLimits(runs);
        ExpectLookaheadNoWorseThanInstant(runs);
    }

    TEST_F(PimaxScenarioTest, ShouldFollowHead_AndKeepHorizonLevel_AtStrengthZero) {
        Scenario scenario;
        scenario.name = "no_smoothing";
        scenario.motion = "racing+heartbeat";
        scenario.seconds = 15;
        scenario.settings["smoothing_strength"] = "0";

        Limits limits;
        limits.minToolFps = 85;
        limits.maxMissedPct = 1;
        limits.minValidPct = 95;
        limits.maxMismatchDeg = 1.5;
        limits.maxViewWidthErrorDeg = 0.2;
        limits.maxBlackEdgePct = 0;
        limits.maxRollDeg = 0.2;
        limits.maxViewFromImageDeg = 0.001;  // float rounding: 0.00002 deg

        const ScenarioRuns runs = RunAtBothSmoothings(scenario, limits, limits);

        ExpectCompleted(runs);
        ExpectWithinLimits(runs);
        ExpectLookaheadNoWorseThanInstant(runs);
    }

    TEST_F(PimaxScenarioTest, ShouldShowNoBlackBorders_InFastTurns) {
        Scenario scenario;
        scenario.name = "black_borders";
        scenario.motion = "edge_test+heartbeat";
        scenario.seconds = 13;  // one 12 s cycle of edge_test

        Limits instant;
        instant.minToolFps = 85;
        instant.maxMissedPct = 1;
        instant.minValidPct = 95;
        instant.maxMismatchDeg = 1.5;
        instant.maxViewWidthErrorDeg = 0.2;
        instant.maxBlackEdgePct = 0;
        instant.maxStalls = 0;
        // The screen looks along the head turned by the eye's cant and the aim at the image's middle,
        // so it tilts as the head pitches unless that camera itself is levelled: 1.22° here with the
        // Pimax eye's 2° cant, 0.29° levelled. (Its worst tilt at level pitch, 1.1°, is another matter.)
        instant.maxPitchedRollDeg = 0.5;

        Limits lookahead = instant;
        lookahead.maxSmoothedRatio = 1.0;  // ~0.24 (Instant: 1.8-2.8)

        const ScenarioRuns runs = RunAtBothSmoothings(scenario, instant, lookahead);

        ExpectCompleted(runs);
        ExpectWithinLimits(runs);
        ExpectLookaheadNoWorseThanInstant(runs);
    }

    TEST_F(PimaxScenarioTest, ShouldShowNoBlackBorders_InFastTurns_AtLowZoom) {
        Scenario scenario;
        scenario.name = "black_borders_low_zoom";
        scenario.motion = "edge_test+heartbeat";
        scenario.seconds = 13;
        scenario.settings["zoom"] = "1.2";

        // Instant's catch-up clamps 1.6-1.7% here (jitter 3.1-3.5), so those two have no limit.
        Limits instant;
        instant.minToolFps = 85;
        instant.maxMissedPct = 1;
        instant.minValidPct = 95;
        instant.maxMismatchDeg = 1.5;
        instant.maxViewWidthErrorDeg = 0.2;
        instant.maxBlackEdgePct = 0;
        instant.maxStalls = 0;

        // Look-ahead's window shows each edge coming and the path is pulled in ahead of time, so the
        // last-resort limit, a jerk, mustn't act. It sees half a second ahead, too little to ease in much:
        // 0.85-1.05 (before: 1.02-1.05 with 1.6% clamped), so its check is the clamps.
        Limits lookahead = instant;
        lookahead.maxSmoothedRatio = 1.2;
        lookahead.maxEdgeClampPct = 0.5;  // 0% measured

        const ScenarioRuns runs = RunAtBothSmoothings(scenario, instant, lookahead);

        ExpectCompleted(runs);
        ExpectWithinLimits(runs);
        ExpectLookaheadNoWorseThanInstant(runs);
    }

    TEST_F(PimaxScenarioTest, ShouldKeepLateFramesFromJumping_WithCockpitCorrection) {
        Scenario scenario;
        scenario.name = "queued_cockpit";
        scenario.motion = "glances+head_tremor+heartbeat";
        scenario.seconds = 15;
        scenario.fake["cockpit"] = "1";
        // As in a real race at 82 fps (278 visible jumps a minute).
        scenario.fake["queue_lag"] = "2";
        scenario.fake["drop_rate"] = "0.09";
        scenario.settings["drawn_pose"] = "2";
        // Judged by poses (exact here), not on screen: the cockpit holds no direction codes.
        scenario.posesExact = true;
        scenario.viewOnScreen = false;
        scenario.borderPatches = 0;

        Limits limits;
        limits.minToolFps = 75;  // 91% of 90 fps arrive
        limits.maxMissedPct = 1;
        limits.maxStalls = 0;
        limits.maxPoseJumpPct = 2;
        limits.maxPoseDriftDeg = 0.5;

        const ScenarioRuns runs = RunAtBothSmoothings(scenario, limits, limits);

        ExpectCompleted(runs);
        ExpectWithinLimits(runs);
        ExpectLookaheadNoWorseThanInstant(runs);
    }

    TEST_F(PimaxScenarioTest, ShouldNotStall_WithSlotCheckOnly_WhenFramesAreLate) {
        Scenario scenario;
        scenario.name = "queued_cockpit_slot_check";
        scenario.motion = "glances+head_tremor+heartbeat";
        scenario.seconds = 15;
        scenario.fake["cockpit"] = "1";
        scenario.fake["queue_lag"] = "2";
        scenario.fake["drop_rate"] = "0.09";
        scenario.settings["drawn_pose"] = "1";
        scenario.posesExact = true;
        scenario.viewOnScreen = false;
        scenario.borderPatches = 0;

        // Its pose jumps and drift are only reported, to compare with the cockpit correction's.
        Limits limits;
        limits.minToolFps = 75;
        limits.maxMissedPct = 1;
        limits.maxStalls = 0;

        const ScenarioRuns runs = RunAtBothSmoothings(scenario, limits, limits);

        ExpectCompleted(runs);
        ExpectWithinLimits(runs);
        ExpectLookaheadNoWorseThanInstant(runs);
    }

    TEST_F(PimaxScenarioTest, ShouldShowFirstFrames_WhenGameStartsLate) {
        Scenario scenario;
        scenario.name = "game_starts_late";
        scenario.motion = "heartbeat";
        scenario.seconds = 9;  // capture from 1.5 s: idle from 2 s, the game from 5 s
        scenario.fake["game_start_s"] = "5";
        // Nothing is drawn before the game starts; judged by the mirror app's trace.
        scenario.viewOnScreen = false;
        scenario.borderPatches = 0;
        // It would compare a few seconds of a still head after a start with the first frames.
        scenario.compareView = false;

        // No minToolFps: the mirror app's frame rate would count the wait (the others grade it).
        Limits limits;
        limits.maxMissedPct = 1;
        limits.maxIdleCallsPerSec = 50;  // full rate is ~2,500/s; idle: status checks and handles only
        limits.maxStartMissed = 1;

        const ScenarioRuns runs = RunAtBothSmoothings(scenario, limits, limits);

        ExpectCompleted(runs);
        ExpectWithinLimits(runs);
        ExpectLookaheadNoWorseThanInstant(runs);
    }

}
