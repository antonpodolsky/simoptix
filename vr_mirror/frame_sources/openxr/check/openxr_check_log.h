// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// Finds and reads the layer's log. Knows nothing about what it must hold.
#pragma once

#include <string>
#include <vector>

// The newest layer log, or "" if there is none.
std::wstring NewestLayerLog();

std::vector<std::string> LogLines(const std::wstring& path);
