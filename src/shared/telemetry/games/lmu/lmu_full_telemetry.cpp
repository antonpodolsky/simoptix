// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/telemetry/games/lmu/lmu_full_telemetry.h"

#include <windows.h>

#include <cstring>
#include <cwchar>
#include <iterator>
#include <string>

#include "shared/local_files.h"
#include "shared/log.h"
#include "shared/telemetry/games/lmu/lmu_full_telemetry_columns.h"

void LmuFullTelemetry::Want(bool on) {
    if (on == asked_) {
        return;
    }

    asked_ = on;

    if (on && !thread_.joinable()) {
        if (line_.size() != kLmuFullTelemetryLineMax) {
            line_.resize(kLmuFullTelemetryLineMax);  // once: rows are never allocated
        }

        const std::atomic<bool>* logGate = CurrentLogGate();  // the file thread logs as the reader does
        thread_ = std::thread([this, logGate] {
            const ScopedLogGate gate(logGate);

            // An exception escaping a thread would end OBS on the spot; log it and stop writing.
            try {
                Run();
            } catch (...) {
                CoreLogError("full telemetry: its thread stopped by an unexpected error");
            }
        });
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        wanted_ = on;
    }

    wake_.notify_one();
}

void LmuFullTelemetry::Stop() {
    asked_ = false;

    if (!thread_.joinable()) {
        return;
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
    }

    wake_.notify_one();
    thread_.join();

    std::lock_guard<std::mutex> lock(mutex_);
    stop_ = false;
    wanted_ = false;
}

void LmuFullTelemetry::Run() {
    bool open = false;
    bool failed = false;  // the file couldn't be written: not tried again until it isn't wanted
    std::unique_lock<std::mutex> lock(mutex_);

    for (;;) {
        wake_.wait(lock, [&] { return stop_ || wanted_ != (open || failed); });

        if (stop_) {
            break;
        }

        const bool want = wanted_;
        lock.unlock();

        if (want) {
            open = OpenFile();
            failed = !open;
        } else {
            CloseFile();
            open = failed = false;
        }

        lock.lock();
    }

    lock.unlock();
    CloseFile();
}

bool LmuFullTelemetry::OpenFile() {
    if (header_.size() != kLmuFullTelemetryLineMax) {
        header_.resize(kLmuFullTelemetryLineMax);  // once
    }

    wchar_t stem[MAX_PATH], path[MAX_PATH];

    if (!NewLocalFilePath(LocalFileKind::kFullTelemetry, stem, MAX_PATH)
        || swprintf(path, std::size(path), L"%s_lmu.csv", stem) < 0) {
        CoreLogError("full telemetry: no folder for its file");
        return false;
    }

    // TraceWriter::Open writes the header as a C string.
    const size_t headerLength = LmuFullTelemetryHeader(header_.data(), header_.size() - 1);
    header_[headerLength] = 0;

    // Before the file opens: the reader's first row for it is compared with no earlier row (Add).
    files_++;

    if (headerLength == 0 || !file_.Open(path, header_.data())) {
        CoreLogError("could not write the full telemetry");
        return false;
    }

    const int deleted = PruneLocalFiles(LocalFileKind::kFullTelemetry, 0);
    char utf8[MAX_PATH * 3];
    WideCharToMultiByte(CP_UTF8, 0, path, -1, utf8, sizeof(utf8), nullptr, nullptr);
    CoreLog("full telemetry: %s; %d older file(s) deleted", utf8, deleted);

    const std::string missing = LmuFullTelemetryMissing();

    if (!missing.empty()) {
        CoreLog("full telemetry: LMU has fields that it doesn't write (%s)", missing.c_str());
    }

    return true;
}

void LmuFullTelemetry::CloseFile() {
    if (!file_.IsOpen()) {
        return;
    }

    const uint64_t rows = file_.Close();

    // Always logged, as the file's start was: the file closes when the last source with Debug on goes away,
    // and the reader's flag is off by then.
    const ScopedLogGate always(nullptr);
    CoreLog("full telemetry closed: %llu rows", static_cast<unsigned long long>(rows));
}

void LmuFullTelemetry::Add(double t, const TelemInfoV01& telemetry, const VehicleScoringInfoV01* scoring) {
    if (!file_.IsOpen()) {
        return;
    }

    // A new file since the last row.
    const uint32_t files = files_.load();

    if (files != rowsFile_) {
        rowsFile_ = files;
        lastElapsed_ = -1;
        lastHadScoring_ = false;
    }

    const bool newStep = telemetry.mElapsedTime != lastElapsed_;
    const bool newScoring = (scoring != nullptr) != lastHadScoring_
                            || (scoring && memcmp(scoring, &lastScoring_, sizeof(lastScoring_)) != 0);

    if (!newStep && !newScoring) {
        return;
    }

    lastElapsed_ = telemetry.mElapsedTime;
    lastHadScoring_ = scoring != nullptr;

    if (scoring) {
        lastScoring_ = *scoring;
    }

    const size_t length = LmuFullTelemetryRow(t, telemetry, scoring, line_.data(), line_.size());

    if (length == 0) {
        return;  // never: the line has room for the longest row
    }

    file_.Write(line_.data(), length);
}
