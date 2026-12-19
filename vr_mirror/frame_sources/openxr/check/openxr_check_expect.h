// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The expectations of the OpenXR check: each one checks one thing that the layer must have published or
// logged in a run (openxr_check_fixture.h). Knows nothing about OpenXR calls.
#pragma once

#include "openxr_check_fixture.h"

// Each frame's record was read, and holds the display time, poses and fields of view that the game submitted.
void ExpectRecordsAsSubmitted(const GameResult& game);
// Nearly every frame's image of eye `eye` (0 left, 1 right) was copied, and each copy read back shows its own
// frame and eye. It checks nothing where the swapchains aren't R8G8B8A8.
void ExpectImagesOfTheirFrames(const GameResult& game, int eye);
// The layer's clock reading matches the runtime's own conversion.
void ExpectClockMatchesRuntime(const GameResult& game);
// The frame rate, the target, and both the CPU and the GPU time are known after the first seconds.
void ExpectPerformanceKnown(const GameResult& game);

// The layer's log.
void ExpectSessionLogged(const GameResult& game);
void ExpectFrameLayoutLogged(const GameResult& game);
void ExpectFrameSourceLogged(const GameResult& game);
void ExpectNoErrorLogged(const GameResult& game);
