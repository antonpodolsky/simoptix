// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The expectations of the coach test: what the Coach Overlay must log and speak for the corner scripts
// (src\shared\telemetry\games\lmu\fake\corner_scripts.cpp), and the reference file that the reader must
// leave. The scripts' expected verdicts are in the table kExpected (coach_expect.cpp). Knows nothing about
// how the scripts were run.
#pragma once

#include <string>
#include <vector>

#include "coach_log.h"
#include "shared/telemetry/games/lmu/fake/corner_scripts.h"

// The table of the expected verdicts has a row for each corner script, in the scripts' order.
void ExpectRowForEachScript();

// The corners. The lifts that do not count as a corner have no line and take no number.
void ExpectOneLineForEachCorner(const CoachLog& log);
void ExpectVerdictOfEachCorner(const CoachLog& log);
// The scripts that are one corner, though the analysis could take them for two.
void ExpectLongCornersInOneLine(const CoachLog& log);

// The zone passes. `pass`: the one that it checks.
void ExpectEachZonePassedOnceALap(const CoachLog& log);
void ExpectOnlyFirstLapNotCompared(const CoachLog& log);
void ExpectSlowerPassWithLowerSpeed(const CoachLog& log, ScriptPass pass);
void ExpectFasterPassIsTheBest(const CoachLog& log, ScriptPass pass);
void ExpectOnlyPassNotLogged(const CoachLog& log, ScriptPass pass);
// The differences from the best pass that the line of `pass` has.
void ExpectAllDifferences(const CoachLog& log, ScriptPass pass);
void ExpectNoBrakeDifference(const CoachLog& log, ScriptPass pass);
void ExpectNoThrottleDifference(const CoachLog& log, ScriptPass pass);
void ExpectNoDifferences(const CoachLog& log, ScriptPass pass);
// Full throttle came where it came in the best pass, to a few metres.
void ExpectSameFullThrottle(const CoachLog& log, ScriptPass pass);
void ExpectIncident(const CoachLog& log, ScriptPass pass);

// The voice lines. ExpectOnlyPassSpoken: one, right after the line of `pass`, with the lower slowest speed as
// its cause. ExpectNoActionSpoken: no line has more after its cause.
void ExpectOnlyPassSpoken(const CoachLog& log, ScriptPass pass);
void ExpectNoActionSpoken(const CoachLog& log);
void ExpectNothingSpoken(const CoachLog& log);
// The speech program, from OBS's log. It speaks the voice line to its end.
void ExpectSpeechReady(const std::string& obsLog);
void ExpectVoiceLineSpokenToItsEnd(const std::string& obsLog);
void ExpectNoSpeechFailure(const std::string& obsLog);

// The reference file of the scripts' car and track. `hasBest`: whether each of its zones has a best pass.
void ExpectReferenceHasBestPasses(const std::vector<bool>& hasBest);
