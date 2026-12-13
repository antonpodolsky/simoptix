// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// LmuFullTelemetry: LMU's full telemetry file, full_telemetry_<time>_lmu.csv in
// %LOCALAPPDATA%\simoptix\traces. LocalFiles (shared\local_files.h) names it and keeps the newest. The file
// has the column header (lmu_full_telemetry_columns.h), then one row for each update of LMU's that has a new
// telemetry step for the player's car (mElapsedTime) or a change in its scoring. A row is formatted on the
// reader's thread into a buffer made once, and written to disk on the file's own thread (TraceWriter), so the
// reader never waits on the disk. Knows nothing about when it is wanted (the adapter, lmu_telemetry.cpp,
// decides).
//
// Reader thread only (game_adapter.h).
#pragma once

#include <cstdint>  // before LMU's headers, which use uint8_t without including it
#include <vector>

#include "InternalsPlugin.hpp"  // from LMU's Support\SharedMemoryInterface (see sources.bat)
#include "shared/trace_writer.h"

class LmuFullTelemetry {
public:
    // Opens a new file with the column header, deletes the oldest files beyond those kept, and logs the
    // file's path. False if the file can't be written (logged as a failure).
    bool Start();
    // Writes the rest of the rows and closes the file, and logs how many rows it has. Safe to call when
    // not open.
    void Stop();
    bool IsOpen() const { return file_.IsOpen(); }

    // The player's car as read at `t` (performance-counter seconds). `scoring` is null when the player
    // isn't in LMU's scoring. Writes a row if the telemetry step or the scoring is new since the last row.
    void Add(double t, const TelemInfoV01& telemetry, const VehicleScoringInfoV01* scoring);

private:
    TraceWriter file_;
    std::vector<char> line_;   // the header or the row being formatted: made once
    double lastElapsed_ = -1;  // the last row's telemetry step (LMU's session seconds)
    bool lastHadScoring_ = false;
    VehicleScoringInfoV01 lastScoring_ = {};  // the last row's scoring, if it had one
    uint64_t rows_ = 0;
};
