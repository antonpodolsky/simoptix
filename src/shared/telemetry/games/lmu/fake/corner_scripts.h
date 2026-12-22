// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// Corner scripts: made-up corners, one after another, for the fake LMU's --corners (lmu_fake.cpp) and the
// coach test (src\overlays\e2e\coach_e2e), which checks what the Coach Overlay logs for each.
//
// Each script drives the car through one corner, or through a lift that isn't one. The verdict that the
// corner analysis (src\shared\telemetry\analyses\corner_analysis.h) must find for each is in the coach test's
// table (kExpected in src\overlays\e2e\coach_e2e\coach_expect.cpp), under the script's name. The car's G is
// set as a share of its grip (the analysis's own limits at its speed) and a direction (0 degrees braking, 90
// cornering, 180 accelerating), so a script says where the car is at, under or over its limit. Every
// value goes in straight lines between a script's keys. The corners turn left and right in turn.
//
// The corner scripts have no track. After them the car drives 3 laps of a track with 3 corners, all at the
// limit, for the corner reference (src\shared\telemetry\analyses\corner_reference.h): lap 1 learns the zones
// and their best passes. In lap 2 the second corner's slowest speed is 3 m/s lower, and in lap 3 it is 3 m/s
// higher. The last corner of each lap goes on to the line at the straight's speed, so each lap has the same
// length. Then the car crosses the line into lap 4, which ends lap 3's last zone, and 1 s later it leaves
// the track: the samples have no track again, so lap 4 has no zone passes.
//
// Logic only: time in, car out. Knows nothing about LMU or OBS.
#pragma once

#include <cstddef>

#include "shared/telemetry/demo_lap.h"

// The car at one moment of the scripts: as the demo lap's (demo_lap.h), whether its wheels are off the
// road, and its lap as LMU publishes it.
struct ScriptSample {
    DemoSample car;
    bool offRoad;
    int lap;             // 0 in the corner scripts, which have no track
    double lapStart;     // s from the run's start
    double lapDistance;  // m from the line
    double trackLength;  // m: the lap's length, 0 for no track
};

// The fake LMU publishes a sample at each step, this many seconds apart, and a new lap distance only once
// in this many steps.
constexpr double kScriptStepS = 0.01;
constexpr int kScriptDistanceSteps = 20;

// The scripts' length before the first one: a straight, while the reader connects.
constexpr double kScriptLeadS = 4;

// The laps after the corner scripts: each passes one time through each zone.
constexpr unsigned kScriptLaps = 3, kScriptZones = 3;

// The lift and the slowest point of each corner of the laps, seconds from the corner's start.
constexpr double kScriptLiftS = 1, kScriptSlowestS = 3.6;

// One pass of the laps through a zone. Both count from 1.
struct ScriptPass {
    unsigned lap, zone;
};

// The passes whose slowest speed is lower and higher than in lap 1. The others are as in lap 1.
constexpr ScriptPass kSlowerPass = {2, 2}, kFasterPass = {3, 2};

// The index of `pass` among the passes of the laps, from 0.
constexpr size_t ScriptPassIndex(ScriptPass pass) {
    return static_cast<size_t>(pass.lap - 1) * kScriptZones + (pass.zone - 1);
}

// The names that the fake LMU gives the car and the track: the corner reference's file has them.
constexpr const char* kScriptCar = "lmu_fake car";
constexpr const char* kScriptTrack = "lmu_fake";

size_t CornerScriptCount();
// Script i's name, as the coach test's table of expected lines has it ("spare grip on entry").
const char* CornerScriptName(size_t i);
// Seconds from the start of the scripts (after the lead) to script i's start.
double CornerScriptStart(size_t i);
// Seconds from the start of the run to the line at the start of lap 1.
double CornerScriptLapsStart();
// The car `t` seconds after the start of the run: the lead, then the scripts in order, then a straight,
// 1 s of it in the lap after the last.
ScriptSample CornerScriptsAt(double t);
