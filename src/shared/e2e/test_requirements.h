// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// What must be closed on the PC before an e2e test of the plugins or the mirror app runs: the programs that
// would disturb it, or read what it makes. Knows nothing about what a test runs or checks.
#pragma once

#include <windows.h>

#include <string>
#include <vector>

// The process ids of the programs with the file name `exe` that run on this PC. False, with the reason, if
// Windows did not list the programs.
bool RunningPrograms(const wchar_t* exe, std::vector<DWORD>* ids, std::string* error);

// Whether a program with the file name `exe` runs on this PC. False also if Windows did not list the
// programs.
bool IsRunning(const wchar_t* exe);

// Whether OBS and LMU are closed, as a test that starts its own OBS needs. If not, `error` says that they
// must be.
bool AreObsAndLmuClosed(std::string* error);

// Whether the OpenXR layer's shared memory exists. The layer makes the memory for the frame times
// (performance_share::kMappingName) in each game in VR with Direct3D 11, and so does the fake game with the
// layer's frames. Call it before the test starts a fake game.
bool LayerMemoryExists();

// Takes the OpenXR test lock (src\shared\e2e\openxr_test_lock.h), and checks that no game in VR publishes the
// layer's frames, which OBS's sources would read. False, with the reason, if either fails. Call it before
// the test starts a fake game.
bool ClaimOpenXrLayer(std::string* error);
