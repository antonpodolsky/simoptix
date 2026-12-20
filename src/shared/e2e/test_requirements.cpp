// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/e2e/test_requirements.h"

// This header needs windows.h before it.
#include <tlhelp32.h>

#include "shared/e2e/openxr_test_lock.h"
#include "shared/performance/performance_share.h"
#include "shared/unique_handle.h"

bool RunningPrograms(const wchar_t* exe, std::vector<DWORD>* ids, std::string* error) {
    ids->clear();
    const UniqueHandle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    PROCESSENTRY32W entry = {sizeof(entry)};

    if (!snapshot || !Process32FirstW(snapshot.Get(), &entry)) {
        *error = "Windows did not list the programs that run (error " + std::to_string(GetLastError()) + ")";
        return false;
    }

    do {
        if (_wcsicmp(entry.szExeFile, exe) == 0) {
            ids->push_back(entry.th32ProcessID);
        }
    } while (Process32NextW(snapshot.Get(), &entry));

    return true;
}

bool IsRunning(const wchar_t* exe) {
    std::vector<DWORD> ids;
    std::string error;

    return RunningPrograms(exe, &ids, &error) && !ids.empty();
}

bool AreObsAndLmuClosed(std::string* error) {
    if (IsRunning(L"obs64.exe") || IsRunning(L"Le Mans Ultimate.exe")) {
        *error = "close OBS and LMU first";
        return false;
    }

    return true;
}

bool LayerMemoryExists() {
    const UniqueHandle mapping(OpenFileMappingW(FILE_MAP_READ, FALSE, performance_share::kMappingName));

    return static_cast<bool>(mapping);
}

bool ClaimOpenXrLayer(std::string* error) {
    if (!TakeOpenXrTestLock(error)) {
        return false;
    }

    if (LayerMemoryExists()) {
        *error = "close the VR games and apps that use OpenXR first";
        return false;
    }

    return true;
}
