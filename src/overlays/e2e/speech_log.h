// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// What the Coach Overlay logs about the speech program, for the tests of the Overlays plugin. Each text is
// the start of a line. Knows nothing about which lines must be in the log.
#pragma once

constexpr const char* kSpeechReady = "Coach Overlay: speech: ready";
constexpr const char* kSpeechSpoken = "Coach Overlay: speech: spoken (";
constexpr const char* kSpeechSample = "Coach Overlay: speech: sample ";
constexpr const char* kSpeechSampleSpoken = "Coach Overlay: speech: sample spoken (";
constexpr const char* kSpeechSampleCutOff = "Coach Overlay: speech: sample cut off";
constexpr const char* kSpeechFailed = "Coach Overlay: speech failed: ";
