// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "coach_theme.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

    // The face, inside the bezel (232 x 104 at (40, 40), inset 6), and its parts. Design pixels in the box.
    constexpr float kFaceX = 46, kFaceY = 46;
    constexpr float kTraceX = kFaceX + 10;  // the trace's first column, and the rows' left edge
    constexpr float kRight = kFaceX + 210;  // the trace's and the rows' right edge

    // The trace: the line, the room above it (over) and below it (under and the rest).
    constexpr float kLineY = kFaceY + 33, kLineHeight = 0.8f;
    constexpr float kAbove = 14, kBelow = 19;

    // The stage line, its notches and the finding's mark on it.
    constexpr float kRuleY = kFaceY + 12, kRuleHeight = 0.8f, kMarkHeight = 1.2f;
    constexpr float kNotchWidth = 0.8f, kNotchHeight = 3.6f;

    // The rows' text, measured on design\coach.html rendered by Edge at 2x with sample rows: the label's
    // and the %'s ink from 107.5 to 114.0, the digits' from 103.5 to 114.0, the detail's from 106.0 (its
    // descenders below the baseline at 114), and 16 lower in the second row. The detail starts after the
    // label's 36 and a gap of 5, the share ends at the right edge, and the % is 1 after the digits.
    constexpr float kRowStep = 16;
    constexpr float kLabelInkMiddleY = 110.75f, kDigitsInkMiddleY = 108.75f, kUnitInkMiddleY = 110.75f;
    constexpr float kDetailInkTopY = 106.0f;
    constexpr float kDetailX = kTraceX + 36 + 5;
    constexpr float kUnitGap = 1;

    constexpr float kLabelSize = 9, kDetailSize = 11, kShareSize = 15, kUnitSize = 9;
    constexpr float kLabelTracking = 0.1f;
    constexpr int kLabelOpacity = 85, kDetailOpacity = 60, kActionOpacity = 85;

    constexpr uint32_t kWhiteRgb = 0xFFFFFF, kUnderRgb = 0xFFB020, kOverRgb = 0xFF5A4E,
                       kAtLimitRgb = 0x3DDC84;

    const char* const kLabelText[2] = {"UNDER", "OVER"};

    // The design's weights, one heavier below 9 px, where strokes get thinner than a pixel and read grey.
    const wchar_t* RegularFace(int px) {
        return px < 9 ? L"Bahnschrift SemiBold" : L"Bahnschrift";
    }
    const wchar_t* SemiBoldFace(int px) {
        return px < 9 ? L"Bahnschrift Bold" : L"Bahnschrift SemiBold";
    }
    const wchar_t* DetailFace(int px) {
        return px < 9 ? L"Bahnschrift SemiBold SemiCondensed" : L"Bahnschrift SemiCondensed";
    }

    uint32_t RgbOf(CoachColour c) {
        switch (c) {
            case CoachColour::kUnder:
                return kUnderRgb;
            case CoachColour::kOver:
                return kOverRgb;
            case CoachColour::kAtLimit:
                return kAtLimitRgb;
            default:
                return kWhiteRgb;
        }
    }

    // A rectangle from (x0, y0) to (x1, y1), in design pixels.
    void AddRect(std::vector<float>& v, float k, float x0, float y0, float x1, float y1) {
        AddQuadA(v, x0 * k, y0 * k, 1, x1 * k, y0 * k, 1, x1 * k, y1 * k, 1, x0 * k, y1 * k, 1);
    }

    void AddColour(MeterBatch& batch, const std::vector<float>& v, uint32_t rgb, float alpha) {
        if (!v.empty()) {
            batch.Add(
                v,
                ((rgb >> 16) & 0xFF) / 255.0f,
                ((rgb >> 8) & 0xFF) / 255.0f,
                (rgb & 0xFF) / 255.0f,
                alpha
            );
        }
    }

}

