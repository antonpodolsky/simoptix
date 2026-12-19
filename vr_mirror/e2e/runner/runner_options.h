// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The e2e runner's own command-line options, beside GoogleTest's, and the folder it works in. Knows nothing
// about scenarios.
#pragma once

#include "common.h"

struct Options {
    bool foreground = true;  // keep the tool window on top (unoccluded); --background turns this off
    std::string outputSize;  // --output WxH: tool window size for every scenario
    fs::path tool;           // --tool <exe>: test this build instead of mirror_app\simoptix_vr_mirror.exe
    std::map<std::string, std::string> settings;  // --set key=value: tool setting for every scenario
    // --fake key=value: fake runtime setting for every scenario (it takes precedence over a scenario's
    // own)
    std::map<std::string, std::string> fake;
};

// The options of this run, which ParseArguments sets.
extern Options g_options;

// Command-line text to a std::string (the arguments are plain ASCII: names, numbers, paths aren't
// passed this way).
std::string Narrow(const std::wstring& text);

// vr_mirror\: the folder that holds mirror_app\ and e2e\, two above the runner in e2e\bin\.
// Empty when Windows doesn't return the runner's path.
fs::path Root();

// Reads the runner's own options, which InitGoogleTest left, into `options`. False, with the reason
// printed, on an option it doesn't know.
bool ParseArguments(int argc, wchar_t** argv, Options* options);
