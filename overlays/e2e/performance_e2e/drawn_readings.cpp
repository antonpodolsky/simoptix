// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "drawn_readings.h"

#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>

#include "shared/text_raster.h"

using Microsoft::WRL::ComPtr;

namespace {

    // The overlay's layout, in its design's pixels (overlays\performance\performance_theme.cpp): the cells,
    // and the top and bottom of the digits' ink. In OBS, a design pixel is 2/3 of a pixel
    // (performance_source.cpp).
    constexpr double kScale = kDrawnScale * 2 / 3;
    constexpr double kFaceX = 46, kCellWidth = 220.0 / DrawnReading::kCells, kCellPad = 10;
    constexpr double kDigitTop = 67, kDigitBottom = 81, kMargin = 1.5;
    constexpr float kDigitPx = 53;  // the font's size: 20 design pixels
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

        Ink(int w, int h) : width(w), height(h), on(static_cast<size_t>(w) * h, 0) {}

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

    // The part of the pixels in which the glyphs `a` and `b` agree, with `b` brought to `a`'s height and the
    // two set on the same middle.
    double Match(const Ink& a, const Box& boxA, const Ink& b, const Box& boxB) {
        const double scale = static_cast<double>(boxB.Height()) / boxA.Height();
        const int half = std::max(boxA.Width(), static_cast<int>(std::lround(boxB.Width() / scale))) / 2 + 1;
        const double middleA = (boxA.left + boxA.right) / 2.0, middleB = (boxB.left + boxB.right) / 2.0;
        int same = 0, all = 0;

        for (int y = 0; y < boxA.Height(); y++) {
            for (int x = -half; x < half; x++) {
                const int bx = static_cast<int>(std::floor(middleB + (x + 0.5) * scale));
                const int by = boxB.top + static_cast<int>((y + 0.5) * scale);
                const bool inA = a.At(static_cast<int>(std::floor(middleA + x + 0.5)), boxA.top + y);
                same += inA == b.At(bx, by);
                all++;
            }
        }

        return static_cast<double>(same) / all;
    }

    // The ten digits as the overlays' text code (shared\text_raster.h) draws them: in tabular figures, whose
    // 1 has another form than the font's usual 1.
    class Digits {
    public:
        Digits() {
            TextStyle style;
            style.weight = kSemiBold;
            style.size = kDigitPx;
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
                const double match = boxes_[i].Height() > 0 ? Match(ink, box, inks_[i], boxes_[i]) : 0;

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

    // One decoded image: 32-bit BGRX rows from the top, `stride` bytes apart.
    struct Image {
        const uint8_t* pixels = nullptr;
        LONG stride = 0;
        int width = 0, height = 0;
    };

    std::string ReadCell(const Image& image, const Digits& digits, int cell) {
        const int left = static_cast<int>((kFaceX + cell * kCellWidth + kCellPad - kMargin) * kScale);
        const int right = static_cast<int>((kFaceX + (cell + 1) * kCellWidth - kMargin) * kScale);
        const int top = static_cast<int>((kDigitTop - kMargin) * kScale);
        const int bottom = static_cast<int>((kDigitBottom + kMargin) * kScale);

        if (right > image.width || bottom > image.height) {
            return {};
        }

        Ink ink(right - left, bottom - top);

        for (int y = 0; y < ink.height; y++) {
            for (int x = 0; x < ink.width; x++) {
                const uint8_t* p = image.pixels + (top + y) * image.stride + 4 * (left + x);
                ink.on[static_cast<size_t>(y) * ink.width + x] = std::max({p[0], p[1], p[2]}) > kInkLevel;
            }
        }

        const double digitHeight = (kDigitBottom - kDigitTop) * kScale;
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

    // Media Foundation for as long as an object of this lives.
    struct MediaFoundation {
        bool started = SUCCEEDED(MFStartup(MF_VERSION, MFSTARTUP_LITE));

        ~MediaFoundation() {
            if (started) {
                MFShutdown();
            }
        }
    };

    // Opens the recording's video, decoded to BGRX.
    bool OpenVideo(
        const std::filesystem::path& recording,
        ComPtr<IMFSourceReader>* reader,
        Image* image,
        std::string* error
    ) {
        constexpr DWORD kVideo = static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM);
        ComPtr<IMFAttributes> attributes;
        ComPtr<IMFMediaType> wanted, got;
        UINT32 width = 0, height = 0;

        const bool opened = SUCCEEDED(MFCreateAttributes(&attributes, 1))
                            && SUCCEEDED(
                                attributes->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE)
                            )
                            && SUCCEEDED(MFCreateSourceReaderFromURL(
                                recording.c_str(),
                                attributes.Get(),
                                reader->ReleaseAndGetAddressOf()
                            ));

        if (!opened) {
            *error = "Windows can't open " + recording.string();
            return false;
        }

        const bool set = SUCCEEDED(MFCreateMediaType(&wanted))
                         && SUCCEEDED(wanted->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video))
                         && SUCCEEDED(wanted->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32))
                         && SUCCEEDED((*reader)->SetCurrentMediaType(kVideo, nullptr, wanted.Get()))
                         && SUCCEEDED((*reader)->GetCurrentMediaType(kVideo, &got))
                         && SUCCEEDED(MFGetAttributeSize(got.Get(), MF_MT_FRAME_SIZE, &width, &height));