void CoachTheme::Tick(CoachThemeChoice choice, float k, double now) {
    const int width = static_cast<int>(std::lround(kBoxWidth * k));
    const int height = static_cast<int>(std::lround(kBoxHeight * k));

    if (choice == CoachThemeChoice::kChrono) {
        chronoBase_.Build(width, height);
        chronoGlass_.Build(width, height);
    } else {
        oledBase_.Build(width, height);
    }

    UpdateLabels(labels_, 2, now);
    UpdateLabels(details_, 2, now);
    UpdateLabels(shares_, 2, now);
    UpdateLabels(units_, 2, now);
}

void CoachTheme::Draw(
    const CoachView& view,
    CoachThemeChoice choice,
    float k,
    MeterBatch& batch,
    std::vector<float>& shapes
) {
    const bool chrono = choice == CoachThemeChoice::kChrono;

    (chrono ? chronoBase_ : oledBase_).Draw();
    DrawShapes(view, k, batch, shapes);
    DrawText(view, k);

    if (chrono) {
        chronoGlass_.Draw();
    }
}

void CoachTheme::DrawShapes(const CoachView& view, float k, MeterBatch& batch, std::vector<float>& v) {
    batch.Clear();

    // The trace, one colour at a time: each column 1 design pixel wide, from the line up or down.
    const CoachColour colours[] =
        {CoachColour::kFaint, CoachColour::kAtLimit, CoachColour::kUnder, CoachColour::kOver};
    for (CoachColour colour : colours) {
        v.clear();
        for (int c = 0; c < CoachView::kColumns; c++) {
            const CoachColumn& col = view.columns[c];
            if (!col.drawn || col.colour != colour) {
                continue;
            }
            const float x = kTraceX + c;
            if (col.above) {
                AddRect(v, k, x, kLineY - col.size * kAbove, x + 1, kLineY);
            } else {
                AddRect(v, k, x, kLineY, x + 1, kLineY + col.size * kBelow);
            }
        }
        AddColour(
            batch,
            v,
            colour == CoachColour::kFaint ? kWhiteRgb : RgbOf(colour),
            colour == CoachColour::kFaint ? 0.16f : 1
        );
    }

    // The line, over the trace.
    v.clear();
    AddRect(v, k, kTraceX, kLineY - kLineHeight / 2, kRight, kLineY + kLineHeight / 2);
    AddColour(batch, v, kWhiteRgb, 0.45f);

    if (view.hasCorner && view.ruleEnd > view.ruleStart) {
        // The stage line from the lift to now, its notches, and the finding's stage over them.
        v.clear();
        AddRect(
            v,
            k,
            kTraceX + view.ruleStart,
            kRuleY - kRuleHeight / 2,
            kTraceX + view.ruleEnd,
            kRuleY + kRuleHeight / 2
        );
        AddColour(batch, v, kWhiteRgb, 0.3f);

        v.clear();
        for (int i = 0; i < view.notchCount; i++) {
            const float x = kTraceX + view.notches[i];
            AddRect(
                v,
                k,
                x - kNotchWidth / 2,
                kRuleY - kNotchHeight / 2,
                x + kNotchWidth / 2,
                kRuleY + kNotchHeight / 2
            );
        }
        AddColour(batch, v, kWhiteRgb, 0.7f);

        if (view.marked && view.markTo > view.markFrom) {
            v.clear();
            AddRect(
                v,
                k,
                kTraceX + view.markFrom,
                kRuleY - kMarkHeight / 2,
                kTraceX + view.markTo,
                kRuleY + kMarkHeight / 2
            );
            AddColour(batch, v, RgbOf(view.markColour), 1);
        }
    }

    batch.Submit();
}

