// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "openxr_check_log.h"

#include <windows.h>
#include <gtest/gtest.h>

#include <fstream>
#include <regex>
#include <vector>

#include "shared/local_files.h"

namespace {

    // What the layer logs only on a failure (CoreLogError's lines in vr_mirror\frame_sources\openxr\).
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

}

std::wstring NewestLayerLog() {
    wchar_t path[MAX_PATH] = L"";

    return NewestLocalFile(LocalFileKind::kLayerLog, path, MAX_PATH) ? path : L"";
}

void CheckLayerLog(const std::wstring& path) {
    std::ifstream file(path);
    std::vector<std::string> lines;

    for (std::string line; std::getline(file, line);) {
        lines.push_back(line);
    }

    const auto count = [&](const std::regex& pattern) {
        int n = 0;

        for (const std::string& line : lines) {
            n += std::regex_search(line, pattern) ? 1 : 0;
        }

        return n;
    };

    const auto has = [&](const char* pattern) { return count(std::regex(pattern)) > 0; };
    EXPECT_TRUE(has("  runtime: ")) << "the layer's log has no line of the runtime";

    EXPECT_TRUE(has("  XR_KHR_win32_convert_performance_counter_time: "))
        << "the layer's log has no line of the time conversion";

    EXPECT_TRUE(has("  session [0-9a-f]+ created: graphics D3D11"))
        << "the layer's log has no line of the session";

    EXPECT_TRUE(has("  session [0-9a-f]+ began: ")) << "the layer's log has no line of the session's start";

    EXPECT_GE(count(std::regex("  swapchain [0-9a-f]+: \\d+x\\d+")), 2)
        << "the layer's log has not the lines of both swapchains";

    EXPECT_TRUE(has("  layer 0: projection, flags 0x[0-9a-f]+, 2 view"))
        << "the layer's log has no line of the frame layout";

    EXPECT_TRUE(has("  view 1: swapchain "))
        << "the layer's log has no line of the frame layout's second view";

    EXPECT_TRUE(has("  frame source: shared memory ready"))
        << "the layer's log has no line of the frame source's shared memory";

    EXPECT_TRUE(has("  frame source: 3 shared textures of the left eye"))
        << "the layer's log has no line of the left eye's textures";

    EXPECT_TRUE(has("  frame source: 3 shared textures of the right eye"))
        << "the layer's log has no line of the right eye's textures";

    std::string errors;

    for (const std::string& line : lines) {
        for (const char* error : kLayerErrors) {
            if (line.find(error) != std::string::npos) {
                errors += "\n  " + line;
                break;
            }
        }
    }

    EXPECT_TRUE(errors.empty()) << "the layer's log has errors:" << errors;
}
