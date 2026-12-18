// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The measures of one run of a scenario: loads what the run left in its folder (the fake's log and the
// tool's frame trace), matches them with the captures of the tool's window, and adds each measure that
// the scenario has to the result, with its limit (AddMeasure). Knows nothing about starting the tool or
// the fake game, nor about grading.
#pragma once

#include <vector>

#include "analysis.h"
#include "capture.h"
#include "common.h"
#include "fake_log.h"
#include "scenarios.h"

// What a run left to measure: the fake's log, the tool's trace, the captures and the view tracks matched
// from them.
struct Measured {
    bool openxr = false;
    FakeLog log;
    ToolTrace tools;
    std::vector<ViewSample> caps;
    Matched m;
    Series intended, eye;
};

// Loads the run's log and trace from `dir`, and matches them with the captures in `d->caps`. False, with
// the reason in the result, when one is missing or there are too few frames.
bool LoadRun(const Scenario& sc, const fs::path& dir, Measured* d, Result& r);
// Adds every measure of the run. `outputAspect` is the tool window's width / height.
void MeasureRun(const Scenario& sc, const Measured& d, double outputAspect, Result& r);
