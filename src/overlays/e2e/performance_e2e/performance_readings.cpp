// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "performance_readings.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

#include "overlays/performance/performance_layout.h"
#include "performance_recording.h"
#include "shared/text_raster.h"

namespace {

    namespace layout = performance_layout;

    constexpr double kScale = kDrawnScale * layout::kCanvasScale;  // the recording's pixels per design pixel
    constexpr double kMargin = 1.5;                                // around the digits' ink, design pixels
    constexpr int kSemiBold = 600;

    // The ink is white or red on a dark face: its brightest channel is above this.
    constexpr int kInkLevel = 140;

    // A glyph this much lower than a digit, as a part of the digit's height, is the % or a dash.
    constexpr double kUnitHeight = 0.8, kDashHeight = 0.35;
    // A digit must match this part of the pixels.
    constexpr double kMinMatch = 0.8;

    // An image of ink and no ink.
    struct Ink {
        int width = 0, height = 0;
        std::vector<uint8_t> on;

        Ink(int width, int height)
            : width(width),
              height(height),
              on(static_cast<size_t>(width) * height, 0) {}

        bool At(int x, int y) const {
            return x >= 0 && y >= 0 && x < width && y < height && on[static_cast<size_t>(y) * width + x];
        }
    };

    struct Box {
        int left = 0, top = 0, right = 0, bottom = 0;  // the right and bottom are outside

        int Width() const { return right - left; }
        int Height() const { return bottom - top; }
    };

    // The boxes of the glyphs in `ink`, from the left: columns with ink between columns without.
    std::vector<Box> GlyphsOf(const Ink& ink) {
        std::vector<Box> glyphs;
        Box box;
        bool inside = false;

        for (int x = 0; x <= ink.width; x++) {
            int top = ink.height, bottom = 0;

            for (int y = 0; y < ink.height; y++) {
                if (ink.At(x, y)) {
                    top = std::min(top, y);
                    bottom = y + 1;
                }
            }

            if (bottom == 0) {
                if (inside && x - box.left > 1) {
                    box.right = x;
                    glyphs.push_back(box);
                }

                inside = false;
                continue;
            }

            if (!inside) {
                box = {x, top, x, bottom};
                inside = true;
            }

            box.top = std::min(box.top, top);
            box.bottom = std::max(box.bottom, bottom);
        }

        return glyphs;
    }

    // One glyph of an image.
    struct Glyph {
        const Ink& ink;
        const Box& box;

        double Middle() const { return (box.left + box.right) / 2.0; }
    };

    // The part of the pixels in which the two glyphs agree, with `digit` brought to the height of `drawn` and
    // the two set on the same middle.
    double Match(const Glyph& drawn, const Glyph& digit) {
        const double scale = static_cast<double>(digit.box.Height()) / drawn.box.Height();
        const int digitWidth = static_cast<int>(std::lround(digit.box.Width() / scale));
        const int half = std::max(drawn.box.Width(), digitWidth) / 2 + 1;
        int same = 0, all = 0;

        for (int y = 0; y < drawn.box.Height(); y++) {
            for (int x = -half; x < half; x++) {
                const int drawnX = static_cast<int>(std::floor(drawn.Middle() + x + 0.5));
                const int digitX = static_cast<int>(std::floor(digit.Middle() + (x + 0.5) * scale));
                const int digitY = digit.box.top + static_cast<int>((y + 0.5) * scale);
                const bool inDrawn = drawn.ink.At(drawnX, drawn.box.top + y);
                same += inDrawn == digit.ink.At(digitX, digitY);
                all++;
            }
        }

        return static_cast<double>(same) / all;
    }

