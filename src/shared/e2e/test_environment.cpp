// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/e2e/test_environment.h"

#include <windows.h>

#include <algorithm>
#include <cwchar>
#include <cwctype>
#include <map>

std::wstring EnvironmentWith(const std::vector<std::wstring>& set) {
    std::map<std::wstring, std::wstring> variables;  // by upper-case name, as Windows compares them

    auto add = [&](const std::wstring& entry) {
        const size_t equals = entry.find(L'=', 1);  // names like "=C:" start with '='
        std::wstring key = entry.substr(0, equals);
        std::transform(key.begin(), key.end(), key.begin(), towupper);
        variables[key] = entry;
    };

    wchar_t* const block = GetEnvironmentStringsW();

    for (const wchar_t* entry = block; *entry; entry += wcslen(entry) + 1) {
        add(entry);
    }

    FreeEnvironmentStringsW(block);

    for (const std::wstring& entry : set) {
        add(entry);
    }

    std::wstring environment;

    for (const auto& variable : variables) {
        environment += variable.second + L'\0';
    }

    return environment + L'\0';
}

bool SetLocalAppData(const std::filesystem::path& folder, std::string* error) {
    if (!SetEnvironmentVariableW(L"LOCALAPPDATA", folder.c_str())) {
        *error = "%LOCALAPPDATA% was not set (error " + std::to_string(GetLastError()) + ")";
        return false;
    }

    return true;
}
