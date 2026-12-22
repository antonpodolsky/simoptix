// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// WasapiPlayer: plays one line of speech at a time on Windows' default output device, in WASAPI's shared
// mode. The line's samples come in pieces while it plays. It opens the device for each line, so it follows a
// change of the default device, and holds no device while nothing plays. Windows converts the samples to the
// device's format. It plays on a thread of its own.
//
// An adapter: it knows nothing about the speech or where the lines come from.
#pragma once

#include <condition_variable>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

struct IAudioClient;
struct IAudioRenderClient;

class WasapiPlayer {
public:
    // What the player reports, on its thread.
    struct Reports {
        // `line`: the line's number, from 1.
        std::function<void(unsigned line)> started;            // the device got the line's first samples
        std::function<void(unsigned line, bool whole)> ended;  // the line has played, or was cut off
        std::function<void(const std::string& why)> failed;    // once until the device works again
    };

    WasapiPlayer() = default;
    WasapiPlayer(const WasapiPlayer&) = delete;
    WasapiPlayer& operator=(const WasapiPlayer&) = delete;
    ~WasapiPlayer() { Stop(); }

    void Start(Reports reports);
    // Cuts off the line and joins the thread. Safe to call more than once.
    void Stop();

    // Starts a new line, in place of the one before it, with mono samples at `sampleRate`.
    void Begin(int sampleRate);
    // Adds samples to the line. Does nothing after the line was cut off.
    void Add(const float* samples, size_t count);
    // The line has all of its samples.
    void End();
    // Cuts off the line that plays, if one does. Safe on any thread.
    void Cut();

private:
    // How Fill left the line.
    enum class Line { kPlays, kEnded, kCut };

    void Run();
    bool Play(unsigned line, int sampleRate, std::string* error);
    // Moves the samples that fit into the device's buffer. False if a WASAPI call failed.
    bool Fill(
        unsigned line,
        IAudioClient* client,
        IAudioRenderClient* render,
        unsigned bufferFrames,
        Line* state,
        std::string* error
    );
    bool IsCurrent(unsigned line) const { return active_ && line_ == line; }  // with mutex_ held

    Reports reports_;
    std::mutex mutex_;  // held briefly, for the members below up to thread_
    std::condition_variable wake_;
    bool stop_ = false;
    bool active_ = false;    // a line plays, or waits for its samples
    bool complete_ = false;  // End
    unsigned line_ = 0;      // the number of the line, from 1
    int sampleRate_ = 0;
    std::vector<float> samples_;
    size_t played_ = 0;   // the samples that the device has
    std::thread thread_;  // Start and Stop, which the caller calls on one thread
};
