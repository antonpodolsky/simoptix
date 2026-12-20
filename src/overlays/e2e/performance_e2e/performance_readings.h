// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The numbers that the Performance Overlay draws, read back from an OBS recording of it: the digits of each
// cell (src\overlays\performance\performance_view.h) are compared with the same digits drawn by the overlays'
// own text code (src\shared\text_raster.h), at the places where the overlay's theme draws them
// (src\overlays\performance\performance_layout.h). The recording shows the overlay alone at the canvas's top
// left, kDrawnScale times its size in OBS, where its digits are 37 px high. Knows nothing about the games or
// the numbers that the overlay should show.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

constexpr double kDrawnScale = 4;

// What the overlay showed at one moment.
struct DrawnReading {
    static constexpr int kFps = 0, kGpu = 1, kCpu = 2, kCells = 3;

    double t = 0;              // seconds into the recording
    bool drawn = false;        // the overlay was there: each cell had a text
    std::string text[kCells];  // "90", "-3%", "--"; '?' stands for a glyph that isn't known
};

// "<t> s: <text> FPS, <text> GPU HR, <text> CPU HR".
std::string TextOf(const DrawnReading& reading);

// Reads the overlay `perSecond` times a second of the recording. False, with the reason, if Windows can't
// decode it.
bool ReadDrawn(
    const std::filesystem::path& recording,
    double perSecond,
    std::vector<DrawnReading>* readings,
    std::string* error
);
