// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// What a run of the local files test starts with and leaves: its folders, OBS's log, and the names and
// numbers that the fixtures (local_files_fixture.h) and the expectations (local_files_expect.h) share.
// Knows nothing about running OBS or checking files.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// The source ids, as OBS knows them.
constexpr const char* kPimaxMirror = "simoptix_pimax_mirror";
constexpr const char* kOpenXrMirror = "simoptix_openxr_mirror";
constexpr const char* kGMeterOverlay = "simoptix_gmeter_overlay";
constexpr const char* kPerformanceOverlay = "simoptix_performance_overlay";
constexpr const char* kCoachOverlay = "simoptix_coach_overlay";

// The tag of each plugin's lines in OBS's log. The telemetry's lines carry the tag of the plugin that runs
// its reader.
constexpr const char* kVrMirror = "[simoptix_vr_mirror]";
constexpr const char* kOverlays = "[simoptix_overlays]";

// VR Mirror's frame sources, as the plugin logs them.
constexpr const char* kPimaxSession = "Pimax session";
constexpr const char* kOpenXrLayer = "OpenXR layer";

// OBS's log, as a trace starts, as a full telemetry file starts, as the reader finds LMU, and as the car
// leaves a zone.
constexpr const char* kTraceLogged = "frame trace: ";
constexpr const char* kFullTelemetryLogged = "full telemetry: ";
constexpr const char* kLmuConnected = "telemetry: connected to Le Mans Ultimate";
constexpr const char* kZonePassLogged = "Coach Overlay: zone ";

constexpr int kKept = 10;  // files of each kind, as shared\local_files.cpp keeps

// The kinds of files, as the start of their names.
constexpr const wchar_t* kTraceName = L"trace";
constexpr const wchar_t* kFullTelemetryName = L"full_telemetry";
constexpr const wchar_t* kLayerLogName = L"openxr_frame_source";

constexpr const wchar_t* kFullTelemetryEnding = L"_lmu.csv";

// The lines that each burst thread of the fake OpenXR game logs (`log_burst`). Four threads log 48
// lines in all, which fits in the layer log's buffer of 64 lines.
constexpr int kBurstLines = 12;

// Files beside the seeded ones, with names of other forms, which the plugins and the layer must not delete.
// The layer wrote its three under fixed names before.
inline const std::vector<const wchar_t*> kOtherTraceFiles = {L"trace_notes.txt", L"mine.csv"};
inline const std::vector<const wchar_t*> kOtherCrashDumps = {L"obs_crash.dmp"};

inline const std::vector<const wchar_t*> kOtherFullTelemetryFiles = {
    L"full_telemetry_notes.txt",
    L"full_telemetry.csv",
};

inline const std::vector<const wchar_t*> kOtherLayerLogs = {
    L"openxr_frame_source.log",
    L"openxr_frame_source.prev.log",
    L"openxr_frame_source_loads.log",
};

inline const std::vector<const wchar_t*> kOtherReferenceFiles = {
    L"corner_reference_other car at other track.bin",
    L"corner_reference_notes.txt",
};

// The frame source's own file of older trace `i`: _pimax for the even ones, _openxr for the odd ones.
inline const wchar_t* SourceEnding(int i) {
    return i % 2 == 0 ? L"_pimax.csv" : L"_openxr.csv";
}

// A test's folder, the folders in it, and what its run left.
struct RunFiles {
    fs::path dir;
    fs::path appData;  // the test %LOCALAPPDATA%
    fs::path simoptix;
    fs::path traces;
    fs::path references;
    fs::path recordings;
    std::string obsLog;
    std::string error;  // why the run failed, or empty
};
