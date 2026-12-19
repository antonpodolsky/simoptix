// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The images of an OBS recording, decoded by Windows' Media Foundation. Knows nothing about what they show.
#pragma once

#include <windows.h>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

// One decoded image: 32-bit BGRX rows from the top, `stride` bytes apart.
struct RecordedImage {
    const uint8_t* pixels = nullptr;  // only until the function that got the image returns
    LONG stride = 0;
    int width = 0, height = 0;
};

// Decodes the recording, and calls `see` with each image and its time (seconds into the recording). False,
// with the reason, if Windows can't decode it.
bool ForEachImage(
    const std::filesystem::path& recording,
    const std::function<void(const RecordedImage&, double)>& see,
    std::string* error
);
