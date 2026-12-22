// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/telemetry/telemetry.h"

#include "shared/program_delay.h"
#include "shared/telemetry/qpc_clock.h"
#include "shared/telemetry/shown_moment.h"
#include "shared/telemetry/telemetry_area.h"
#include "shared/telemetry/telemetry_reader.h"

namespace {

    // Reading is also where a plugin notices that the reader has gone (the other plugin unloaded) while
    // something still needs telemetry, and takes it over.
    TelemetryArea* ForReading() {
        TelemetryReader::Ensure(false);
        return TheTelemetryArea();
    }

    // Counts one more user in `users` (`on` true), or one fewer, never below zero.
    void Count(std::atomic<int32_t>* users, bool on) {
        if (on) {
            users->fetch_add(1);

            return;
        }

        int32_t n = users->load();
        while (n > 0 && !users->compare_exchange_weak(n, n - 1)) {
        }
    }

    // Counts one more user (`on` true), or one fewer, of each kind of data in `needs`.
    void CountData(TelemetryArea* a, TelemetryNeeds needs, bool on) {
        for (int i = 0; i < kTelemetryDataKinds; i++) {
            if (needs & (1u << i)) {
                Count(&a->dataUsers[i], on);
            }
        }
    }

}

// The kinds are counted before the user, so that the reader that Acquire starts computes them from its
// first pass.
void Telemetry::Acquire(TelemetryNeeds needs) {
    TelemetryArea* a = TheTelemetryArea();
    CountData(a, needs, true);
    a->users.fetch_add(1);
    TelemetryReader::Ensure(true);
}

void Telemetry::Release(TelemetryNeeds needs) {
    CountData(TheTelemetryArea(), needs, false);

    std::atomic<int32_t>& users = TheTelemetryArea()->users;
    int32_t n = users.load();
    while (n > 0 && !users.compare_exchange_weak(n, n - 1)) {
    }

    if (n == 1) {
        TelemetryReader::Wake();  // that was the last: the reader stops
    }
}

void Telemetry::SetDebug(bool on) {
    Count(&TheTelemetryArea()->debugUsers, on);
}

void Telemetry::Shutdown() {
    TelemetryReader::Shutdown();
}

double Telemetry::Shown() {
    std::atomic<double>& shown = TheTelemetryArea()->shown;
    const double now = QpcNow(), delay = ProgramDelay();
    double last = shown.load();
    double moment = ShownMoment(now, delay, last);
    while (moment > last && !shown.compare_exchange_weak(last, moment)) {
        moment = ShownMoment(now, delay, last);
    }

    return moment;
}

size_t Telemetry::Since(double since, double at, CarData* out, size_t max) {
    return RingSince(&ForReading()->ring, since, at, out, max);
}

SessionState Telemetry::SessionAt(double at) {
    SessionState s;
    RingSessionAt(&ForReading()->ring, at, &s);
    return s;
}
