// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// TraceWriter: a diagnostic trace file written on its own thread, so the threads producing rows
// (PimaxSource's poll thread, OBS's graphics thread, the telemetry reader) never wait on the disk. A row is
// formatted on the caller's stack and copied into a preallocated buffer under a briefly held lock; the writer
// thread empties the buffer to the file every 200 ms. If the disk falls that far behind and the
// buffer fills up, rows are dropped (and counted in the log on Close) rather than waited for. Open and Close
// do wait on the disk (Close for the rest of the rows), so a thread that must not wait has them done on
// another (LmuFullTelemetry). Knows nothing about what the rows mean.
//
// Open and Close: one thread at a time. Rows: any thread, also while Open or Close runs.
#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>

class TraceWriter {
public:
    ~TraceWriter() { Close(); }

    // Creates the file and writes `header` first. Closes a trace already open. False if the file can't be
    // made, also if it exists: a trace never replaces a file.
    bool Open(const wchar_t* path, const char* header);
    // Writes what is buffered, closes the file, and returns how many rows it got (not those dropped). Safe
    // to call when not open: returns 0.
    uint64_t Close();
    bool IsOpen() const { return open_.load(); }

    // One row, printf-style, up to 511 characters (include the newline). Any thread; never waits
    // on the disk. Does nothing while closed.
    void Printf(const char* fmt, ...);
    // One row already formatted, of `length` characters (include the newline): for rows longer than
    // Printf's. Any thread; never waits on the disk. Does nothing while closed.
    void Write(const char* row, size_t length);

private:
    void Run();

    // ~1 min of the busiest frame trace, ~16 s of LMU's full telemetry at its longest rows
    static constexpr size_t kBuffer = 4 << 20;
    std::mutex mutex_;  // guards fill_, used_, rows_, dropped_, stop_
    std::condition_variable wake_;
    std::vector<char> fill_;  // rows waiting for the writer thread
    size_t used_ = 0;
    uint64_t rows_ = 0;
    uint64_t dropped_ = 0;
    bool stop_ = false;
    std::vector<char> write_;  // writer thread: the buffer being written
    FILE* file_ = nullptr;     // writer thread while open; Open/Close otherwise
    std::thread thread_;
    std::atomic<bool> open_{false};
};
