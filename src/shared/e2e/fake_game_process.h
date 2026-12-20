// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The process of the fake game with the OpenXR layer's frames (src\vr_mirror\e2e\fake_openxr), for the e2e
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

    // Starts the built fake game in `dir` with its settings (`settingsFile`), its output in fake_openxr.out,
    // and this program's environment, where each NAME=value of `set` replaces the variable of that name. The
    // fake game runs until Stop sets the event whose name is in the settings (`stopEvent`, created here).
    // False, with the failed call in `error`, if it didn't start.
    bool Launch(
        const fs::path& dir,
        const fs::path& settingsFile,
        const std::wstring& stopEvent,
        const std::vector<std::wstring>& set,
        std::string* error
    );
    // Sets the event, and ends the process if it still runs 10 s later. Does nothing when none runs.
    void Stop();
    // Whether the fake game has ended by itself, before Stop.
    bool HasEnded() const;

private:
    UniqueHandle process_;
    UniqueHandle stop_;
};

// The lines that every test with OBS writes into the fake game's settings file: its log in `dir`, its stop
// event, and an image a quarter as wide and as high as the default one. These tests check no image of
// full size, and on a PC with no graphics card the layer's copies of it stay pending, at about 4 fps.
std::string FakeGameSettingsBesideObs(const fs::path& dir, const std::wstring& stopEvent);

// What the fake game started in `dir` printed (its fake_openxr.out).
std::string FakeGameOutput(const fs::path& dir);
