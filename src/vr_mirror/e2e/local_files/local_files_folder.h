// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The local files test's view of a test %LOCALAPPDATA%: the names of files that stand in for older ones, and
// reading what is left. The names have the form the plugins and the layer give their files:
// <name>_<yyyymmdd>_<hhmmss>..., or <name>_<yyyymmdd>_<hhmmss>-<number>... for a later one of the same
// second. It reads those names with code of its own, not with the code that it checks
// (src\shared\local_files.cpp). Knows nothing about which program writes what.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// "<name>_20260101_0000<i>": the stem of an older file, number `i` (0 the oldest).
std::wstring SeedStem(const wchar_t* name, int i);

// Those of `files` (names or stems) that are not older files that the test made (SeedStem).
std::vector<std::wstring> NotSeeded(const std::vector<std::wstring>& files, const wchar_t* name);

// Appends to `stems` those of this second and the next ones in local time, `count` in all, with no second
// left out. False, with the reason, if one is not made.
bool StemsOfNextSeconds(const wchar_t* name, int count, std::vector<std::wstring>* stems, std::string* error);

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
