// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/telemetry/games/lmu/lmu_full_telemetry.h"

#include <windows.h>

#include <cstring>
#include <cwchar>
#include <string>

#include "shared/local_files.h"
#include "shared/log.h"
#include "shared/telemetry/games/lmu/lmu_full_telemetry_columns.h"

bool LmuFullTelemetry::Start() {
    if (line_.size() != kLmuFullTelemetryLineMax) {
        line_.resize(kLmuFullTelemetryLineMax);  // once: rows are never allocated
    }

    wchar_t stem[MAX_PATH], path[MAX_PATH];

    if (!NewLocalFilePath(LocalFileKind::kFullTelemetry, stem, MAX_PATH)
        || swprintf(path, MAX_PATH, L"%s_lmu.csv", stem) < 0) {
        CoreLogError("full telemetry: no folder for its file");
        return false;
    }

    // TraceWriter::Open writes the header as a C string.
    const size_t headerLength = LmuFullTelemetryHeader(line_.data(), line_.size() - 1);
    line_[headerLength] = 0;

    if (headerLength == 0 || !file_.Open(path, line_.data())) {
        CoreLogError("could not write the full telemetry");
        return false;
    }

    lastElapsed_ = -1;
    lastHadScoring_ = false;
    rows_ = 0;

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

void LmuFullTelemetry::Stop() {
    if (!file_.IsOpen()) {
        return;
    }

    file_.Close();
    CoreLog("full telemetry closed: %llu rows", static_cast<unsigned long long>(rows_));
}

void LmuFullTelemetry::Add(double t, const TelemInfoV01& telemetry, const VehicleScoringInfoV01* scoring) {
    const bool newStep = telemetry.mElapsedTime != lastElapsed_;
    const bool newScoring = (scoring != nullptr) != lastHadScoring_
                            || (scoring && memcmp(scoring, &lastScoring_, sizeof(lastScoring_)) != 0);

    if (!file_.IsOpen() || (!newStep && !newScoring)) {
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
    rows_++;
}
