// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The OpenXR check's own command-line options, beside GoogleTest's. Knows nothing about OpenXR.
#pragma once

#include <string>
#include <vector>

struct OpenXrCheckOptions {
    std::vector<std::wstring> loaders;  // --loader, tried before the usual places
    int frames = 450;                   // five seconds at 90 Hz (the layer makes its textures in the first)
    bool installed = false;             // the installed copy of the layer, not the freshly built one
};

// The options of this run, which ParseCheckArguments read.
const OpenXrCheckOptions& CheckOptions();

// Reads the program's own options, which InitGoogleTest left. False, with the reason printed, on an option it
// doesn't know.
bool ParseCheckArguments(int argc, wchar_t** argv);
