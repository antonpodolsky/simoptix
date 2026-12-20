// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "compare.h"

namespace {

    // A measure the look-ahead may not make worse. A variant fails it when it is worse than Instant by
    // more than rel * Instant + abs: room for the run-to-run spread of the same build, measured over
    // repeated runs (src\vr_mirror\e2e\README.md, "Smoothing compared with Instant").
    struct Rule {
        const char* measure;  // its name in the result lines (AddMeasure)
        double rel, abs;
        bool lessIsBetter;
        bool view;  // a view or smoothing measure (Scenario::compareView)
        // Never a fail while this measure of the variant stays at or under `floor` (a ratio of jitter no
        // one can see: Instant's dead zone holds a slow view perfectly still, so it reads 0 where the
        // look-ahead leaves a few thousandths of a degree).
        const char* floorMeasure;
        double floor;
    };

    // head_still's limit: jitter under a tenth of a pixel. A view jitter (deg rms) may be that much
    // above Instant's: where Instant's dead zone holds a slow view still, the look-ahead follows the
    // slow move, and a recording shows its judder (replay_false_retiming_short_hiccup: 0.021 against
    // 0.016 deg).
    constexpr double kInvisibleJitterDeg = 0.005;

    const Rule kGraded[] = {
        {"game frames the tool missed", 0, 0.5, true, false, nullptr, 0},
        {"first game frames missed", 0, 0, true, false, nullptr, 0},
        {"smoothed view jitter", 0, kInvisibleJitterDeg, true, true, nullptr, 0},  // deg rms
        {"jitter ratio smoothed/head", 0, 0.005, true, true, "smoothed view jitter", kInvisibleJitterDeg},
        {"stalls mid-turn", 0, 0, true, true, nullptr, 0},
        // queued_late_frames reads 6.9-9.5% at Instant alone
        {"frames from the wrong pose", 0.4, 0.3, true, false, nullptr, 0},
        // what a 60 fps recording shows: dropped frames held over, present timing, the 90-to-60 judder
        {"recorded view jitter", 0.1, kInvisibleJitterDeg, true, true, nullptr, 0},
        // black_borders tilts 1.1 deg by design: Look-ahead read 1.12-1.17 deg on every build, and Instant
        // 1.12-1.20 deg, up to 0.059 deg apart (e2e_results.md, run 18)
        {"max horizon tilt", 0.02, 0.05, true, true, nullptr, 0},
        {"frames with black borders", 0, 0, true, true, nullptr, 0},
    };

    // Shown side by side, not graded: they differ by design (the delay) or are informational. The tool's
    // frame rate follows the game's, which varies between runs (a fake game stalling for 144 ms took
    // one run to 87.2 fps): the frames the tool missed say whether it kept up.
    const char* const kShown[] = {
        "tool frames/s",
        "game frames/s",
        "arrival to present",
        "  its spread",
        "longest tool frame gap",
        "60 fps OBS repeats (moving)",
        "max lag behind head",
        "image/pose mismatch",
        "view jitter (on screen)",
        "jitter ratio view/head",
        "pose error",
        "edge limit acted",
        "runtime calls/s while no game ran",
    };

    // The table's columns: the measure, then its value at each smoothing.
    std::string Row(const ComparedMeasure& m) {
        char line[256];
        int n = snprintf(line, sizeof(line), "  %-34s", m.measure.c_str());

        for (const std::optional<double>& value : m.values) {
            if (value) {
                n += snprintf(line + n, sizeof(line) - n, " %10.3f", *value);
            } else {
                n += snprintf(line + n, sizeof(line) - n, " %10s", "-");
            }
        }

        return line;
    }

    ComparedMeasure Values(const char* measure, const Result (&results)[kSmoothings]) {
        ComparedMeasure m;
        m.measure = measure;

        for (int k = 0; k < kSmoothings; k++) {
            const auto value = results[k].values.find(measure);

            if (value != results[k].values.end()) {
                m.values[k] = value->second;
            }
        }

        return m;
    }

    // Whether `run` keeps the rule's floor measure at or under its floor, where the rule grades nothing.
    bool UnderFloor(const Rule& rule, const Result& run) {
        if (!rule.floorMeasure) {
            return false;
        }

        const auto floor = run.values.find(rule.floorMeasure);

        return floor != run.values.end() && floor->second <= rule.floor;
    }

}

Comparison CompareSmoothings(const Scenario& instant, const Result (&results)[kSmoothings]) {
    Comparison c;

    for (const Rule& rule : kGraded) {
        if (rule.view && !instant.compareView) {
            continue;
        }

        ComparedMeasure m = Values(rule.measure, results);

        if (!m.values[0]) {
            continue;
        }

        const double instantValue = *m.values[0];

        m.allowed = rule.lessIsBetter ? instantValue * (1 + rule.rel) + rule.abs
                                      : instantValue * (1 - rule.rel) - rule.abs;

        m.lessIsBetter = rule.lessIsBetter;

        for (int k = 1; k < kSmoothings; k++) {
            m.isGraded[k] = m.values[k] && !UnderFloor(rule, results[k]);
        }

        c.graded.push_back(m);
    }

    for (const char* measure : kShown) {
        if (results[0].values.count(measure)) {
            c.shown.push_back(Values(measure, results));
        }
    }

    return c;
}

bool WithinAllowed(const ComparedMeasure& m, double value) {
    return m.lessIsBetter ? !(value > m.allowed) : !(value < m.allowed);
}

std::vector<std::string> ComparisonLines(const Comparison& c) {
    std::vector<std::string> lines;
    char head[256];
    int n = snprintf(head, sizeof(head), "  %-34s", "");

    for (int k = 0; k < kSmoothings; k++) {
        n += snprintf(head + n, sizeof(head) - n, " %10s", SmoothingName(k));
    }

    lines.push_back(head);

    for (const ComparedMeasure& m : c.graded) {
        char allowed[64];
        snprintf(allowed, sizeof(allowed), "  (allowed %s %.3f)", m.lessIsBetter ? "<=" : ">=", m.allowed);
        lines.push_back(Row(m) + allowed);
    }

    for (const ComparedMeasure& m : c.shown) {
        lines.push_back(Row(m));
    }

    return lines;
}
