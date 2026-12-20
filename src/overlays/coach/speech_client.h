// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// SpeechClient: speaks lines through the speech program (src\overlays\speech\, simoptix_speech.exe), which it
// starts and ends, and gives each line on its standard input. The program plays on Windows' default audio
// device. Thus the driver hears it, and OBS's recording has it only if OBS captures that device. A thread of
// this client starts the program, sends it the lines and waits for its end. So the thread that calls Start,
// Stop or Say, for example OBS's graphics thread, never waits for the program. Only the destructor does. A
// new line cuts off the line that the program is still speaking, because the older line is about an older
// pass.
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
    // The client's threads use `logGate` as their log gate flag (src\shared\log.h).
    explicit SpeechClient(const std::atomic<bool>* logGate) : logGate_(logGate) {}
    SpeechClient(const SpeechClient&) = delete;
    SpeechClient& operator=(const SpeechClient&) = delete;
    // Ends the program, and waits for its end: 2 s at most.
    ~SpeechClient();

    // Runs the program at the path `program` with `voice`, a name that it knows. Does nothing while the
    // program runs with that voice. With another voice, or after the program ended by itself, it starts the
    // program again, after the end of the one that runs. With a `sample`, it always starts the program
    // again, and the new program speaks the sample once it is ready ("": none). A voice that another one
    // replaces before its program started gets no program.
    void Start(const std::wstring& program, const std::string& voice, const std::string& sample);
    // Ends the program.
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

    // What Start and Stop ask for.
    struct Wanted {
        std::wstring program;
        std::string voice;  // "": no program
        std::string sample;
    };

    static bool Launch(const Wanted& wanted, Program* out);

    void Want(Wanted wanted);
    void Run();
    void RunProgram(const Wanted& wanted);
    void WriteLines(HANDLE input);
    void ReadReports(HANDLE output);
    void Report(const std::string& report);
    void MarkEnded();
    // Whether the program that runs is still the wanted one. With mutex_ held.
    bool IsCurrent() const { return !exit_ && !changed_; }

    const std::atomic<bool>* const logGate_;
    std::mutex mutex_;  // held briefly, for the members below up to failed_
    std::condition_variable wake_;
    bool exit_ = false;
    Wanted wanted_;
    bool changed_ = false;  // wanted_ is new: Run hasn't taken it
    bool ended_ = false;    // the wanted program doesn't run, or no longer reports
    bool ready_ = false;    // the wanted program has its voice
    bool hasLine_ = false;
    std::string line_;
    bool failed_ = false;  // the last report was an error: the report thread, then RunProgram after the join
    std::thread thread_;   // Start, which the caller calls on one thread at a time, and the destructor
};
