// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// OpenXrSceneCheck: whether the game draws its scene in its own D3D11 immediate context, judged by how many
// primitives its frames draw there. Some games hand their images over with Direct3D 11, but draw them with
// another graphics API or on another device. A hand-over draws a few primitives at most, and a scene draws
// many more. Once one frame of the session has drawn a scene, the answer stays yes, and nothing more needs
// counting.
//
// Plain logic: it knows nothing of D3D, OpenXR or the log. One thread at a time.
#pragma once

#include <cstdint>

class OpenXrSceneCheck {
public:
    // The fewest primitives of a frame that draws a scene. Measured: 0 in a game that only hands its images
    // over, and 7303 in an early frame of a game that draws here (.agents\skills\dev\findings\openxr.md,
    // "Timing the game's frames").
    static constexpr uint64_t kScenePrimitives = 1000;

    // What a frame's count changed, for the log.
    enum class Change {
        kNone,
        kFirstWithoutScene,  // the session's first frame counted has no scene
        kSceneDrawn,         // the first frame with a scene
    };

    // A new session begins.
    void Reset() { *this = OpenXrSceneCheck(); }
    Change Judge(uint64_t primitives);
    bool HasDrawnScene() const { return sceneDrawn_; }

private:
    bool sceneDrawn_ = false;
    bool judged_ = false;  // a frame was counted
};
