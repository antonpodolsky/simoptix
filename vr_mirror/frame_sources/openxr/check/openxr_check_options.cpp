// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "openxr_check_options.h"

#include <cstdio>
#include <cwchar>

namespace {

    OpenXrCheckOptions g_options;

}

const OpenXrCheckOptions& CheckOptions() {
    return g_options;
}

bool ParseCheckArguments(int argc, wchar_t** argv) {
    for (int i = 1; i < argc; i++) {
        if (wcscmp(argv[i], L"--loader") == 0 && i + 1 < argc) {
            g_options.loaders.push_back(argv[++i]);
        } else if (wcscmp(argv[i], L"--frames") == 0 && i + 1 < argc) {
            g_options.frames = _wtoi(argv[++i]);
        } else if (wcscmp(argv[i], L"--installed") == 0) {
            g_options.installed = true;
        } else if (wcscmp(argv[i], L"--help") != 0) {  // RUN_ALL_TESTS answers --help
            printf("unknown option: %ls\n", argv[i]);
            return false;
        }
    }

    return true;
}
