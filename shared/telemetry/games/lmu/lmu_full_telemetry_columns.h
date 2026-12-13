// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// LMU's full telemetry as the columns of a CSV file: every field that LMU's shared memory gives for the
// player's car, in the order of LMU's own structs. First `t`, when the reader read it, then the car's
// telemetry (TelemInfoV01 with its four wheels, as `telemetry.<field>`) and its entry in the scoring
// (VehicleScoringInfoV01, as `scoring.<field>`). A vector is three columns (`.x`, `.y`, `.z`), an array
// of numbers one column per element (`[i]`), and a text one quoted column. Numbers are written exactly, in
// their shortest form, and a bool as 0 or 1. The bytes that LMU keeps free for later (mExpansion,
// mUnused) aren't columns.
//
// Logic only: it formats text and writes no file (lmu_full_telemetry.h does). Needs LMU's headers.
#pragma once

#include <cstddef>
#include <string>

struct TelemInfoV01;
struct VehicleScoringInfoV01;

// Room for the column header or for any row.
constexpr size_t kLmuFullTelemetryLineMax = 32768;

// The column header, with its newline, into `out` (room for `size` characters). Returns its length, 0 if
// it didn't fit.
size_t LmuFullTelemetryHeader(char* out, size_t size);

// One row, with its newline, into `out`: the player's car read at `t` (performance-counter seconds).
// `scoring` is null when the player isn't in LMU's scoring: its columns are then empty. Returns the row's
// length, 0 if it didn't fit.
size_t LmuFullTelemetryRow(
    double t,
    const TelemInfoV01& telemetry,
    const VehicleScoringInfoV01* scoring,
    char* out,
    size_t size
);

// The bytes of LMU's structs that no column covers, such as "TelemInfoV01: 8 byte(s) at 1024", or empty if
// every byte is covered. A field that a newer LMU adds shows here.
std::string LmuFullTelemetryMissing();
