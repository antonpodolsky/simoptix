// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The run of the corner scripts through the corner analysis, without OBS or the fake LMU, in less than a
// second: the analysis gets each sample as the fake LMU publishes it and the telemetry reader converts it,
// and the log gets the lines that the Coach Overlay writes. For writing a script: the run in OBS is too slow
// for each try.
#pragma once

#include <gtest/gtest.h>

#include <string>

#include "coach_log.h"
#include "shared/telemetry/games/lmu/fake/corner_scripts.h"

struct CoachScriptsRun {
    CoachLog log;
    std::string error;  // why the run failed, or empty
};

class CoachScriptsTest : public testing::Test {
protected:
    CoachLog RunScripts() const;
    // OBS hides the overlay shortly before the end of `pass`, and shows it again shortly after.
    CoachScriptsRun RunScriptsHiddenAtEndOf(ScriptPass pass) const;
    // The car goes through the zone of `pass` with no lateral G, so no corner counts there. The corner before
    // it in the same lap has a verdict with an action.
    CoachScriptsRun RunScriptsWithoutCornerIn(ScriptPass pass) const;
    // The brakes go on before the zone of `pass` starts, and stay on up to its corner.
    CoachLog RunScriptsBrakingBefore(ScriptPass pass) const;
    // The throttle touches its end for a moment just after the slowest point of `pass`.
    CoachLog RunScriptsWithThrottleTouchIn(ScriptPass pass) const;
    // The throttle doesn't get to its end after the slowest point of `pass`.
    CoachLog RunScriptsWithoutFullThrottleIn(ScriptPass pass) const;
    // The car is slow at the start of lap 1, so the first zone's best pass is at its slowest there.
    CoachLog RunScriptsFromSlowStart() const;
    // The car stands still at the slowest point of `pass`, for longer than a corner can cost.
    CoachLog RunScriptsWithStopIn(ScriptPass pass) const;
};
