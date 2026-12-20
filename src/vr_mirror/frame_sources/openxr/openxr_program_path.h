// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The path of the program that loaded the layer, as UTF-8 for the layer's log: the layer runs in every OpenXR
// program, and a path can have characters that printf's %ls can't write. It doesn't know about the log.
#pragma once

#include <windows.h>

#include <cstddef>

// A UTF-16 character takes at most 3 bytes in UTF-8.
constexpr size_t kProgramPathBytes = 3 * MAX_PATH;

// Writes the program's path into `path`, or "(unknown program)" if Windows can't say. Returns whether the
// path is known. Safe to call from DllMain: it calls only Windows functions.
bool ProgramPath(char (&path)[kProgramPathBytes]);

// The file name in `path`, without its folders.
const char* FileNameOf(const char* path);
