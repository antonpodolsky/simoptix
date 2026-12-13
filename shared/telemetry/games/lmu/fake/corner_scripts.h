// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// Corner scripts: made-up corners, one after another, for the fake LMU's --corners (lmu_fake.cpp) and the
// coach test (overlays\e2e\coach_e2e), which checks what the Coach Overlay logs for each.
//
// Each script drives the car through one corner, or through a lift that isn't one. The verdict that the
// corner analysis (shared\telemetry\analyses\corner_analysis.h) must find for each is in the coach test's
// table (kExpected in overlays\e2e\coach_e2e\coach_e2e.cpp), under the script's name. The car's G is set as a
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

// The scripts' length before the first one: a straight, while the reader connects.
constexpr double kScriptLeadS = 4;

size_t CornerScriptCount();
// Script i's name, as the coach test's table of expected lines has it ("spare grip on entry").
const char* CornerScriptName(size_t i);
// Seconds from the start of the scripts (after the lead) to script i's start.
double CornerScriptStart(size_t i);
// The car `t` seconds after the start of the run: the lead, then the scripts in order, then a straight.
ScriptSample CornerScriptsAt(double t);
