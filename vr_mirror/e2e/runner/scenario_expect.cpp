// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "scenario_expect.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "compare.h"

namespace {

    // A graded measure's value at a smoothing other than Instant, no worse than Instant's by more than the
    // comparison allows (WithinAllowed). On a failure it shows Instant's value, how much worse the
    // comparison allows, and the allowed value.
    MATCHER_P(
        IsNoWorseThanInstant,
        compared,
        std::string(negation ? "is worse than" : "is no worse than") + " Instant's "
            + Formatted(*compared.values[0]) + " by more than "
            + Formatted(std::fabs(compared.allowed - *compared.values[0])) + ": "
            + (compared.lessIsBetter ? "at most " : "at least ") + Formatted(compared.allowed)
    ) {
        return WithinAllowed(compared, arg);
    }

    void ExpectWithinLimit(const std::string& name, const Measure& measure) {
        const double value = measure.value, limit = *measure.limit;

        if (measure.lessIsBetter) {
            EXPECT_LE(value, limit) << name;
        } else {
            EXPECT_GE(value, limit) << name;
        }
    }

}

void ExpectCompleted(const ScenarioRuns& runs) {
    for (int k = 0; k < kSmoothings; k++) {
        SCOPED_TRACE(SmoothingName(k));
        EXPECT_THAT(runs.results[k].errors, testing::IsEmpty());
    }
}

void ExpectWithinLimits(const ScenarioRuns& runs) {
    for (int k = 0; k < kSmoothings; k++) {
        const std::vector<Measure>& measures = runs.results[k].measures;

        for (size_t i = 0; i < measures.size(); i++) {
            if (measures[i].limit) {
                ExpectWithinLimit(MeasureName(k, measures, i), measures[i]);
            }
        }
    }
}

void ExpectLookaheadNoWorseThanInstant(const ScenarioRuns& runs) {
    const Comparison comparison = CompareSmoothings(runs.scenario, runs.results);
    printf("\nLook-ahead compared with Instant\n");

    for (const std::string& line : ComparisonLines(comparison)) {
        printf("%s\n", line.c_str());
    }

    fflush(stdout);

    for (const ComparedMeasure& compared : comparison.graded) {
        testing::Test::RecordProperty(
            "Look-ahead compared with Instant: " + compared.measure + ": allowed",
            Formatted(compared.allowed)
        );

        for (int k = 1; k < kSmoothings; k++) {
            if (!compared.isGraded[k]) {
                continue;
            }

            SCOPED_TRACE(std::string(SmoothingName(k)) + " compared with Instant: " + compared.measure);
            const double measured = *compared.values[k];
            EXPECT_THAT(measured, IsNoWorseThanInstant(compared));
        }
    }
}