        if (!set) {
            *error = "Windows can't decode " + recording.string();
            return false;
        }

        UINT32 stride = 0;  // a signed number in an unsigned field

        if (FAILED(got->GetUINT32(MF_MT_DEFAULT_STRIDE, &stride)) || static_cast<LONG>(stride) <= 0) {
            *error = "Windows decodes " + recording.string() + " from the bottom up";
            return false;
        }

        image->stride = static_cast<LONG>(stride);
        image->width = static_cast<int>(width), image->height = static_cast<int>(height);
        return true;
    }

    // Decodes the recording, and calls `see` with each image and its time. False, with the reason, if
    // Windows can't decode it.
    bool ForEachImage(
        const std::filesystem::path& recording,
        const std::function<void(const Image&, double)>& see,
        std::string* error
    ) {
        const MediaFoundation mf;
        ComPtr<IMFSourceReader> reader;
        Image image;

        if (!mf.started || !OpenVideo(recording, &reader, &image, error)) {
            return false;
        }

        while (true) {
            DWORD flags = 0;
            LONGLONG time = 0;
            ComPtr<IMFSample> sample;

            if (FAILED(reader->ReadSample(
                    static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM),
                    0,
                    nullptr,
                    &flags,
                    &time,
                    &sample
                ))) {
                *error = "Windows stopped decoding " + recording.string();
                return false;
            }

            if (flags & MF_SOURCE_READERF_ENDOFSTREAM) {
                return true;
            }

            if (!sample) {
                continue;  // a gap in the stream
            }

            ComPtr<IMFMediaBuffer> buffer;
            BYTE* pixels = nullptr;
            DWORD bytes = 0;

            if (FAILED(sample->ConvertToContiguousBuffer(&buffer))
                || FAILED(buffer->Lock(&pixels, nullptr, &bytes))) {
                *error = "Windows can't read an image of " + recording.string();
                return false;
            }

            const bool whole = bytes >= static_cast<DWORD>(image.stride) * image.height;

            if (whole) {
                image.pixels = pixels;
                see(image, static_cast<double>(time) * 1e-7);
            }

            buffer->Unlock();

            if (!whole) {
                *error = "Windows gave a part of an image of " + recording.string();
                return false;
            }
        }
    }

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
        [&](const Image& image, double t) {
            if (t < next) {
                return;
            }

            next += 1 / perSecond;
            DrawnReading reading;
            reading.t = t;
            reading.drawn = true;

            for (int i = 0; i < DrawnReading::kCells; i++) {
                reading.text[i] = ReadCell(image, digits, i);
                reading.drawn = reading.drawn && !reading.text[i].empty();
            }

            readings->push_back(reading);
        },
        error
    );
}
