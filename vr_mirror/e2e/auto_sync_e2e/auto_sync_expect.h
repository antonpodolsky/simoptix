// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The expectations of the auto sync test: each one checks one thing in the results of its runs
// (auto_sync_fixture.h). Knows nothing about starting OBS or the fake game.
#pragma once

#include "auto_sync_fixture.h"

void ExpectSoundFound(const MenuRunResult& result);

// Desktop Audio's saved sync offset is the view's delay plus auto sync's last correction, without the user
// sync offset.
void ExpectSyncOffsetSaved(const MenuRunResult& result);

// Without the plugin's shift, Desktop Audio's saved sync offset is the user sync offset.
void ExpectUserSyncOffsetKept(const MenuRunResult& result);

// Auto sync measured again after the game restarted, and settled where it did before.
void ExpectSameLagAfterRestart(const MenuRunResult& result);

// The lag measured moved by as much as the lag put in. The sound in a real recording has a lag of its own
// after its image, which isn't known exactly, so only the move between two runs can be checked.
void ExpectLagMovedAsPutIn(const MenuRunResult& from, const MenuRunResult& to);
