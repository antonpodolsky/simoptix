// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// Where the performance overlay's readings are, in its design's pixels: what the theme draws them by
// (performance_theme.cpp), and the performance overlay test reads them by (src\overlays\e2e\performance_e2e).
// Knows nothing about drawing or OBS.
#pragma once

#include "performance_view.h"

namespace performance_layout {

    // Canvas pixels per design pixel on a 1080-pixel canvas, which is also the overlay's own size in OBS.
    constexpr float kCanvasScale = 2.0f / 3;

    // The face, inside the bezel (232 x 68 at (40, 40), inset 6), in three equal cells.
    constexpr float kFaceX = 46, kFaceWidth = 220;
    constexpr float kCellWidth = kFaceWidth / PerformanceView::kCells;
    constexpr float kCellPad = 10;  // a cell's left edge to its label, reading and bar

    // The digits: the size of their type, and the top and bottom of their ink.
    constexpr float kValueSize = 20;
    constexpr float kValueInkTop = 67, kValueInkBottom = 81;

}
