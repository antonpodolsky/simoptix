// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The fake PVR runtime (fake_pvr\) in a test's own OBS (shared\e2e\private_obs.h), where the Pimax source
// loads it: its DLL, its settings and OBS's environment. Knows nothing about running OBS.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

constexpr double kNever = 1e6;  // s: a start of the fake PVR runtime's game later than any run lasts

// The built DLL, which goes beside obs64.exe (PrepareObs).
fs::path FakePvrRuntime();

// Writes the fake PVR runtime's settings into `file`: its log beside the file, and its game starting after
// `gameStartS`.
bool WriteFakePvrScenario(const fs::path& file, double gameStartS);

// The environment for OBS (ObsRun) in which the Pimax source loads the fake runtime with `scenario`, its
// settings, and finds its frame signal in OBS's own process.
std::vector<std::wstring> FakePvrEnvironment(const fs::path& scenario);
