// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "openxr_scene_check.h"

OpenXrSceneCheck::Change OpenXrSceneCheck::Judge(uint64_t primitives) {
    const bool first = !judged_;
    judged_ = true;

    if (sceneDrawn_) {
        return Change::kNone;
    }

    if (primitives >= kScenePrimitives) {
        sceneDrawn_ = true;
        return Change::kSceneDrawn;
    }

    return first ? Change::kFirstWithoutScene : Change::kNone;
}
