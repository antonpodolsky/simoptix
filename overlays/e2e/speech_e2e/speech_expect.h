// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The expectations of the speech test: what the speech program must report for its lines and its sample.
// Knows nothing about how the program was run (speech_fixture.h).
#pragma once

#include <cstddef>

#include "speech_fixture.h"

// The program has one report for each line: that it was spoken to its end, or cut off.
void ExpectReportForEachLine(const SpeechRun& run);
// The mean time from a line to its first sound.
void ExpectQuickFirstSounds(const SpeechRun& run);

// The last line is spoken to its end, and each line before it is cut off.
void ExpectOnlyLastLineSpoken(const SpeechRun& run);
// The second line cuts off the first one.
void ExpectQuickCut(const SpeechRun& run);

void ExpectNoSample(const SpeechRun& run);
void ExpectSampleSpoken(const SpeechRun& run);
void ExpectSampleCutOff(const SpeechRun& run);

void ExpectQuickEnd(const SpeechRun& run);
void ExpectNoError(const SpeechRun& run);
