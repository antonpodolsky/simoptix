// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// Telemetry: the game's telemetry as the overlays and race auto-record read it, in either plugin, already
// matched to the view: Shown() is the moment of the game the view shows (VR Mirror's view runs
// behind the game), and every read is as of such a moment, so readers never deal with the delay.
//
// Each thing that needs telemetry (a G-meter on screen, race auto-record switched on) holds it with
// Acquire and Release, with the kinds of data that it reads (telemetry_data.h); while anything in the OBS
// process does, one reader (telemetry_reader.h) reads whichever registered game runs (game_registry.h)
// into the telemetry area both plugins share (telemetry_area.h), and computes the kinds that at least one
// user reads. Readers name no game, and compute nothing from the telemetry themselves.
//
// Acquire and Release: OBS's graphics or UI thread. Shutdown: obs_module_unload. The rest: any thread,
// and never waits.
#pragma once

#include <cstddef>

#include "shared/telemetry/telemetry_data.h"
#include "shared/telemetry/telemetry_model.h"
#include "shared/telemetry/telemetry_ring.h"

class Telemetry {
public:
    static constexpr size_t kRing = size_t(TelemetryRing::kSize);

    // Acquire counts the caller as a user that reads the kinds of data in `needs`, and starts the reader if
    // no plugin runs it. Release, with the same `needs`, takes the count back; after the last Release in
    // either plugin the reader stops by itself. Neither waits for the reader's thread. The reader computes
    // a kind, or writes the game's full telemetry (kTelemetryFullFile), only while at least one user reads
    // it, in whichever plugin the reader runs.
    static void Acquire(TelemetryNeeds needs);
    static void Release(TelemetryNeeds needs);
    // Counts the caller as a telemetry user with Debug on (`on` true) or not (false). A user calls it with
    // true before Acquire if its Debug setting is on, again whenever its Debug setting changes, and with
    // false before Release. The reader thread, in either plugin, writes its log lines only while at least
    // one user has Debug on.
    static void SetDebug(bool on);
    // This plugin is unloading: stops its reader if it runs (the other plugin then takes over).
    static void Shutdown();

    // The moment of the game the view shows, in performance-counter seconds: now, less the view's
    // delay (0 without VR Mirror's view on screen). Never goes back (shown_moment.h). Read it once per
    // frame or step and pass it to the reads below, so they all describe the same moment.
    static double Shown();

    // The car's data after `since` and up to `at` (performance-counter seconds), oldest first, into `out`
    // (room for `max`; kRing holds them all). Returns how many. A sample has a computed kind
    // (CarData::computed) only if a user read that kind when the reader got the sample.
    static size_t Since(double since, double at, CarData* out, size_t max);
    // The session as of `at`: the newest update at or before it. `connected` false, and the rest zero, if
    // there is none (no game read yet).
    static SessionState SessionAt(double at);
};
