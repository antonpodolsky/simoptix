// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// Starting a private copy of simoptix_vr_mirror.exe against the fake runtime, finding its window, and
// closing it. Knows nothing about what the program does or what a test checks.
#pragma once

#include "common.h"
#include "shared/unique_handle.h"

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
