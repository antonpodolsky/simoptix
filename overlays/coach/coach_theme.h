// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The coach overlay's two themes (design\README.md), with the performance overlay's bezel and face:
// Chrono, a dark bezel with a sunken face under glass, and OLED, a black display. The static parts are
// the design's image layers (meter_image.h): the theme's base under the live parts, and in Chrono the
// glass over them. Drawn live between them, at the overlay's size: the trace, its line, the stage line
// and its notches, and the rows or the verdict. Sizes follow the design's 312 x 200 box, in design pixels
// scaled to screen pixels by `k`.
//
// Knows nothing about OBS sources, settings or where the corner comes from: it draws the CoachView passed
// to it. Graphics thread only.
#pragma once

#include <vector>

#include "coach_view.h"
#include "meter_draw.h"
#include "meter_image.h"
#include "meter_text.h"

enum class CoachThemeChoice { kChrono, kOled };

class CoachTheme {
public:
    // The design's box, design pixels (canvas pixels on a 1080-pixel canvas).
    static constexpr int kBoxWidth = 312, kBoxHeight = 200;

    // Outside drawing: builds the theme's image layers at the box's size times k, and the labels' textures.
    void Tick(CoachThemeChoice choice, float k, double now);
    // Draws into `batch` (cleared and submitted here) with `shapes` as the drawing buffer, between the
    // image layers, k screen pixels to a design pixel. Blending is set by the caller.
    void Draw(
        const CoachView& view,
        CoachThemeChoice choice,
        float k,
        MeterBatch& batch,
        std::vector<float>& shapes
    );
    void Destroy();  // inside obs_enter_graphics, or on the graphics thread

private:
    void DrawShapes(const CoachView& view, float k, MeterBatch& batch, std::vector<float>& shapes);
    void DrawText(const CoachView& view, float k);
    // A share right-aligned at the rows' right edge, with its %, or a dash (share -1).
    // Draws a value right-aligned in the row, its unit ("%", "s") after it, or a dash if `unit` is null.
    void DrawShare(int row, const char* value, const char* unit, uint32_t rgb, float k);
    void DrawShare(int row, int share, uint32_t rgb, float k);

    MeterImage chronoBase_{L"COACH_CHRONO_BASE"}, chronoGlass_{L"COACH_CHRONO_GLASS"};
    MeterImage oledBase_{L"COACH_OLED_BASE"};

    // In each of the two rows: the label (UNDER, OVER), the detail or the verdict's line, the share and
    // its %.
    MeterLabel labels_[2], details_[2], shares_[2], units_[2];
};