void CoachTheme::DrawShare(int row, const char* value, const char* unit, uint32_t rgb, float k) {
    const int sharePx = static_cast<int>(std::round(kShareSize * k));
    const int unitPx = static_cast<int>(std::round(kUnitSize * k));
    const float dy = row * kRowStep;
    float right = kRight * k;

    if (unit) {
        // The unit ends at the right edge, and the digits end 1 before it.
        DrawLabelCentred(
            units_[row],
            unit,
            unitPx,
            RegularFace(unitPx),
            kLabelOpacity,
            right,
            (kUnitInkMiddleY + dy) * k,
            kWhiteRgb,
            true,
            1
        );
        if (!units_[row].tex) {
            return;
        }
        right -= units_[row].ink.advance + kUnitGap * k;
    }

    DrawLabelCentred(
        shares_[row],
        unit ? value : "\xE2\x80\x93",  // an en dash
        sharePx,
        SemiBoldFace(sharePx),
        100,
        right,
        (kDigitsInkMiddleY + dy) * k,
        rgb,
        true,
        1
    );
}

void CoachTheme::DrawShare(int row, int share, uint32_t rgb, float k) {
    char text[16];
    snprintf(text, sizeof(text), "%d", share);
    DrawShare(row, text, share >= 0 ? "%" : nullptr, rgb, k);
}

void CoachTheme::DrawText(const CoachView& view, float k) {
    const int labelPx = static_cast<int>(std::round(kLabelSize * k));
    const int detailPx = static_cast<int>(std::round(kDetailSize * k));

    if (view.verdict) {
        // What happened, in the finding's colour, with its share; then what to do.
        DrawLabel(
            details_[0],
            view.why,
            detailPx,
            DetailFace(detailPx),
            100,
            kTraceX * k,
            kDetailInkTopY * k,
            0,
            0,
            RgbOf(view.whyColour)
        );
        if (view.timed) {
            // The time to 2 decimals, with its sign: an en dash for faster (Bahnschrift has no minus sign).
            char text[16];
            const float lost = std::round(view.lost * 100) / 100;
            snprintf(
                text,
                sizeof(text),
                "%s%.2f",
                lost > 0   ? "+"
                : lost < 0 ? "\xE2\x80\x93"
                           : "",
                std::fabs(lost)
            );
            DrawShare(0, text, "s", RgbOf(view.whyColour), k);
        } else if (view.share >= 0) {
            DrawShare(0, view.share, RgbOf(view.whyColour), k);
        }
        if (*view.action) {
            DrawLabel(
                details_[1],
                view.action,
                detailPx,
                DetailFace(detailPx),
                kActionOpacity,
                kTraceX * k,
                (kDetailInkTopY + kRowStep) * k,
                0,
                0,
                kWhiteRgb
            );
        }
        return;
    }

    const char* details[2] = {view.underDetail, view.overDetail};
    const int shares[2] = {view.underShare, view.overShare};
    const CoachColour colours[2] = {view.underColour, view.overColour};

    for (int row = 0; row < 2; row++) {
        const float dy = row * kRowStep;
        DrawLabelCentred(
            labels_[row],
            kLabelText[row],
            labelPx,
            RegularFace(labelPx),
            kLabelOpacity,
            kTraceX * k,
            (kLabelInkMiddleY + dy) * k,
            kWhiteRgb,
            true,
            0,
            kLabelTracking
        );
        if (*details[row]) {
            DrawLabel(
                details_[row],
                details[row],
                detailPx,
                DetailFace(detailPx),
                kDetailOpacity,
                kDetailX * k,
                (kDetailInkTopY + dy) * k,
                0,
                0,
                kWhiteRgb
            );
        }
        DrawShare(row, shares[row], RgbOf(colours[row]), k);
    }
}

void CoachTheme::Destroy() {
    for (int i = 0; i < 2; i++) {
        DestroyLabel(labels_[i]);
        DestroyLabel(details_[i]);
        DestroyLabel(shares_[i]);
        DestroyLabel(units_[i]);
    }

    chronoBase_.Destroy();
    chronoGlass_.Destroy();
    oledBase_.Destroy();
}
