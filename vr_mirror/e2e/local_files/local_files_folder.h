// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The local files test's view of a test %LOCALAPPDATA%: making files that stand in for older ones, and
// reading what is left. The names have the form the plugins and the layer give their files:
// <name>_<yyyymmdd>_<hhmmss>..., or <name>_<yyyymmdd>_<hhmmss>-<number>... for a later one of the same
// second. Knows nothing about which program writes what.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// "<name>_20260101_0000<i>": the stem of an older file, number `i` (0 the oldest).
std::wstring SeedStem(const wchar_t* name, int i);

// Writes to `stems` those of this second and the next ones in local time, `count` in all, with no second
// left out.
bool StemsOfNextSeconds(const wchar_t* name, int count, std::vector<std::wstring>* stems, std::string* error);

constexpr const char* kOlderText = "older";  // the one line of an older file

// Makes `path` with `text`.
bool Touch(const fs::path& path, const char* text = kOlderText);

// Those of `files` in `dir` that the run wrote: their text is not an older file's. A name doesn't show it,
// because an older file can have the time of the run (StemsOfNextSeconds).
std::vector<std::wstring> NewFiles(const fs::path& dir, const std::vector<std::wstring>& files);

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

// Those of `names` that are not in `dir`, separated by spaces.
std::string MissingFiles(const fs::path& dir, const std::vector<const wchar_t*>& names);

bool Contains(const std::string& text, const std::string& part);
