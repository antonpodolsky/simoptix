// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The local files test's LMU: the fake LMU (shared\telemetry\games\lmu\fake\lmu_fake.exe), which publishes a
// race on LMU's telemetry interface. Knows nothing about what the plugins do with it.
#pragma once

#include <string>

#include "shared/unique_handle.h"

// Whether the build found LMU's headers, and so built the fake LMU and the plugins' reading of LMU. An
// lmu_fake.exe that an earlier build left doesn't count: the plugins of this build read no game.
bool IsFakeLmuBuilt();

// A running lmu_fake.exe. It owns the process: destroying it ends the fake LMU.
class FakeLmuProcess {
public:
    FakeLmuProcess() = default;
    FakeLmuProcess(const FakeLmuProcess&) = delete;
    FakeLmuProcess& operator=(const FakeLmuProcess&) = delete;
    ~FakeLmuProcess() { Stop(); }

    // False, with the reason, if the fake LMU didn't start, or ended at once because LMU's interface is
    // already there.
    bool Launch(std::string* error);
    // Does nothing when none runs.
    void Stop();

private:
    UniqueHandle process_;
};
