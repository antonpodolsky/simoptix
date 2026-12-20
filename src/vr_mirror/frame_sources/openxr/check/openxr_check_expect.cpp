// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "openxr_check_expect.h"

#include <regex>

using openxr_share::EyeName;

namespace {

    // Frames before the performance reading must be known: the layer starts timing at the reader's first
    // sign, and a reading comes once a second (three seconds at 90 Hz).
    constexpr int kPerformanceFrames = 270;

    // What the layer logs only on a failure (CoreLogError's lines in src\vr_mirror\frame_sources\openxr\).
    constexpr const char* kLayerErrors[] = {
        " failed: ",
        "not created",
        "not made",
        "not mapped",
        "not tracked",
        "no frames for VR Mirror",
        "no performance overlay",
        "stopped by an unexpected error",
        "handshake refused",
        "the loader passed layer",
    };

    int LinesMatching(const GameResult& game, const char* pattern) {
        const std::regex regex(pattern);
        int count = 0;

        for (const std::string& line : game.log) {
            count += std::regex_search(line, regex) ? 1 : 0;
        }

        return count;
    }

    bool HasLine(const GameResult& game, const char* pattern) {
        return LinesMatching(game, pattern) > 0;
    }

    bool IsError(const std::string& line) {
        for (const char* error : kLayerErrors) {
            if (line.find(error) != std::string::npos) {
                return true;
            }
        }

        return false;
    }

}

void ExpectRecordsAsSubmitted(const GameResult& game) {
    EXPECT_GT(game.copies.records, 0) << "no frame record was read";
    EXPECT_EQ(game.copies.recordsWrong, 0) << "frame records that don't match what was submitted";
    EXPECT_EQ(game.copies.recordsLost, 0) << "frame records were lost";
}

void ExpectImagesOfTheirFrames(const GameResult& game, int eye) {
    if (!game.copies.imagesCompared) {
        return;
    }

    const EyeResults& images = game.copies.eyes[eye];

    EXPECT_EQ(images.wrong, 0) << "images of the " << EyeName(eye)
                               << " eye that don't show their frame and eye";

    EXPECT_GT(images.right, 0) << "no image of the " << EyeName(eye) << " eye shows its frame and eye";

    EXPECT_GE(images.copied, 0.9 * static_cast<double>(images.framesSinceFirst))
        << "too few frames of the " << EyeName(eye) << " eye copied, of " << images.framesSinceFirst
        << " since the first copy";
}

void ExpectClockMatchesRuntime(const GameResult& game) {
    ASSERT_TRUE(game.copies.canCompareClock)
        << "the instance has no " << kXrTimeConversionExtension << " (the layer should have added it)";

    EXPECT_GT(game.copies.clockReadings, 0) << "the layer's clock was not read";

    EXPECT_LE(game.copies.clockWorstNs, int64_t{100000})
        << "the worst clock reading is too far from the runtime's own conversion (ns)";
}

void ExpectPerformanceKnown(const GameResult& game) {
    if (game.framesEnded < kPerformanceFrames) {
        return;
    }

    const PerformanceReading& r = game.performance;
    EXPECT_TRUE(r.known) << "performance: no reading";
    EXPECT_GT(r.fps, 0) << "performance: the frame rate is not known";
    EXPECT_GT(r.targetFps, 0) << "performance: the target is not known";
    EXPECT_TRUE(r.cpuKnown) << "performance: the CPU time is not known";
    EXPECT_TRUE(r.gpuKnown) << "performance: the GPU time is not known";
}

void ExpectSessionLogged(const GameResult& game) {
    EXPECT_TRUE(HasLine(game, "  runtime: ")) << "the layer's log has no line of the runtime";

    EXPECT_TRUE(HasLine(game, "  XR_KHR_win32_convert_performance_counter_time: "))
        << "the layer's log has no line of the time conversion";

    EXPECT_TRUE(HasLine(game, "  session [0-9a-f]+ created: graphics D3D11"))
        << "the layer's log has no line of the session";

    EXPECT_TRUE(HasLine(game, "  session [0-9a-f]+ began: "))
        << "the layer's log has no line of the session's start";
}

void ExpectFrameLayoutLogged(const GameResult& game) {
    EXPECT_GE(LinesMatching(game, "  swapchain [0-9a-f]+: \\d+x\\d+"), 2)
        << "the layer's log has not the lines of both swapchains";

    EXPECT_TRUE(HasLine(game, "  layer 0: projection, flags 0x[0-9a-f]+, 2 view"))
        << "the layer's log has no line of the frame layout";

    EXPECT_TRUE(HasLine(game, "  view 1: swapchain "))
        << "the layer's log has no line of the frame layout's second view";
}

void ExpectFrameSourceLogged(const GameResult& game) {
    EXPECT_TRUE(HasLine(game, "  frame source: shared memory ready"))
        << "the layer's log has no line of the frame source's shared memory";

    EXPECT_TRUE(HasLine(game, "  frame source: 3 shared textures of the left eye"))
        << "the layer's log has no line of the left eye's textures";

    EXPECT_TRUE(HasLine(game, "  frame source: 3 shared textures of the right eye"))
        << "the layer's log has no line of the right eye's textures";
}

void ExpectNoErrorLogged(const GameResult& game) {
    std::string errors;

    for (const std::string& line : game.log) {
        errors += IsError(line) ? "\n  " + line : "";
    }

    EXPECT_EQ(errors, "") << "the layer's log has errors";
}
