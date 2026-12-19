// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "runner_options.h"

namespace {

    Options g_options;

}

const Options& RunnerOptions() {
    return g_options;
}

std::string Narrow(const std::wstring& text) {
    std::string narrow;

    for (wchar_t letter : text) {
        narrow += static_cast<char>(letter < 128 ? letter : '?');
    }

    return narrow;
}

fs::path Root() {
    wchar_t path[MAX_PATH];
    const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);

    if (length == 0 || length == MAX_PATH) {
        return {};
    }

    return fs::path(path).parent_path().parent_path().parent_path();
}

bool ParseArguments(int argc, wchar_t** argv) {
    for (int i = 1; i < argc; i++) {
        const std::wstring option = argv[i];

        if (option == L"--help") {
            continue;  // RUN_ALL_TESTS answers it
        }

        if (option == L"--background") {
            g_options.foreground = false;
            continue;
        }

        if (option == L"--tool" && i + 1 < argc) {
            g_options.tool = fs::absolute(argv[++i]);
            continue;
        }

        if ((option == L"--set" || option == L"--fake") && i + 1 < argc) {
            const std::wstring setting = argv[++i];
            const size_t equals = setting.find(L'=');
            auto& settings = option == L"--set" ? g_options.settings : g_options.fake;

            if (equals != std::wstring::npos) {
                settings[Narrow(setting.substr(0, equals))] = Narrow(setting.substr(equals + 1));
            }

            continue;
        }

        if (option == L"--output" && i + 1 < argc) {
            g_options.outputSize = Narrow(argv[++i]);
            continue;
        }

        printf(
            "unknown option %s (to run one test: --gtest_filter=*<part of its name>*)\n",
            Narrow(option).c_str()
        );

        return false;
    }

    return true;
}
