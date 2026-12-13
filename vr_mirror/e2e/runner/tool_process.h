// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// Starting a private copy of simoptix_vr_mirror.exe against the fake runtime, finding its window, and
// closing it; and the fake game with the OpenXR layer's frames (fake_openxr.exe), which runs beside it.
#pragma once

#include "common.h"
#include "shared/e2e/child_processes.h"
#include "shared/unique_handle.h"

struct ToolProcess {
    PROCESS_INFORMATION pi = {};
    HWND hwnd = nullptr;
};

// Starts `exe` in `dir` with the fake runtime's settings (`scenarioFile`), its log to tool.log and
// its frame trace to tool_frames.csv, and waits up to 10 s for its window.
bool Launch(const fs::path& dir, const fs::path& exe, const fs::path& scenarioFile, ToolProcess* out);
void Close(ToolProcess& p);

// A running fake_openxr.exe, started from `exe` in `dir` with its settings (`scenarioFile`), its output in
// fake_openxr.out, and this program's environment, where each NAME=value of `set` replaces the variable of
// that name. It runs until StopFakeGame sets the event that the settings name (`stopEvent`, created here).
struct FakeGameProcess {
    PROCESS_INFORMATION pi = {};
    UniqueHandle stop;
};

bool LaunchFakeGame(
    const fs::path& dir,
    const fs::path& exe,
    const fs::path& scenarioFile,
    const std::wstring& stopEvent,
    FakeGameProcess* out,
    const std::vector<std::wstring>& set = {}
);

void StopFakeGame(FakeGameProcess& p);
