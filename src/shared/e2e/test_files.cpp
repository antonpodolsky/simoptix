// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/e2e/test_files.h"

#include <windows.h>

#include <fstream>

fs::path RepoFolder() {
    wchar_t self[MAX_PATH];
    const DWORD length = GetModuleFileNameW(nullptr, self, MAX_PATH);

    if (length == 0 || length == MAX_PATH) {
        return {};
    }

    return fs::path(self).parent_path().parent_path().parent_path().parent_path().parent_path();
}

bool MakeEmptyFolder(const fs::path& folder, std::string* error) {
    std::error_code ec;
    fs::remove_all(folder, ec);

    if (!ec) {
        fs::create_directories(folder, ec);
    }

    if (ec) {
        *error = "could not empty " + folder.string() + ": " + ec.message();
        return false;
    }

    return true;
}

bool Touch(const fs::path& path, const char* text) {
    std::ofstream file(path, std::ios::binary);
    file << text;

    return file.good();
}
