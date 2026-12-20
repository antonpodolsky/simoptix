// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The folders and files of the e2e tests of both plugins (src\vr_mirror\e2e\, src\overlays\e2e\): where the
// repo is, and making a test's folder and its files. Knows nothing about what a test puts in them.
#pragma once

#include <filesystem>
#include <string>

namespace fs = std::filesystem;

// The repo's folder, five above this test program in src\vr_mirror\e2e\bin\ or src\overlays\e2e\bin\. Empty
// when Windows doesn't return the program's path.
fs::path RepoFolder();

// Makes `folder`, empty: what an earlier run left in it is deleted. False, with the reason, when it can't.
bool MakeEmptyFolder(const fs::path& folder, std::string* error);

// Makes the file `path` with `text` in it. False if it isn't written.
bool Touch(const fs::path& path, const char* text = "older\n");
