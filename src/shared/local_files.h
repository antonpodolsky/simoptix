// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// LocalFiles: every file SimOptix writes under %LOCALAPPDATA%\simoptix, by kind: its folder, its name and how
// many of the kind are kept. A file's name is its stem, then the writer's own ending
// (trace_20261109_133311_ticks.csv). The stem is its kind's name and the local time it was made. A later
// stem of the same kind and second adds its number, from 2 (trace_20261109_133311-2), so a new file never
// takes an older one's name. Stems sort by age. Like OBS with its own logs, each kind keeps its newest
// files, and the oldest beyond the kind's count are deleted as new ones start. The files of one stem are one
// (a trace's _ticks and _pimax files) and go together. A name of any other form is never touched. Knows
// nothing about what the files hold.
//
// A kind that keeps all its files (kKeepAllFiles) has one file for each name that its writer gives, in place
// of the time (corner_reference_<car> at <track>.bin).
#pragma once

#include <cstddef>

// A recorded lap is two files of one stem: its video (.mp4) and its frames' times and poses (.csv). The
// full telemetry is the game's every field for the player's car (src\shared\telemetry\game_adapter.h). A
// corner reference is the best pass through each corner of one car on one track
// (src\shared\telemetry\reference_file.h).
enum class LocalFileKind {
    kFrameTrace,
    kCrashDump,
    kLayerLog,
    kRecordedLap,
    kFullTelemetry,
    kCornerReference
};

// The count of a kind that keeps one file for each name, and deletes none.
constexpr int kKeepAllFiles = 0;

// How many files of `kind` are kept, or kKeepAllFiles.
int LocalFilesKept(LocalFileKind kind);

// The path of a new file of `kind`, made now, without its ending: "<folder>\<name>_<yyyymmdd>_<hhmmss>", or
// with "-<number>" after it when a file of the kind already has that stem. The caller adds the ending
// ("_ticks.csv") and makes the file before the next path of the kind is asked for. Creates the folder. False
// if the path doesn't fit in `size` characters. Windows' own calls only and nothing allocated, so it is safe
// in a crash handler and in DllMain.
bool NewLocalFilePath(LocalFileKind kind, wchar_t* path, size_t size);

// Deletes the oldest files of `kind` until `room` more fit within its count, and returns how many it
// deleted (the files of one stem count once). A file in use stays.
int PruneLocalFiles(LocalFileKind kind, int room);

// The path of the file of `kind` (a kind that keeps all its files) for `name`:
// "<folder>\<kind's name>_<name><extension>". Each character of `name` (UTF-8) that a file name can't have
// becomes '_', and only its first 127 bytes are used. Creates the folder. False if the path doesn't fit in
// `size` characters, or `name` can't be converted.
bool NamedLocalFilePath(LocalFileKind kind, const char* name, wchar_t* path, size_t size);

// The full path of the newest file of `kind`. False if there is none.
bool NewestLocalFile(LocalFileKind kind, wchar_t* path, size_t size);
