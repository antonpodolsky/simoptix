// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// SpeechClient: speaks lines through the speech program (overlays\speech\, simoptix_speech.exe), which it
// starts and ends, and gives each line on its standard input. The program plays on Windows' default audio
// device. Thus the driver hears it, and OBS's recording has it only if OBS captures that device. The program
// runs on threads of this client, so the thread that gives a line never waits for it. A new line cuts off the
// line that the program is still speaking, because the older line is about an older pass.
//
// Windows ends the program with this process, however this process ends (a job object). What the program
// reports goes to the log (speech_main.cpp lists it).
//
// An adapter: it decides nothing about what to say, and knows nothing of OBS.
#pragma once

#include <windows.h>

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>

#include "shared/unique_handle.h"

class SpeechClient {
public:
    SpeechClient() = default;
    SpeechClient(const SpeechClient&) = delete;
    SpeechClient& operator=(const SpeechClient&) = delete;
    ~SpeechClient() { Stop(); }

    // Starts the program at the path `program` with `voice`, a name that it knows. Does nothing while the
    // program runs with that voice. With another voice, or after the program ended by itself, it starts the
    // program again. The client's threads use `logGate` as their log gate flag (shared\log.h).
    void Start(const std::wstring& program, const std::string& voice, const std::atomic<bool>* logGate);
    // Ends the program, and waits for its end: 2 s at most. Safe to call more than once.
    void Stop();

    // Speaks `line` (UTF-8, without line breaks) in place of the line before it. It never waits: false, and
    // the line is dropped, while the program isn't ready to speak, or another thread holds the lock.
    bool Say(const char* line);

private:
    // The program, and this end of its standard input and output.
    struct Program {
        UniqueHandle job;
        UniqueHandle process;
        UniqueHandle input;
        UniqueHandle output;
    };

    static bool Launch(const std::wstring& path, const std::string& voice, Program* out);

    void Run(const std::wstring& path, const std::string& voice, const std::atomic<bool>* logGate);
    void WriteLines(HANDLE input);
    void ReadReports(HANDLE output);
    void Report(const std::string& report);

    std::mutex mutex_;  // held briefly, for the members below up to failed_
    std::condition_variable wake_;
    bool stop_ = false;
    bool ended_ = false;  // the program doesn't run, or no longer reports
    bool ready_ = false;  // the program has its voice
    bool hasLine_ = false;
    std::string line_;
    bool failed_ = false;  // the program reported an error: its report thread, then Run after the join
    std::string voice_;    // Start and Stop, which the caller calls on one thread
    std::thread thread_;   // as voice_
};
