// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "openxr_program_path.h"

#include <cstring>

bool ProgramPath(char (&path)[kProgramPathBytes]) {
    wchar_t wide[MAX_PATH];
    const DWORD length = GetModuleFileNameW(nullptr, wide, MAX_PATH);

    if (length > 0 && length < MAX_PATH) {
        const int bytes = static_cast<int>(sizeof(path));

        if (WideCharToMultiByte(CP_UTF8, 0, wide, -1, path, bytes, nullptr, nullptr) > 0) {
            return true;
        }
    }

    strcpy_s(path, "(unknown program)");

    return false;
}

const char* FileNameOf(const char* path) {
    const char* slash = strrchr(path, '\\');
    return slash ? slash + 1 : path;
}
