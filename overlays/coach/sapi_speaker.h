// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// SapiSpeaker: speaks lines with Windows' speech (SAPI), in Windows' default voice, on Windows' default
// audio device. Thus the driver hears it, and OBS's recording has it only if OBS captures that device. It
// speaks on a thread of its own, so the thread that gives it a line never waits for the speech. A new line
// cuts off the line that it is still speaking, because the older line is about an older pass.
//
// An adapter: it decides nothing about what to say, and knows nothing of OBS.
#pragma once

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

class SapiSpeaker {
public:
    SapiSpeaker() = default;
    SapiSpeaker(const SapiSpeaker&) = delete;
    SapiSpeaker& operator=(const SapiSpeaker&) = delete;
    ~SapiSpeaker() { Stop(); }

    // Starts the thread if it isn't running. The thread uses `logGate` as its log gate flag (shared\log.h).
    void Start(const std::atomic<bool>* logGate);
    // Stops the speech and joins the thread. Safe to call more than once.
    void Stop();

    // Speaks `line` (UTF-8) in place of the line before it. It never waits: false, and the line is dropped,
    // while the thread isn't running, holds the lock, or has no Windows speech.
    bool Say(const char* line);

private:
    void Run();

    std::mutex mutex_;  // held briefly, for the members below up to thread_
    std::condition_variable wake_;
    bool running_ = false;  // Start and Stop, and Run when it has no Windows speech
    bool stop_ = false;
    bool hasLine_ = false;
    char line_[256] = {};
    std::thread thread_;  // Start and Stop, which the caller calls on one thread
};
