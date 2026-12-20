// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The fake PVR runtime (fake_pvr.cpp) beside a test's OBS: its DLL, and its settings. For the tests that run
// OBS. Knows nothing about what they check.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// The fake runtime's DLL, as the build makes it, in the repo's folder `repo`.
fs::path FakePvrRuntime(const fs::path& repo);

constexpr double kNever = 1e6;  // s: a start of the fake PVR runtime's game later than any run lasts

// Writes the fake PVR runtime's settings into `file`: its log beside the file, and its game starting after
// `gameStartS`.
bool WriteFakePvrScenario(const fs::path& file, double gameStartS);

// The environment for the test's OBS (src\shared\e2e\private_obs.h) in which the Pimax source loads the fake
// runtime with `scenario`, its settings, and finds its frame signal in OBS's own process.
std::vector<std::wstring> FakePvrEnvironment(const fs::path& scenario);
