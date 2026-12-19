// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The local files test's own OBS: a copy of the installed OBS in vr_mirror\e2e\out\obs_portable\, run in
// OBS's portable mode. Its settings live beside it, made fresh for each run, so the user's own OBS settings
// and scenes stay untouched. Portable mode also skips the plugins installed in C:\ProgramData. OBS loads the
// two plugins from this build instead (OBS_PLUGINS_PATH), and the Pimax source finds the fake runtime
// (fake_pvr) beside obs64.exe and its frame signal in OBS's own process (SIMOPTIX_VR_MIRROR_SERVER_EXE).
// Knows nothing about the files the plugins write.
#pragma once

#include <windows.h>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// The repo's folder, four above this test program in vr_mirror\e2e\bin\. Empty when Windows doesn't return
// the program's path.
fs::path RepoFolder();

// Makes `folder`, empty: what an earlier run left in it is deleted. False, with the reason, when it can't.
bool MakeEmptyFolder(const fs::path& folder, std::string* error);

struct ObsCopy {
    fs::path dir;         // the portable OBS: bin\64bit\obs64.exe and its config folder
    fs::path plugins;     // the plugins of this build, copied for the run
    fs::path pluginData;  // the plugins' data folders, with the sources' icons, as an install has them
};

// Copies the installed OBS (OBS_DIR, else C:\Program Files\obs-studio) into `repo`'s
// vr_mirror\e2e\out\obs_portable\ if it isn't there yet, the fake runtime beside its obs64.exe, and the two
// plugins into `out`. False, with the reason, if one is missing.
bool PrepareObs(const fs::path& repo, const fs::path& out, ObsCopy* obs, std::string* error);

struct ObsRun {
    std::vector<std::string> sources;   // the source ids the scene shows
    bool debug = true;                  // whether the sources have Debug on, apart from those in debugOff
    std::vector<std::string> debugOff;  // the source ids that have Debug off even when `debug` is true
    int openXrEye = 0;                  // the OpenXR Mirror source's Headset Eye setting: 0 left, 1 right
    // Also a Desktop Audio source (the default output device's sound), which logs no start.
    bool desktopAudio = false;
    int64_t desktopAudioSyncNs = 0;
    fs::path localAppData;     // %LOCALAPPDATA% for OBS and the plugins
    fs::path fakePvrScenario;  // the fake runtime's settings (SIMOPTIX_FAKE_PVR_SCENARIO)
    DWORD holdMs = 5000;       // how long OBS runs once every source has started
    // When set, OBS first runs until its log has this text (holdUntilMs at most), then holdMs more: the
    // time a frame takes to arrive is the machine's, and isn't what the test checks.
    std::string holdUntilLogged;
    size_t holdUntilTimes = 1;  // ...that many times
    DWORD holdUntilMs = 60000;
    // While OBS holds for holdUntilLogged: each cue's `then` runs once, when the log first has its text.
    struct LogCue {
        std::string text;
        std::function<void()> then;
    };
    std::vector<LogCue> cues;
    // When set, OBS records into this folder from its start (--startrecording) until it closes.
    fs::path recordTo;
};

constexpr double kNever = 1e6;  // s: a start of the fake PVR runtime's game later than any run lasts

// Writes the fake PVR runtime's settings into `file`: its log beside the file, and its game starting after
// `gameStartS`.
bool WriteFakePvrScenario(const fs::path& file, double gameStartS);

// Runs OBS once with fresh settings and a scene that shows `run.sources`, then closes it as its close
// button does. `log` gets OBS's log. False, with the reason, if OBS didn't start, the sources didn't start
// within 30 s, or OBS didn't close within 30 s, in which case the test ends OBS. With Debug off, the sources
// log nothing, so "didn't start" then means that OBS's window didn't appear.
bool RunObs(const ObsCopy& obs, const ObsRun& run, std::string* log, std::string* error);

// Returns the scene collection JSON that OBS saved at exit, after RunObs closed it.
std::string SavedSceneCollection(const ObsCopy& obs);

// The program's environment with `set` (NAME=value) in place of the same names, as CreateProcessW takes it.
std::wstring EnvironmentWith(const std::vector<std::wstring>& set);
