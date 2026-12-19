// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The ids of the plugins' sources in OBS, and the log texts, that the tests of both plugins use. Knows
// nothing about running OBS (private_obs.h) or what a test checks.
#pragma once

// The source ids, as OBS knows them.
constexpr const char* kPimaxMirror = "simoptix_pimax_mirror";
constexpr const char* kOpenXrMirror = "simoptix_openxr_mirror";
constexpr const char* kGMeterOverlay = "simoptix_gmeter_overlay";
constexpr const char* kPerformanceOverlay = "simoptix_performance_overlay";
constexpr const char* kCoachOverlay = "simoptix_coach_overlay";

// The telemetry reader has started, and finds no game.
constexpr const char* kWaitingForGame = "telemetry: waiting for a game";

// How the Coach Overlay's line of a zone pass starts: the car has left a zone.
constexpr const char* kZonePassLine = "Coach Overlay: zone ";
