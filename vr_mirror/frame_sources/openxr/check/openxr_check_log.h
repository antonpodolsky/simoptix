// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The OpenXR check program's checks of the layer's log, as GoogleTest assertions. Knows nothing about the
// run that wrote the log.
#pragma once

#include <string>

// The newest layer log, or "" if there is none.
std::wstring NewestLayerLog();

// Checks the layer's log of a run with frames: it holds the runtime, the time conversion, the session,
// both swapchains, the frame layout, the frame source's lines, and no error.
void CheckLayerLog(const std::wstring& path);
