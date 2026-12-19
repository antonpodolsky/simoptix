// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The expectations of the e2e tests: each one checks one thing in a scenario's two runs. Knows nothing about
// running the mirror app or measuring.
#pragma once

#include "scenario_fixture.h"

// Each run started, and left enough frames to measure.
void ExpectCompleted(const ScenarioRuns& runs);

// Each measure that has a limit (Limits) is within it, in both runs.
void ExpectWithinLimits(const ScenarioRuns& runs);

// No measure that Look-ahead may not make worse is worse than Instant's by more than the spread of repeated
// runs (compare.h).
void ExpectLookaheadNoWorseThanInstant(const ScenarioRuns& runs);
