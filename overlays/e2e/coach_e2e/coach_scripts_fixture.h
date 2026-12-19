// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The run of the corner scripts through the corner analysis, without OBS or the fake LMU, in less than a
// second: the analysis gets each sample as the fake LMU publishes it and the telemetry reader converts it,
// and the log gets the lines that the Coach Overlay writes. For writing a script: the run in OBS is too slow
// for each try.
#pragma once

#include <gtest/gtest.h>

#include "coach_log.h"
#include "shared/telemetry/games/lmu/fake/corner_scripts.h"

class CoachScriptsTest : public testing::Test {
protected:
    CoachLog RunScripts() const;
    // OBS hides the overlay shortly before the end of `pass`, and shows it again shortly after.
    CoachLog RunScriptsHiddenAtEndOf(ScriptPass pass) const;
};
