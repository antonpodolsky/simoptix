// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// Reads what auto sync did from OBS's log and from the scene collection that OBS saved (JSON). Knows
// nothing about the runs, or about what the values must be.
#pragma once

#include <string>

constexpr const char* kMeasuring = "[simoptix_vr_mirror] auto sync: measuring, ";
constexpr const char* kDone = "[simoptix_vr_mirror] auto sync done, ";

// What auto sync settled at, from its "auto sync done" line.
struct Settled {
    bool hasSound = false;
    double soundLag = 0;     // s: the ticks after their highlights
    double correctionS = 0;  // s: auto sync's correction of the game's sound
    std::string line;
};

// The `n`th "auto sync done" line in the log (0: the first).
Settled ReadSettled(const std::string& log, int n = 0);

// Reads the delay (ms) from the last "audio sync: ... now +N ms on top of their user sync offsets" line
// in `log`. Returns false if the log has no such line.
bool ReadDelay(const std::string& log, long long* delayMs);

// Returns the JSON object of the source named `name` from the scene collection's top-level "sources"
// array, as a string. It looks only in that array, because scene items in each scene's "items" array can
// have the same name. Returns "" if no source has that name.
std::string SavedSource(const std::string& json, const std::string& name);

// Reads the integer value of `key` from the JSON object `object`. Returns false if it has no such key.
bool ReadNumber(const std::string& object, const std::string& key, long long* value);
