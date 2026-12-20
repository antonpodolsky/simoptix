// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// A scenario of the e2e tests: what it runs (head motion, fake runtime and tool settings), and the
// limits it is graded against. Knows nothing about running the tool or measuring.
#pragma once

#include <optional>

#include "common.h"
#include "patches.h"

// The limits a run's measures are graded against. A measure whose limit has no value is only reported,
// or graded only in the comparison with Instant (compare.h).
struct Limits {
    std::optional<double> maxSmoothedRatio;      // jitter of the tool's intended view relative to the head's
    std::optional<double> maxSmoothedJitterDeg;  // ...or absolute (when the head itself barely jitters)
    // the view's jitter as a 60 fps recording shows it (held frames included)
    std::optional<double> maxRecordedJitterDeg;
    // On-screen results depend on which head pose the game really renders with, which the fake
    // can only model (.agents\skills\dev\findings\e2e.md, "Open question: the fake game's pose"). They are
    // reported, and graded only where a limit is set.
    std::optional<double> maxJitterDeg;    // high-frequency wobble of the view on screen (rms)
    std::optional<double> maxJitterRatio;  // that wobble relative to the head's own
    std::optional<double>
        maxMismatchDeg;  // on screen vs the tool's intended view (rms): catches gross breakage
    // ...in the worst captured frame (replays: the game's real poses are known)
    std::optional<double> maxWorstMismatchDeg;
    // This one and the next three: replays, and scenarios with posesExact.
    // frames re-projected from another pose than they were rendered with
    std::optional<double> maxWrongPosePct;
    std::optional<double> maxPoseErrorRmsDeg;  // rms angle between those poses over all frames
    // frames whose pose error changed visibly from the frame before
    std::optional<double> maxPoseJumpPct;
    std::optional<double> maxPoseDriftDeg;  // the pose error's mean over the run: no drift
    // the view's width on screen against the one its zoom asks for (degrees between the quarter patches)
    std::optional<double> maxViewWidthErrorDeg;
    std::optional<double>
        maxBlackEdgePct;  // captured frames with black at an edge (view outside the game image)
    std::optional<double> maxEdgeClampPct;      // frames where the last-resort edge limit acted
    std::optional<double> maxStalls;            // view slowing to a near stop and speeding up again mid-turn
    std::optional<double> maxLagDeg;            // how far the view may trail the head
    std::optional<double> maxViewFromImageDeg;  // how far the view may look from its image (no smoothing: ~0)
    std::optional<double> minToolFps;           // the tool must keep up with the game (90 fps)
    std::optional<double> maxMissedPct;         // game frames the tool never showed
    // longest gap between the tool's frames (informational: the fake can be late too)
    std::optional<double> maxToolGapMs;
    std::optional<double>
        maxObsRepeatPct;  // 60 fps window-capture repeats (a Windows capture limit; informational)
    std::optional<double> maxTrackErrorDeg;  // stabilization off: view vs head after best time alignment
    std::optional<double> maxRollDeg;        // roll lock on: horizon tilt of the view
    // ...on the frames where the view looks more than 15° up or down (kPitchedDeg, measures.cpp)
    std::optional<double> maxPitchedRollDeg;
    std::optional<double> minValidPct;  // frames whose colors decoded to a valid direction
    std::optional<double>
        maxIdleCallsPerSec;  // game_start_s: calls into the runtime per second while no game ran
    std::optional<double> maxStartMissed;  // game_start_s: the game's first frames the tool didn't show
};

// The smoothings each scenario runs at: 0 Instant, 1 Look-ahead.
constexpr int kSmoothings = 2;

struct Scenario {
    std::string name;  // also its folder's, in src\vr_mirror\e2e\out\ (Look-ahead's run adds _lookahead)
    std::string motion;
    int smoothing = 0;  // 0 Instant, 1 Look-ahead; the tool's setting `smoothing` is one more
    double seconds = 12;
    // The tool's window (client size, WxH). Small: what is read from it (direction, roll, black
    // borders) reads the same at 320x180 as larger, and replays are judged by poses
    // (.agents\skills\dev\reference\e2e_results.md, "Window size").
    std::string output = "320x180";
    std::map<std::string, std::string> fake;      // extra fake runtime settings
    std::map<std::string, std::string> settings;  // simoptix_vr_mirror.ini overrides
    // The motion and the settings of a second fake OpenXR game, which runs when the scenario's game starts
    // and closes halfway through the captures. Without a motion there is no second game.
    std::string olderGameMotion;
    std::map<std::string, std::string> olderGameSettings;
    Limits limits;  // of this smoothing (ScenarioTest sets it)
    // patches (Bit(Patch)) where no direction code counts as black; 0: unchecked
    int borderPatches = kEdgePatches;
    // The view's direction can be read on screen (the center patches show direction codes); not
    // in replays with real thumbnails, which cover the middle of the image.
    bool viewOnScreen = true;
    // The poses each game frame was drawn with are what the tool can look up, so its pose measures
    // (frames from the wrong pose, visible pose jumps) are exact: the synthetic scenarios whose game falls
    // behind (queue_lag), since the fake predicts each slot once, and all OpenXR scenarios. A replay's poses
    // are always exact, and it does not set this.
    bool posesExact = false;
    // Compare the view and smoothing measures of its Look-ahead run with Instant
    // (compare.h); off where the view isn't what the scenario is about (only its frame measures).
    bool compareView = true;
};

// The name of smoothing `smoothing` (0 Instant, 1 Look-ahead), as the results show it.
const char* SmoothingName(int smoothing);
// Whether the scenario's frames come from the fake game with the OpenXR layer's frames
// (frame_source=openxr), and not from the fake PVR runtime.
bool UsesOpenXr(const Scenario& sc);
