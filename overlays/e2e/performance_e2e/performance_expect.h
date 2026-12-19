// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The expectations of the performance overlay test: each one checks one thing in what the overlay showed
// during a run (performance_run.h). Knows nothing about starting OBS or the fake games.
#pragma once

#include "performance_run.h"

// A game's numbers are its frame rate, its CPU headroom, and its GPU headroom, which is -- for a game that
// draws no scene.
void ExpectOlderGameShown(const OverlayRun& run);
void ExpectNewerGameShown(const OverlayRun& run);

// For about a second, the overlay can show neither game's numbers. The older game's don't come back then.
void ExpectOlderGameNotBack(const OverlayRun& run);

void ExpectQuickChangeToNewerGame(const OverlayRun& run);

// Also while the older game closes.
void ExpectOnlyNewerGameOnceShown(const OverlayRun& run);

void ExpectNewerGameShownUntilItsEnd(const OverlayRun& run);

// With no game left, each cell shows --.
void ExpectNoNumbersWithoutGame(const OverlayRun& run);
