// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The LMU of the tests that run OBS: the fake LMU (src\shared\telemetry\games\lmu\fake\lmu_fake.exe), which
// publishes a race, or the corner scripts and laps, on LMU's telemetry interface. Knows nothing about what
// the plugins do with it.
#pragma once

#include <string>

#include "shared/unique_handle.h"

// Whether this build made the fake LMU: it needs LMU's headers. An lmu_fake.exe that an earlier build made
// doesn't count, because without LMU's headers the plugins of this build read no game.
bool IsFakeLmuBuilt();

// Why a test that needs the fake LMU is skipped without it.
constexpr const char*
    kFakeLmuNotBuilt = "the fake LMU (lmu_fake.exe) isn't built: LMU's headers were not found";

// A running lmu_fake.exe. It owns the process: destroying it ends the fake LMU.
class FakeLmuProcess {
public:
    FakeLmuProcess() = default;
    FakeLmuProcess(const FakeLmuProcess&) = delete;
    FakeLmuProcess& operator=(const FakeLmuProcess&) = delete;
    ~FakeLmuProcess() { Stop(); }

    // Starts lmu_fake.exe with `options`, its command line (lmu_fake.cpp). False, with the reason, if it
    // didn't start, or ended at once because LMU's interface is already there.
    bool Launch(const std::wstring& options, std::string* error);
    // Does nothing when none runs.
    void Stop();

private:
    UniqueHandle process_;
};
