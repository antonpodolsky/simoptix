// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The process of the fake game with the OpenXR layer's frames (vr_mirror\e2e\fake_openxr), for the e2e
// tests of both plugins: starting it beside OBS or the mirror app, and ending it. Knows nothing about what
// the fake game draws, or what a test checks.
#pragma once

#include <windows.h>

#include <filesystem>
#include <string>
#include <vector>

#include "shared/unique_handle.h"

namespace fs = std::filesystem;

// A running fake_openxr.exe. It owns the process: destroying it stops the fake game.
class FakeGameProcess {
public:
    FakeGameProcess() = default;
    FakeGameProcess(const FakeGameProcess&) = delete;
    FakeGameProcess& operator=(const FakeGameProcess&) = delete;
    ~FakeGameProcess() { Stop(); }

    // Starts `exe` in `dir` with its settings (`scenarioFile`), its output in fake_openxr.out, and this
    // program's environment, where each NAME=value of `set` replaces the variable of that name. The fake
    // game runs until Stop sets the event that the settings name (`stopEvent`, created here).
    bool Launch(
        const fs::path& dir,
        const fs::path& exe,
        const fs::path& scenarioFile,
        const std::wstring& stopEvent,
        const std::vector<std::wstring>& set = {}
    );
    // Sets the event, and ends the process if it still runs 10 s later. Does nothing when none runs.
    void Stop();
    // Whether the fake game has ended by itself, before Stop.
    bool HasEnded() const;

private:
    UniqueHandle process_;
    UniqueHandle stop_;
};

// What the fake game started in `dir` printed (its fake_openxr.out).
std::string FakeGameOutput(const fs::path& dir);
