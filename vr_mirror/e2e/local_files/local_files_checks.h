// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The checks of the local files test (local_files_e2e.cpp): what a case's run must have left in its
// %LOCALAPPDATA%, beside its recording and in OBS's log, as GoogleTest assertions. Knows nothing about
// starting OBS or the fake games.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

constexpr int kKept = 10;                              // of each kind, as shared\local_files.cpp keeps
constexpr const char* kTraceLogged = "frame trace: ";  // OBS's log, as a trace starts

// The lines that each burst thread of the fake OpenXR game logs (`log_burst`). Four threads log 48
// lines in all, which fits in the layer log's buffer of 64 lines.
constexpr int kBurstLines = 12;

// A case's folder, and the folders in it.
struct Case {
    fs::path dir;
    fs::path appData;  // the test %LOCALAPPDATA%
    fs::path simoptix;
    fs::path traces;
};

// The frame source's own file of older trace `i`: _pimax for the even ones, _openxr for the odd ones.
const wchar_t* SourceEnding(int i);

// The trace each "frame trace: <stem>_ticks.csv" line of OBS's log mentions, as a file name stem.
std::vector<std::wstring> TracesLogged(const std::string& log);

void CheckOthersStay(const fs::path& dir, const std::vector<const wchar_t*>& names);

bool HasLine(const std::vector<std::string>& lines, const char* text);

// Checks that VR Mirror logged what the source runs with (`name` is its frame source's name): the
// settings as the scene has them (Instant smoothing), and, if `withEye`, the game's eye once the game's
// frames arrived.
void CheckSetupLogged(const std::string& log, const std::string& name, bool withEye);

// Checks that a run of more than 10 s with Debug on wrote the 10 s stats into the trace, as `#stats,`
// lines, and not into OBS's log.
void CheckStatsInTrace(const Case& c, const std::string& log);

// Checks that, with Debug off, OBS's log has the plugin's version line and no other line with the
// plugin's `tag`, such as "[simoptix_vr_mirror] ". The plugins write every other line only with Debug
// on, except failures, and this run has none. The telemetry's lines carry the tag of the plugin that
// runs its reader.
void CheckOnlyVersionLogged(const std::string& log, const std::string& tag, const std::string& plugin);

// Checks that, with a G-meter shown with Debug on, OBS's log has the G-meter's lines and the telemetry
// reader's lines from its first pass, in which the reader waits for a game because none runs.
void CheckMeterLogged(const std::string& log);

// Checks that `dir` has the recording and the notes file beside it, and that the notes file has the
// version and the source's settings, eye and frame trace (`name` is its frame source's name).
void CheckRecordingNotes(const fs::path& dir, const std::string& name);

// The new trace: the one stem left that wasn't seeded, with rows in its _ticks file and in its frame
// source's own file (`sourceEnding`: "_pimax.csv" or "_openxr.csv").
void CheckNewTrace(const Case& c, const std::string& log, const wchar_t* sourceEnding);

// After a run that made one trace, from `seeded` older ones: the newest 10 are left.
void CheckTracesKept(const Case& c, int seeded);

// Returns the lines of the newest layer log that the test didn't create beforehand.
std::vector<std::string> NewestLayerLog(const Case& c);

// Checks in the fake OpenXR game's log that VR Mirror copied the layer's frames and that the layer timed
// the frames for the performance overlay, which shows that both sources read the layer even when
// neither of them logged anything.
void CheckSourcesRead(const Case& c);

// Checks the layer's log after VR Mirror (reading eye `eye`, with Debug `mirrorDebug`) and the
// performance overlay (with Debug `overlayDebug`) read the layer. With both Debug settings off, there is
// no log. Otherwise there is one log, with the line that each reader with Debug on logs when it connects.
// The layer discards its lines while only readers with Debug off are connected, and the order in which
// the readers connect varies, so the load line is certain to be the first line only when both have Debug
// on.
void CheckLayerLog(const Case& c, int eye, bool mirrorDebug, bool overlayDebug);

// Checks that OBS's log has the performance overlay's lines when `debug` is true, and only its version
// line when `debug` is false.
void CheckPerformanceLogged(const std::string& log, bool debug);
