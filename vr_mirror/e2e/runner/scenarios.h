// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The e2e scenarios: what each one runs (head motion, fake runtime and tool settings) and the
// limits it is graded against. Knows nothing about running the tool or measuring.
#pragma once

#include <optional>

#include "common.h"
#include "patches.h"

// The limits a run's measures are graded against. A measure whose limit has no value is only reported.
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
        maxMismatchDeg = 1.5;  // on screen vs the tool's intended view (rms): catches gross breakage
    // ...in the worst captured frame (replays: the game's real poses are known)
    std::optional<double> maxWorstMismatchDeg;
    // replays only: frames re-projected from another pose than they were rendered with
    std::optional<double> maxWrongPosePct;
    std::optional<double> maxPoseErrorRmsDeg;  // replays only: rms angle between those poses over all frames
    // replays only: frames whose pose error changed visibly from the frame before
    std::optional<double> maxPoseJumpPct;
    std::optional<double> maxPoseDriftDeg;  // the pose error's mean over the run: no drift
    // the view's width on screen against the one its zoom asks for (degrees between the quarter patches)
    std::optional<double> maxViewWidthErrorDeg = 0.2;
    std::optional<double>
        maxBlackEdgePct = 0;  // captured frames with black at an edge (view outside the game image)
    std::optional<double> maxEdgeClampPct;      // frames where the last-resort edge limit acted
    std::optional<double> maxStalls;            // view slowing to a near stop and speeding up again mid-turn
    std::optional<double> maxLagDeg;            // how far the view may trail the head
    std::optional<double> maxViewFromImageDeg;  // how far the view may look from its image (no smoothing: ~0)
    std::optional<double> minToolFps = 85;      // the tool must keep up with the game (90 fps)
    std::optional<double> maxMissedPct = 1;     // game frames the tool never showed
    // longest gap between the tool's frames (informational: the fake can be late too)
    std::optional<double> maxToolGapMs;
    std::optional<double>
        maxObsRepeatPct;  // 60 fps window-capture repeats (a Windows capture limit; informational)
    std::optional<double> maxTrackErrorDeg;  // stabilization off: view vs head after best time alignment
    std::optional<double> maxRollDeg;        // roll lock on: horizon tilt of the view
    // ...on the frames where the view looks more than 15° up or down (kPitchedDeg, measures.cpp)
    std::optional<double> maxPitchedRollDeg;
    std::optional<double> minValidPct = 95;  // frames whose colors decoded to a valid direction
    std::optional<double>
        maxIdleCallsPerSec;  // game_start_s: calls into the runtime per second while no game ran
    std::optional<double> maxStartMissed;  // game_start_s: the game's first frames the tool didn't show
};

// The smoothings each scenario runs at: 0 Instant, 1 Look-ahead.
constexpr int kSmoothings = 2;

struct Scenario {
    std::string name, description, motion;
    // The scenario it is a smoothing variant of (its Instant name), and the smoothing it runs at
    // (0 Instant, 1 Look-ahead; the tool's setting `smoothing` is one more).
    std::string base;
    int smoothing = 0;
    double seconds = 12;
    // The tool's window (client size, WxH). Small: what is read from it (direction, roll, black
    // borders) reads the same at 320x180 as larger, and replays are judged by poses
    // (.agents\skills\dev\reference\e2e_results.md, "Window size").
    std::string output = "320x180";
    std::map<std::string, std::string> fake;      // extra fake runtime settings
    std::map<std::string, std::string> settings;  // simoptix_vr_mirror.ini overrides
    Limits limits;
    // patches (Bit(Patch)) where no direction code counts as black; 0: unchecked
    int borderPatches = kEdgePatches;
    // The view's direction can be read on screen (the center patches show direction codes); not
    // in replays with real thumbnails, which cover the middle of the image.
    bool viewOnScreen = true;
    // The poses each game frame was drawn with are what the tool can look up, so its pose measures
    // (frames from the wrong pose, visible pose jumps) are exact: replays, and the synthetic
    // scenarios whose game falls behind (queue_lag), since the fake predicts each slot once.
    bool posesExact = false;
    // Compare the view and smoothing measures of its Look-ahead run with Instant
    // (compare.h); off where the view isn't what the scenario is about (only its frame measures).
    bool compareView = true;
    std::string error;  // why it can't run (e.g. a replay's thumbnails missing): reported as a fail
};

// One e2e test: a scenario at every smoothing, by smoothing (0 Instant, 1 Look-ahead), named after its
// Instant run.
struct ScenarioSmoothings {
    std::string name;
    Scenario bySmoothing[kSmoothings];
};

// The name of smoothing `smoothing` (0 Instant, 1 Look-ahead), as the results show it.
const char* SmoothingName(int smoothing);
// Whether the scenario's frames come from the fake game with the OpenXR layer's frames
// (frame_source=openxr), and not from the fake PVR runtime.
bool UsesOpenXr(const Scenario& sc);
// The built-in synthetic scenarios, each at every smoothing (Instant keeps the name; then
// <name>_lookahead).
std::vector<Scenario> BuiltInScenarios();
// Every vr_mirror/e2e/replay/*.csv (a real session from the OBS plugin's frame trace) becomes a scenario.
void AddReplayScenarios(const fs::path& replayDir, std::vector<Scenario>* out);
// Every scenario at every smoothing, in the order above: the built-in ones, then the replays in
// `replayDir`.
std::vector<ScenarioSmoothings> AllScenarios(const fs::path& replayDir);