    // The ten digits as the overlays' text code (src\shared\text_raster.h) draws them: in tabular figures,
    // whose 1 has another form than the font's usual 1.
    class Digits {
    public:
        Digits() {
            TextStyle style;
            style.weight = kSemiBold;
            style.size = static_cast<float>(std::round(layout::kValueSize * kScale));  // as the theme
            style.tabular = true;

            for (wchar_t digit = L'0'; digit <= L'9'; digit++) {
                const wchar_t text[] = {digit, 0};
                TextRaster raster;
                RasterText(text, style, 0, 0, 0, &raster);
                inks_.emplace_back(raster.w, raster.h);

                for (size_t i = 0; i < raster.coverage.size(); i++) {
                    inks_.back().on[i] = raster.coverage[i] > kInkLevel;
                }

                const std::vector<Box> glyphs = GlyphsOf(inks_.back());
                boxes_.push_back(glyphs.empty() ? Box() : glyphs.front());
            }
        }

        // The digit that `box` of `ink` shows, or '?'.
        char Read(const Ink& ink, const Box& box) const {
            double best = kMinMatch;
            char digit = '?';

            for (int i = 0; i < 10; i++) {
                if (boxes_[i].Height() == 0) {
                    continue;  // the font has no such digit
                }

                const double match = Match({ink, box}, {inks_[i], boxes_[i]});

                if (match > best) {
                    best = match;
                    digit = static_cast<char>('0' + i);
                }
            }

            return digit;
        }

    private:
        std::vector<Ink> inks_;
        std::vector<Box> boxes_;
    };

    std::string ReadCell(const RecordedImage& image, const Digits& digits, int cell) {
        const int left = static_cast<int>(
            (layout::kFaceX + cell * layout::kCellWidth + layout::kCellPad - kMargin) * kScale
        );

        const int right = static_cast<int>(
            (layout::kFaceX + (cell + 1) * layout::kCellWidth - kMargin) * kScale
        );

        const int top = static_cast<int>((layout::kValueInkTop - kMargin) * kScale);
        const int bottom = static_cast<int>((layout::kValueInkBottom + kMargin) * kScale);

        if (right > image.width || bottom > image.height) {
            return {};
        }

        Ink ink(right - left, bottom - top);

        for (int y = 0; y < ink.height; y++) {
            for (int x = 0; x < ink.width; x++) {
                const uint8_t* bgrx = image.pixels + (top + y) * image.stride + 4 * (left + x);
                const int brightest = std::max({bgrx[0], bgrx[1], bgrx[2]});
                ink.on[static_cast<size_t>(y) * ink.width + x] = brightest > kInkLevel;
            }
        }

        const double digitHeight = (layout::kValueInkBottom - layout::kValueInkTop) * kScale;
        std::string text;

        for (const Box& box : GlyphsOf(ink)) {
            if (box.Height() < kDashHeight * digitHeight) {
                text += '-';
            } else if (box.Height() < kUnitHeight * digitHeight) {
                text += '%';
            } else {
                text += digits.Read(ink, box);
            }
        }

        return text;
    }

    // What the overlay shows in `image`, `t` seconds into the recording.
    DrawnReading ReadCells(const RecordedImage& image, double t, const Digits& digits) {
        DrawnReading reading;
        reading.t = t;
        reading.drawn = true;

        for (int i = 0; i < DrawnReading::kCells; i++) {
            reading.text[i] = ReadCell(image, digits, i);
            reading.drawn = reading.drawn && !reading.text[i].empty();
        }

        return reading;
    }

}

std::string TextOf(const DrawnReading& reading) {
    char time[16];
    snprintf(time, sizeof(time), "%.1f s: ", reading.t);

    return time + reading.text[DrawnReading::kFps] + " FPS, " + reading.text[DrawnReading::kGpu] + " GPU HR, "
           + reading.text[DrawnReading::kCpu] + " CPU HR";
}

bool ReadDrawn(
    const std::filesystem::path& recording,
    double perSecond,
    std::vector<DrawnReading>* readings,
    std::string* error
) {
    const Digits digits;
    double next = 0;

    return ForEachImage(
        recording,
        [&](const RecordedImage& image, double t) {
            if (t >= next) {
                next += 1 / perSecond;
                readings->push_back(ReadCells(image, t, digits));
            }
        },
        error
    );
}
