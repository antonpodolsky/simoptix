// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The environment of a program that an e2e test starts. For the tests of both plugins (src\vr_mirror\e2e\,
// src\overlays\e2e\). Knows nothing about what the variables mean.
#pragma once

#include <string>
#include <vector>

// The test program's environment with `set` (NAME=value) in place of the same names, as CreateProcessW takes
// it.
std::wstring EnvironmentWith(const std::vector<std::wstring>& set);
