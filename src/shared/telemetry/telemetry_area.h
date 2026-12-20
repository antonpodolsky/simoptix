// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// TelemetryArea: the telemetry both plugins share, in one block of memory per OBS process
// ("Local\simoptix_telemetry_<pid>"): the game's recent updates (telemetry_ring.h), how many
// users need telemetry right now (a G-meter on screen, race auto-record switched on), how many of those
// users read each kind of data (telemetry_data.h), how many of them have Debug on, which plugin runs the
// one reader that fills it (telemetry_reader.h), and the count of driving sessions and the state of the
// analyses (analyses\car_analyses.h), which carry on when the reader moves from one plugin to the other.
// The reader computes a kind of data, or writes the full
// telemetry, only while at least one user reads that kind, and it writes its log lines only while at
// least one user has Debug on. The first plugin to ask creates it (zeroed), the other opens the same
// block; a plugin installed alone has it to itself.
//
// Each plugin compiles its own copy of this code, so the block may be read by a build other than the one
// that made it: it starts with a version and its size, and a plugin that finds another version or size
// uses a block of its own instead (it then reads the game itself, as if installed alone) and logs that.
// Bump kVersion whenever this struct, the ring, the telemetry model or the telemetry data changes.
//
// Any thread: only atomics are shared between threads; `sessions` and `analyses` belong to the reader's
// thread, whichever plugin runs it. The reader's place (`reader`) passes them on: a reader lets go of it
// only after its last step, and the next one takes it before its first.
#pragma once

#include <windows.h>

#include <atomic>
#include <cstdint>
#include <type_traits>

#include "shared/telemetry/analyses/car_analyses.h"
#include "shared/telemetry/session_count.h"
#include "shared/telemetry/telemetry_data.h"
#include "shared/telemetry/telemetry_ring.h"

struct TelemetryArea {
    static constexpr uint32_t kVersion = 10;

    std::atomic<uint32_t> version;    // kVersion once set up
    std::atomic<uint32_t> size;       // sizeof(TelemetryArea) once set up
    std::atomic<int32_t> users;       // the users in the process that need telemetry now, in either plugin
    std::atomic<int32_t> debugUsers;  // the users with Debug on (Telemetry::SetDebug)
    // For each kind of data, the users that read it (Telemetry::Acquire): index i counts the bit 1 << i.
    std::atomic<int32_t> dataUsers[kTelemetryDataKinds];
    std::atomic<int64_t> reader;  // which plugin's reader runs (its token, telemetry_reader.cpp); 0: none
    // The moment the view showed at the last read, in either plugin (performance-counter seconds,
    // shown_moment.h; 0: none yet): kept here so it never goes back, whichever plugin reads.
    std::atomic<double> shown;
    SessionCount sessions;  // the reader's thread, whichever plugin it runs in
    // The data computed from the car's samples, for every user of both plugins (the reader's thread). It
    // keeps its state while no game is connected, so the highest values of a driving session outlast a
    // short disconnection, and while the reader moves to the other plugin. All zero is its start.
    CarAnalyses analyses;
    TelemetryRing ring;
};

static_assert(std::atomic<double>::is_always_lock_free, "the area is shared between DLLs: lock-free only");
static_assert(std::is_trivially_copyable_v<CarAnalyses>, "the area is shared between DLLs: plain data only");

// The kinds of data that at least one user reads now.
TelemetryNeeds NeededData(const TelemetryArea* a);

// The process's area. Never null, never freed.
TelemetryArea* TheTelemetryArea();

// Wakes the reader while it waits for a game (auto-reset; one per area). Never null.
HANDLE TelemetryWakeEvent();
