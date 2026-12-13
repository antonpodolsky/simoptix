// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// Corner scripts: made-up corners, one after another, for the fake LMU's --corners (lmu_fake.cpp) and the
// coach test (vr_mirror\e2e\coach_e2e), which checks what the Coach Overlay logs for each.
//
// Each script drives the car through one corner, or through a lift that isn't one, with the verdict that
// the corner analysis (shared\telemetry\analyses\corner_analysis.h) must find for it. The car's G is set as a
// share of its grip (the analysis's own limits at its speed) and a direction (0 degrees braking, 90
// cornering, 180 accelerating), so a script says where the car is at, under or over its limit. Every
// value goes in straight lines between a script's keys. The corners turn left and right in turn.
//
// Logic only: time in, car out. Knows nothing about LMU or OBS.
#pragma once

#include <cstddef>

#include "shared/telemetry/demo_lap.h"

// The car at one moment of the scripts: as the demo lap's (demo_lap.h), and whether its wheels are off the
// road.
struct ScriptSample {
    DemoSample car;
    bool offRoad;
};

// What the Coach Overlay must log for a script.
struct ScriptExpected {
    const char* name;  // what the script checks
    bool counts;       // it is a corner, which gets the next number
    // The log's verdict, without its share ("Spare grip under braking"), and the action ("" for none).
    const char* verdict;
    const char* action;
    float minTime;  // the corner's time, seconds, at least (0: any)
};

// The scripts' length before the first one: a straight, while the reader connects.
constexpr double kScriptLeadS = 4;

size_t CornerScriptCount();
const ScriptExpected& CornerScriptExpected(size_t i);
// Seconds from the start of the scripts (after the lead) to script i's start.
double CornerScriptStart(size_t i);
// The car `t` seconds after the start of the run: the lead, then the scripts in order, then a straight.
ScriptSample CornerScriptsAt(double t);
