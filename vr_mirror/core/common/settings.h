// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// VR Mirror's settings, shared by every host. Hosts load, save and show them by walking
// VisitSettings, so a setting added here appears everywhere with the same key.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdio>

struct MirrorSettings {
    // The values of `smoothing`. Scenes saved with the dropped 3, a second behind, read as Look-ahead.
    static constexpr int kSmoothingOff = 0;
    static constexpr int kSmoothingInstant = 1;
    static constexpr int kSmoothingLookahead = 2;

    // How the view follows the head (vr_mirror\core\pipeline\4_smoothing\): off (the headset's view as
    // it is), Instant (a filter, no delay) or Look-ahead (the view runs half a second behind the game,
    // and the smoothing sees that far ahead).
    int smoothing = kSmoothingLookahead;
    // How strong the smoothing is: 1 each smoothing's own tuning, above 1 calmer (the view follows the head
    // less closely), below 1 closer (Smoothing::SetStrength).
    float strength = 1;
    float zoom = 1.5f;  // crop factor; the spare image around the view is how far it may trail the head
    // The drawn pose stage's method (vr_mirror\core\pipeline\2_drawn_pose\): 0 off, every frame keeps
    // the slot its arrival timing assigns it; 1 the slot check: judge from small images whether each game
    // frame was rendered for an earlier slot than its arrival says (the game had frames queued); 2 the
    // slot check plus the cockpit correction: while frames arrive irregularly, each frame's pose is also
    // corrected by how far its fixed cockpit moved against the frame before.
    int drawnPose = 1;
};

// The view is stabilized at all (Instant or Look-ahead).
inline bool Stabilizes(const MirrorSettings& s) {
    return s.smoothing > MirrorSettings::kSmoothingOff;
}

// Calls f(key, value&) for every setting; value is an int& or float&.
template <class F>
void VisitSettings(MirrorSettings& s, F&& f) {
    f("smoothing", s.smoothing);
    f("smoothing_strength", s.strength);
    f("zoom", s.zoom);
    f("drawn_pose", s.drawnPose);
}

// Writes every setting as "key=value", separated by spaces ("smoothing=2 zoom=1.32 drawn_pose=1"), for the
// log, the frame trace and the file beside a recording. Text that doesn't fit in `size` is cut off.
inline void DescribeSettings(MirrorSettings s, char* text, size_t size) {
    size_t used = 0;
    text[0] = 0;

    VisitSettings(s, [&](const char* key, auto& value) {
        if (used + 1 < size) {
            const int n = std::snprintf(
                text + used,
                size - used,
                "%s%s=%g",
                used ? " " : "",
                key,
                static_cast<double>(value)
            );
            used = n > 0 ? std::min(size - 1, used + static_cast<size_t>(n)) : used;
        }
    });
}
