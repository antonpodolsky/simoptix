// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The Coach Overlay's voice: the line that it speaks when the car leaves a zone, with a voice selected. The
// line says the time that the pass lost against the zone's best pass, in tenths, and where, if that is known:
// on entry (up to the best pass's slowest point) or on exit. Then the main reason on that side, if one is
// known and large enough: the brakes on earlier, the slowest speed lower or full throttle later. Then the
// action of the corner that the pass went with: "Three tenths on entry. Braked eight metres early. Brake
// harder and shorter."
// The numbers are in words, because the speech program's lexicons have no digits. Each word of a line must be
// in them, or the program leaves it out (the voice words test checks each one).
// A pass with no best pass to compare with, a pass that loses less than half a tenth, a faster pass and a
// pass with an incident get no line.
//
// Plain logic: it knows nothing of OBS, the speech or the clock.
#pragma once

#include <cstddef>

#include "shared/telemetry/telemetry_data.h"

// The longest line, with its end, fits in this many characters.
inline constexpr size_t kVoiceLineSize = 256;

// The line for `pass`, the zone pass that has just ended. `corner`: the corner data with the corner that the
// pass went with, if that corner had ended when the pass ended, or null. False, with no line, when the pass
// gets none.
bool VoiceLine(const ZonePass& pass, const CornerData* corner, char* out, size_t size);

// The line that a voice speaks when the user selects it, so that they hear how it sounds: the line of a
// made-up zone pass.
void SampleVoiceLine(char* out, size_t size);
