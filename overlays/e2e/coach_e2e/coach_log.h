// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The lines that the Coach Overlay writes to OBS's log with Debug on, read back into numbers: each closed
// corner, each zone pass and each voice line. Knows nothing about which values are right
// (coach_expect.h).
#pragma once

#include <string>
#include <vector>

// How each kind of line starts.
constexpr const char* kCornerLine = "Coach Overlay: corner ";
constexpr const char* kPassLine = "Coach Overlay: zone ";
constexpr const char* kSpokenLine = "Coach Overlay: voice: ";
// The speaker has connected to Windows' text-to-speech. Not a voice line, though it starts like one.
constexpr const char* kSpeakerReady = "Coach Overlay: voice: ready";

// The corner scripts' laps (corner_scripts.cpp): each lap passes once through each zone.
constexpr unsigned kZones = 3, kLaps = 3;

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
    double lost = 0;        // s, negative for a faster pass
    double slowerApex = 0;  // km/h that the slowest speed was lower, negative for higher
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
