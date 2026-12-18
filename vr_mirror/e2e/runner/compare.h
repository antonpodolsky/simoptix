// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// Look-ahead against Instant: for a scenario that ran at both smoothings, its measures side by side,
// and for each measure that the look-ahead may not make worse, the worst value it may have. Knows
// nothing about running the tool, measuring or grading: it reads the results' values (Result::values),
// and the test grades.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "analysis.h"
#include "scenarios.h"

// One measure at every smoothing.
struct ComparedMeasure {
    std::string measure;                        // its name in the result lines (AddMeasure)
    std::optional<double> values[kSmoothings];  // by smoothing, where that run has the measure
    // Graded measures only: the worst value a smoothing other than Instant may have (Instant's value made
    // worse by the room for the run-to-run spread), and which of them it grades. A smoothing isn't graded
    // where its run has no value, or where its value of a second measure stays under that one's floor.
    double allowed = 0;
    bool lessIsBetter = true;
    bool isGraded[kSmoothings] = {};
};

struct Comparison {
    std::vector<ComparedMeasure> graded;  // the measures the look-ahead may not make worse
    std::vector<ComparedMeasure> shown;   // ...and those only shown side by side
};

// `results` are the scenario's runs by smoothing, and `instant` its Instant scenario.
Comparison CompareSmoothings(const Scenario& instant, const Result (&results)[kSmoothings]);
// Whether a graded measure's `value` at a smoothing other than Instant is within its allowed value.
bool WithinAllowed(const ComparedMeasure& m, double value);
// The comparison as a table: a line per measure, with its value at each smoothing, and the allowed value
// of each graded one.
std::vector<std::string> ComparisonLines(const Comparison& c);
