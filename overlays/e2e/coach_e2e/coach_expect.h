// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The expectations of the coach test: what the Coach Overlay must log and speak for the corner scripts
// (shared\telemetry\games\lmu\fake\corner_scripts.cpp), and the reference file that the reader must leave.
// The scripts' expected verdicts are in the table kExpected (coach_expect.cpp). Knows nothing about how the
// scripts were run.
#pragma once

#include <filesystem>
#include <string>

#include "coach_log.h"

// The table of the expected verdicts has a row for each corner script, in the scripts' order.
void ExpectRowForEachScript();

// The corners. The lifts that do not count as a corner have no line and take no number.
void ExpectOneLineForEachCorner(const CoachLog& log);
void ExpectVerdictOfEachCorner(const CoachLog& log);
// The scripts that are one corner, though the analysis could take them for two.
void ExpectLongCornersInOneLine(const CoachLog& log);

// The zone passes. `lap` and `zone` count from 1.
void ExpectEachZonePassedOnceALap(const CoachLog& log);
void ExpectOnlyFirstLapNotCompared(const CoachLog& log);
void ExpectSlowerPassWithLowerSpeed(const CoachLog& log, unsigned lap, unsigned zone);
void ExpectFasterPassIsTheBest(const CoachLog& log, unsigned lap, unsigned zone);

// The voice lines: one, right after the pass of `zone` in `lap`, with the lower slowest speed as its cause.
void ExpectOnlyPassSpoken(const CoachLog& log, unsigned lap, unsigned zone);
// The speaker, from OBS's log.
void ExpectSpeakerConnected(const std::string& obsLog);
void ExpectNoSpeechFailure(const std::string& obsLog);

// The reference file of the scripts' car and track in the test %LOCALAPPDATA%.
void ExpectReferenceHasBestPasses(const std::filesystem::path& appData);
