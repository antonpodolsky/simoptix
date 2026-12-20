// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// Logging for the shared core. The host decides where messages go (console, OBS log).
//
// A host can set a log gate for each thread: a pointer to an atomic flag, stored in a thread-local variable.
// While the flag is false, CoreLog discards the thread's lines. In the OBS plugins the flag is the Debug
// setting of the source the thread works for, so a source logs only while it has Debug on. A thread without
// a gate logs every line, which is what the mirror app, e2e and the tools do. Failures go through
// CoreLogError, which logs even while the flag is false, so a user without Debug still has something to
// report.
#pragma once

#include <atomic>

using CoreLogFn = void (*)(const char* message);

// nullptr (the default) prints to stdout.
void SetCoreLog(CoreLogFn fn);
// Sets where CoreLogError's lines go, for a host that handles failures separately from its other lines.
// The OBS plugins write them to OBS's log as warnings, and the OpenXR layer writes them even while no
// reader has Debug on. nullptr (the default) sends them to the same function as CoreLog's.
void SetCoreLogError(CoreLogFn fn);

// Logs a printf-style line and adds a trailing newline if it is missing. Discards the line while this
// thread's gate flag is false.
void CoreLog(const char* fmt, ...);
// Logs a failure the same way, even while this thread's gate flag is false.
void CoreLogError(const char* fmt, ...);

// Returns whether CoreLog writes this thread's lines now: true if the thread has no gate or its flag is
// true.
bool CoreLogWanted();

// Returns this thread's gate flag, or null if it has none. A thread that starts another thread passes the
// flag to it, so that the new thread logs according to the same flag (ScopedLogGate).
const std::atomic<bool>* CurrentLogGate();

// Sets this thread's gate flag to `wanted` for the object's lifetime, and restores the previous flag in its
// destructor. A null `wanted` removes the gate.
class ScopedLogGate {
public:
    explicit ScopedLogGate(const std::atomic<bool>* wanted);
    ~ScopedLogGate();
    ScopedLogGate(const ScopedLogGate&) = delete;
    ScopedLogGate& operator=(const ScopedLogGate&) = delete;

private:
    const std::atomic<bool>* previous_;
};
