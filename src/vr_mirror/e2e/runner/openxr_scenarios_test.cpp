// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The e2e tests on the OpenXR layer's frames, with synthetic head motion. The fake game publishes each frame
// as the layer does, with the display slot it was drawn for and its exact pose, so every frame's pose must
// be the one it was drawn with, whatever the game's timing. The table in src\vr_mirror\e2e\README.md
// ("Scenarios") says what each scenario is, by its name.
// .agents\skills\dev\reference\e2e.md says how to run them.
#include "scenario_expect.h"
#include "scenario_fixture.h"

namespace {

    class OpenXrScenarioTest : public ScenarioTest {};

    TEST_F(OpenXrScenarioTest, ShouldSmoothRacingShake_AndNotStall) {
        Scenario scenario;
        scenario.name = "openxr_stabilization";
        scenario.motion = "racing+heartbeat";
        scenario.seconds = 15;
        scenario.settings["frame_source"] = "openxr";
        scenario.posesExact = true;

        Limits instant;
        instant.minToolFps = 85;
        instant.maxMissedPct = 1;
        instant.minValidPct = 95;
        instant.maxMismatchDeg = 1.5;
        instant.maxViewWidthErrorDeg = 0.2;
        instant.maxBlackEdgePct = 0;
        instant.maxWrongPosePct = 0;
        instant.maxStalls = 0;
        instant.maxSmoothedRatio = 0.5;

        Limits lookahead = instant;
        lookahead.maxSmoothedRatio = 0.1;

        const ScenarioRuns runs = RunAtBothSmoothings(scenario, instant, lookahead);

        ExpectCompleted(runs);
        ExpectWithinLimits(runs);
        ExpectLookaheadNoWorseThanInstant(runs);
    }

    TEST_F(OpenXrScenarioTest, ShouldNotStall_WhenFramesAreDropped) {
        Scenario scenario;
        scenario.name = "openxr_dropped_frames";
        scenario.motion = "racing+heartbeat";
        scenario.seconds = 15;
        scenario.fake["drop_rate"] = "0.05";
        scenario.settings["frame_source"] = "openxr";
        scenario.posesExact = true;

        Limits instant;
        instant.minToolFps = 80;
        instant.maxMissedPct = 1;
        instant.minValidPct = 95;
        instant.maxMismatchDeg = 1.5;
        instant.maxViewWidthErrorDeg = 0.2;
        instant.maxBlackEdgePct = 0;
        instant.maxWrongPosePct = 0;
        instant.maxStalls = 0;
        instant.maxSmoothedRatio = 0.7;

        Limits lookahead = instant;
        lookahead.maxSmoothedRatio = 0.1;

        const ScenarioRuns runs = RunAtBothSmoothings(scenario, instant, lookahead);

        ExpectCompleted(runs);
        ExpectWithinLimits(runs);
        ExpectLookaheadNoWorseThanInstant(runs);
    }

    TEST_F(OpenXrScenarioTest, ShouldKeepDrawnPoses_WhenFramesAreLate) {
        Scenario scenario;
        scenario.name = "openxr_game_behind";
        scenario.motion = "glances+head_tremor+heartbeat";
        scenario.seconds = 15;
        scenario.fake["queue_lag"] = "2";
        scenario.fake["drop_rate"] = "0.09";
        scenario.settings["frame_source"] = "openxr";
        scenario.posesExact = true;

        Limits limits;
        limits.minToolFps = 75;
        limits.maxMissedPct = 1;
        limits.minValidPct = 95;
        limits.maxMismatchDeg = 1.5;
        limits.maxViewWidthErrorDeg = 0.2;
        limits.maxBlackEdgePct = 0;
        limits.maxWrongPosePct = 0;
        limits.maxStalls = 0;
        limits.maxPoseJumpPct = 0;

        const ScenarioRuns runs = RunAtBothSmoothings(scenario, limits, limits);

        ExpectCompleted(runs);
        ExpectWithinLimits(runs);
        ExpectLookaheadNoWorseThanInstant(runs);
    }

    TEST_F(OpenXrScenarioTest, ShouldShowEachFramesOwnImage_WhenGameStalls) {
        Scenario scenario;
        scenario.name = "openxr_stall";
        scenario.motion = "racing+heartbeat";
        scenario.seconds = 15;
        // The next frame's image is released while the frame before is still in xrEndFrame (issue 12).
        scenario.fake["render_thread"] = "1";
        scenario.fake["stall_every_s"] = "3";
        scenario.fake["stall_ms"] = "64";
        scenario.settings["frame_source"] = "openxr";
        scenario.posesExact = true;

        Limits limits;
        limits.minToolFps = 80;
        limits.maxMissedPct = 1;
        limits.minValidPct = 95;
        limits.maxMismatchDeg = 0.2;       // openxr_stabilization: 0.05 deg rms
        limits.maxWorstMismatchDeg = 0.5;  // ...0.15 deg; the image of the next frame: 2.8 deg
        limits.maxViewWidthErrorDeg = 0.2;
        limits.maxBlackEdgePct = 0;
        limits.maxWrongPosePct = 0;

        const ScenarioRuns runs = RunAtBothSmoothings(scenario, limits, limits);

        ExpectCompleted(runs);
        ExpectWithinLimits(runs);
        ExpectLookaheadNoWorseThanInstant(runs);
    }

