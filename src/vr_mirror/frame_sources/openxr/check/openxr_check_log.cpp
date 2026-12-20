// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "openxr_check_log.h"

#include <windows.h>

#include <fstream>

#include "shared/local_files.h"

std::wstring NewestLayerLog() {
    wchar_t path[MAX_PATH] = L"";

    return NewestLocalFile(LocalFileKind::kLayerLog, path, MAX_PATH) ? path : L"";
}

std::vector<std::string> LogLines(const std::wstring& path) {
    std::ifstream file(path);
    std::vector<std::string> lines;

    for (std::string line; std::getline(file, line);) {
        lines.push_back(line);
    }

    return lines;
}
