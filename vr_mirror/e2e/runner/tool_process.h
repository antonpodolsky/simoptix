// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// Starting a private copy of simoptix_vr_mirror.exe against the fake runtime, finding its window, and
// closing it; and the fake game with the OpenXR layer's frames (fake_openxr.exe), which runs beside it.
// Also ending every process a test starts when the test ends, however it ends, whether a program runs, and
// whether another program already publishes the OpenXR layer's frames. Knows nothing about what the programs
// do or what a test checks.
#pragma once

#include <string>
#include <vector>

#include "common.h"
#include "shared/unique_handle.h"

// Whether a program with the file name `exe` runs on this PC.
bool IsRunning(const wchar_t* exe);

// Puts this process in a job that Windows ends, with every process it starts afterwards, when this
// process ends: a test stopped midway (Ctrl+C, or a cancelled run on GitHub) leaves no mirror app, fake
// game or OBS running, holding its files. Call it first in wmain. False if Windows refused.
bool EndChildrenWithThisProcess();

// A running copy of simoptix_vr_mirror.exe, with its window. It owns the process: destroying it closes the
// copy.
class ToolProcess {
public:
    ToolProcess() = default;
    ToolProcess(const ToolProcess&) = delete;
    ToolProcess& operator=(const ToolProcess&) = delete;
    ~ToolProcess() { Close(); }

    // Starts `exe` in `dir` with the fake runtime's settings (`scenarioFile`), its log to tool.log and
    // its frame trace to tool_frames.csv, and waits up to 10 s for its window.
    bool Launch(const fs::path& dir, const fs::path& exe, const fs::path& scenarioFile);
    // Closes the window, and ends the process if it still runs 8 s later. Does nothing when none runs.
    void Close();
    HWND Window() const { return window_; }

private:
    UniqueHandle process_;
    HWND window_ = nullptr;
};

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

// Whether the OpenXR layer's shared memory (openxr_share::kMappingName) exists: a game in VR with the
// installed layer publishes its frames there, and the fake game with the layer's frames writes the same
// memory. Call it before the test starts a fake game.
bool LayerMemoryExists();
