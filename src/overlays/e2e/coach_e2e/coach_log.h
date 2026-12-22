// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The lines that the Coach Overlay writes to OBS's log with Debug on, read back into numbers: each closed
// corner, each zone pass and each voice line. Knows nothing about which values are right
// (coach_expect.h).
#pragma once

#include <string>
#include <vector>

// How all the lines start, and how each kind of line starts. A zone pass's line starts with kZonePassLine
// (src\shared\e2e\obs_names.h).
constexpr const char* kOverlayLine = "Coach Overlay: ";
constexpr const char* kCornerLine = "Coach Overlay: corner ";
constexpr const char* kSpokenLine = "Coach Overlay: voice: ";
constexpr const char* kSampleLine = "Coach Overlay: voice sample: ";

struct CoachCorner {
    unsigned number = 0;
    double time = 0;  // s
    std::string verdict;
    std::string line;
};

struct CoachPass {
    unsigned zone = 0;
    bool compared = false;  // with an earlier best pass
    bool best = false;
    bool incident = false;
    double lost = 0;  // s, negative for a faster pass
    // The differences that the line has.
    bool hasSides = false;  // the lost time on entry and on exit
    bool hasBrakeEarlier = false;
    bool hasSlowestLower = false;
    bool hasThrottleLater = false;
    double slowestLowerKmh = 0;  // how much lower the slowest speed was, negative for higher
    double throttleLaterM = 0;   // negative for earlier
    std::string line;
};

struct CoachVoiceLine {
    unsigned afterPass = 0;  // the number of zone passes in the log before it
    std::string line;
};

struct CoachLog {
    std::vector<CoachCorner> corners;
    std::vector<CoachPass> passes;
    std::vector<CoachVoiceLine> voiceLines;
};

CoachLog ReadCoachLog(const std::string& log);
