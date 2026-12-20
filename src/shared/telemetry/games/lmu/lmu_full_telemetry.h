// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// LmuFullTelemetry: LMU's full telemetry file, full_telemetry_<time>_lmu.csv in
// %LOCALAPPDATA%\simoptix\traces. LocalFiles (src\shared\local_files.h) names it and keeps the newest. The
// file has the column header (lmu_full_telemetry_columns.h), then one row for each update of LMU's that has a
// new telemetry step for the player's car (mElapsedTime) or a change in its scoring. A row is formatted on
// the reader's thread into a buffer made once, and written to disk on the file's own thread (TraceWriter).
// The file thread also makes the file, deletes the oldest and closes the file, so the reader never waits on
// the disk while it is connected. Knows nothing about when the file is wanted (the adapter,
// lmu_telemetry.cpp, decides).
//
// The reader's thread calls every function (game_adapter.h).
#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>  // before LMU's headers, which use uint8_t without including it
#include <mutex>
#include <thread>
#include <vector>

#include "InternalsPlugin.hpp"  // in LMU's Support\SharedMemoryInterface, which src\shared\telemetry\CMakeLists.txt finds
#include "shared/trace_writer.h"

class LmuFullTelemetry {
public:
    ~LmuFullTelemetry() { Stop(); }

    // Whether a user wants the file now: called before each read while connected. The file thread
    // (started at the first `on`) starts a new file, or writes the rest of the rows and closes the file.
    // Never waits for it. A file that can't be written isn't tried again until `on` is false.
    void Want(bool on);
    // As LMU disconnects: closes the file, if one is open, and stops the file thread. Waits for both. Safe
    // to call two times.
    void Stop();
    bool IsOpen() const { return file_.IsOpen(); }

    // The player's car as read at `t` (performance-counter seconds). `scoring` is null when the player
    // isn't in LMU's scoring. Writes a row if the file is open and the telemetry step or the scoring is
    // new since the last row.
    void Add(double t, const TelemInfoV01& telemetry, const VehicleScoringInfoV01* scoring);

private:
    // The file thread: starts and ends the file as Want asks, until Stop.
    void Run();
    // File thread: opens a new file with the column header, deletes the oldest files beyond those kept,
    // and logs the file's path. False if the file can't be written (logged as a failure).
    bool OpenFile();
    // File thread: writes the rest of the rows, closes the file, and logs how many rows it has.
    void CloseFile();

    TraceWriter file_;
    std::thread thread_;
    std::mutex mutex_;  // guards wanted_ and stop_
    std::condition_variable wake_;
    bool wanted_ = false;
    bool stop_ = false;
    bool asked_ = false;              // reader: the value Want passed on last
    std::atomic<uint32_t> files_{0};  // the files the file thread opened: set before each opens
    std::vector<char> header_;        // file thread: the column header, made once
    std::vector<char> line_;          // reader: the row being formatted, made once
    uint32_t rowsFile_ = 0;           // reader: files_ at the last row
    double lastElapsed_ = -1;         // reader: the last row's telemetry step (LMU's session seconds)
    bool lastHadScoring_ = false;
    VehicleScoringInfoV01 lastScoring_ = {};  // reader: the last row's scoring, if it had one
};
