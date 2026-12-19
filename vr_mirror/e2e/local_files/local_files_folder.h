// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The local files test's view of a test %LOCALAPPDATA%: making files that stand in for older ones, and
// reading what is left. A name made here has the form the plugins and the layer give their files
// (<name>_<yyyymmdd>_<hhmmss>..., or <name>_<yyyymmdd>_<hhmmss>-<number>... for a later one of the same
// second), with times on 2026-01-01 that sort by their number. Knows nothing about which program writes
// what.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// "<name>_20260101_0000<i>": the stem of an older file, number `i` (0 the oldest).
std::wstring SeedStem(const wchar_t* name, int i);

// Makes `path` with `text`.
bool Touch(const fs::path& path, const char* text = "older\n");

// "<name>_<yyyymmdd>_<hhmmss>" of the local time `offsetS` seconds from now.
std::wstring StemFromNow(const wchar_t* name, int offsetS);

// The file names in `dir` that start with `name`, a '_', a time, perhaps '-' and a number, and then '_' or
// '.', and end with `extension`, oldest first: by their time, then by their number (none is 1). Empty if
// `dir` is missing.
std::vector<std::wstring> TimedFiles(const fs::path& dir, const wchar_t* name, const wchar_t* extension);

// The distinct stems of `files` (TimedFiles), "<name>_<yyyymmdd>_<hhmmss>" and perhaps "-<number>", oldest
// first.
std::vector<std::wstring> StemsOf(const std::vector<std::wstring>& files, const wchar_t* name);

// The lines of a text file. Empty if it is missing.
std::vector<std::string> Lines(const fs::path& path);

bool Exists(const fs::path& path);

constexpr double kNever = 1e6;  // s: a start of the fake PVR runtime's game later than any run lasts

// Writes the fake PVR runtime's settings into `file`: its log beside the file, and its game starting after
// `gameStartS`.
bool WriteFakePvrScenario(const fs::path& file, double gameStartS);

// The environment for the test's OBS (shared\e2e\private_obs.h) in which the Pimax source loads the fake
// runtime with `scenario`, its settings, and finds its frame signal in OBS's own process.
std::vector<std::wstring> FakePvrEnvironment(const fs::path& scenario);