    TEST_F(OpenXrScenarioTest, ShouldShowNoBlackBorders_InFastTurns) {
        Scenario scenario;
        scenario.name = "openxr_black_borders";
        scenario.motion = "edge_test+heartbeat";
        scenario.seconds = 13;
        scenario.settings["frame_source"] = "openxr";
        scenario.posesExact = true;

        Limits instant;
        instant.minToolFps = 85;
        instant.maxMissedPct = 1;
        instant.minValidPct = 95;
        instant.maxMismatchDeg = 1.5;
        instant.maxViewWidthErrorDeg = 0.2;
        instant.maxBlackEdgePct = 0;
        instant.maxWrongPosePct = 0;
        instant.maxStalls = 0;
        instant.maxPitchedRollDeg = 0.5;  // as in black_borders (2.0° with the aim, unlevelled)

        Limits lookahead = instant;
        lookahead.maxSmoothedRatio = 1.0;

        const ScenarioRuns runs = RunAtBothSmoothings(scenario, instant, lookahead);

        ExpectCompleted(runs);
        ExpectWithinLimits(runs);
        ExpectLookaheadNoWorseThanInstant(runs);
    }

    TEST_F(OpenXrScenarioTest, ShouldShowFirstFrames_WhenGameStartsLate) {
        Scenario scenario;
        scenario.name = "openxr_game_starts_late";
        scenario.motion = "heartbeat";
        scenario.seconds = 9;
        scenario.fake["game_start_s"] = "5";  // the layer appears only when the game's session starts
        scenario.settings["frame_source"] = "openxr";
        scenario.posesExact = true;
        scenario.viewOnScreen = false;
        scenario.borderPatches = 0;
        scenario.compareView = false;

        Limits limits;
        limits.maxMissedPct = 1;
        limits.maxWrongPosePct = 0;
        limits.maxStartMissed = 1;

        const ScenarioRuns runs = RunAtBothSmoothings(scenario, limits, limits);

        ExpectCompleted(runs);
        ExpectWithinLimits(runs);
        ExpectLookaheadNoWorseThanInstant(runs);
    }

    TEST_F(OpenXrScenarioTest, ShouldShowFrames_WhenGameMakesManySwapchains) {
        Scenario scenario;
        scenario.name = "openxr_many_swapchains";
        scenario.motion = "heartbeat";
        scenario.seconds = 6;
        // More swapchains in all (46) than the layer tracks at a time (kMaxChains), but fewer in a session.
        scenario.fake["other_swapchains"] = "9";
        scenario.fake["earlier_sessions"] = "4";
        scenario.settings["frame_source"] = "openxr";
        scenario.posesExact = true;
        scenario.compareView = false;

        Limits limits;
        limits.maxMissedPct = 1;
        limits.minValidPct = 95;
        limits.maxWrongPosePct = 0;

        const ScenarioRuns runs = RunAtBothSmoothings(scenario, limits, limits);

        ExpectCompleted(runs);
        ExpectWithinLimits(runs);
        ExpectLookaheadNoWorseThanInstant(runs);
    }

    TEST_F(OpenXrScenarioTest, ShouldShowOnlyNewerGame_WhenTwoGamesRun) {
        Scenario scenario;
        scenario.name = "openxr_two_games";
        scenario.motion = "racing+heartbeat";
        scenario.seconds = 15;
        // The older game's head doesn't move and its image is smaller, so a frame of it that the mirror app
        // shows looks the wrong way.
        scenario.olderGameMotion = "still";
        scenario.olderGameSettings["width"] = "1271";
        scenario.olderGameSettings["height"] = "1042";
        scenario.settings["frame_source"] = "openxr";
        scenario.posesExact = true;
        scenario.compareView = false;

        Limits limits;
        limits.minToolFps = 85;
        limits.maxMissedPct = 1;
        limits.minValidPct = 95;
        limits.maxMismatchDeg = 0.2;       // as in openxr_stall
        limits.maxWorstMismatchDeg = 0.5;  // as in openxr_stall
        limits.maxViewWidthErrorDeg = 0.2;
        limits.maxBlackEdgePct = 0;
        limits.maxWrongPosePct = 0;

        const ScenarioRuns runs = RunAtBothSmoothings(scenario, limits, limits);

        ExpectCompleted(runs);
        ExpectWithinLimits(runs);
        ExpectLookaheadNoWorseThanInstant(runs);
    }

}
