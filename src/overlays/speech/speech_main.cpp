// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// simoptix_speech: speaks the lines that it reads from its standard input, one line of UTF-8 text for each,
// with the Kokoro v1.0 model, on Windows' default output device. The Coach Overlay starts it
// (src\overlays\coach\speech_client.*). It is a program of its own because the model needs about 500 MB of
// memory, because a failure in it must not end OBS, and because OBS can have another ONNX Runtime loaded.
//
//   simoptix_speech --voice <name> [--sample <line>] [--model <folder>] [--threads <n>] [--address <url>]
//     --voice    one of the names in kokoro_voices.h, for example af_heart
//     --sample   a line that it speaks once it is ready, so that the user hears the voice. A line from the
//                standard input that comes before that takes its place
//     --model    the model's folder, %LOCALAPPDATA%\simoptix\speech\kokoro_v1_0 by default. It downloads
//                the files that the folder lacks (model_files.h)
//     --threads  the CPU threads that make the speech, 4 by default
//     --address  where it downloads the files from, SimOptix's release of the model by default
//
// A new line cuts off the line that it is still speaking, because the older line is about an older pass. It
// exits when its standard input closes. Its standard output has one line for each thing that happens:
//   downloading the voice model: <n> %     at each 10 %
//   ready
//   spoken (first sound after <x> s)
//   cut off (first sound after <x> s)      or "cut off before its first sound"
//   sample spoken (...), sample cut off ...  the same two for the sample, timed from when it was ready
//   error: <what failed>                   it exits with 1 after an error that stops it
#include <windows.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>

#include "kokoro_engine.h"
#include "kokoro_voices.h"
#include "model_files.h"
#include "wasapi_player.h"

namespace fs = std::filesystem;

namespace {

    using Clock = std::chrono::steady_clock;

    constexpr wchar_t
        kModelAddress[] = L"https://github.com/antonpodolsky/simoptix/releases/download/kokoro-v1.0";
    constexpr int kDownloadStep = 10;  // percent between two reports

    struct Options {
        const KokoroVoice* voice = nullptr;
        std::string sample;  // "": none
        fs::path model;
        int threads = 4;
        std::wstring address = kModelAddress;
    };

    std::mutex g_outputMutex;

    // One line for the program that started this one. Any thread.
    void Print(const std::string& line) {
        const std::lock_guard<std::mutex> lock(g_outputMutex);
        printf("%s\n", line.c_str());
        fflush(stdout);
    }

    void PrintError(const std::string& what) {
        Print("error: " + what);
    }

    const KokoroVoice* FindVoice(const wchar_t* name) {
        for (const KokoroVoice& voice : kKokoroVoices) {
            if (fs::path(name).u8string() == voice.name) {
                return &voice;
            }
        }

        return nullptr;
    }

    fs::path DefaultModelFolder() {
        wchar_t folder[MAX_PATH] = {};
        const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", folder, MAX_PATH);

        if (length == 0 || length >= MAX_PATH) {
            return {};
        }

        return fs::path(folder) / kModelFolder;
    }

    fs::path OwnFolder() {
        wchar_t path[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        return fs::path(path).parent_path();
    }

    bool ReadOptions(int argc, wchar_t** argv, Options* out) {
        for (int i = 1; i + 1 < argc; i += 2) {
            const std::wstring name = argv[i];
            const wchar_t* value = argv[i + 1];

            if (name == L"--voice") {
                out->voice = FindVoice(value);
            } else if (name == L"--sample") {
                out->sample = fs::path(value).u8string();
            } else if (name == L"--model") {
                out->model = value;
            } else if (name == L"--threads") {
                out->threads = _wtoi(value);
            } else if (name == L"--address") {
                out->address = value;
            } else {
                return false;
            }
        }

        if (out->model.empty()) {
            out->model = DefaultModelFolder();
        }

        return argc % 2 == 1 && out->voice && !out->model.empty() && out->threads > 0;
    }

    // Speaks the newest line that it was given. The main thread gives it the lines, its own thread makes the
    // speech, and the player's thread plays it.
    class Speech {
    public:
        explicit Speech(const Options& options)
            : options_(options),
              line_(options.sample),
              hasLine_(!line_.empty()),
              isSample_(hasLine_) {}
        Speech(const Speech&) = delete;
        Speech& operator=(const Speech&) = delete;
        ~Speech() { Stop(); }

        void Start() {
            player_.Start({
                [this](unsigned line) {
                    soundLine_ = line;
                    firstSoundS_ = SecondsSinceLine();
                },
                [this](unsigned line, bool whole) { ReportLine(line, whole); },
                [](const std::string& why) { PrintError("the sound device: " + why); },
            });

            thread_ = std::thread([this] {
                // An exception escaping a thread would end the program with no report.
                try {
                    Run();
                } catch (const std::exception& e) {
                    Fail(e.what());
                } catch (...) {
                    Fail("the speech thread stopped by an unexpected error");
                }
            });
        }

        void Stop() {
            {
                const std::lock_guard<std::mutex> lock(mutex_);
                stop_ = true;
                Interrupt();
            }

            wake_.notify_one();

            if (thread_.joinable()) {
                thread_.join();
            }

            player_.Stop();
        }

        // Speaks `line` in place of the line before it. Waits for nothing.
        void Say(const std::string& line) {
            {
                const std::lock_guard<std::mutex> lock(mutex_);
                line_ = line;
                lineTime_ = Clock::now();
                hasLine_ = true;
                isSample_ = false;
                Interrupt();
            }

            wake_.notify_one();
        }

    private:
        // Silences the line that plays now. With mutex_ held, so that Run can't begin the next line between
        // the two statements.
        void Interrupt() {
            interrupted_ = true;
            player_.Cut();
        }

        // An error that leaves nothing to speak with. The main thread waits for a line, so it can't end the
        // program, and an orderly exit would wait for it.
        [[noreturn]] void Fail(const std::string& what) {
            PrintError(what);
            TerminateProcess(GetCurrentProcess(), 1);
            std::abort();  // never reached
        }

        void Run() {
            if (!Prepare()) {
                return;
            }

            for (;;) {
                std::string line;

                {
                    std::unique_lock<std::mutex> lock(mutex_);
                    wake_.wait(lock, [this] { return stop_ || hasLine_; });

                    if (stop_) {
                        return;
                    }

                    line = line_;
                    spokenLineTime_ = isSample_ ? Clock::now() : lineTime_;
                    sampleIsSpoken_ = sampleIsSpoken_ || isSample_;
                    hasLine_ = false;
                    interrupted_ = false;
                }

                Speak(line);
            }
        }

        bool Prepare() {
            int reported = -1;
            ModelFilesRequest request;
            request.folder = options_.model;
            request.address = options_.address;
            request.stop = &stop_;
            request.downloaded = [&reported](int percent) {
                if (percent / kDownloadStep != reported) {
                    reported = percent / kDownloadStep;
                    Print("downloading the voice model: " + std::to_string(reported * kDownloadStep) + " %");
                }
            };

            std::string error;

            if (!PrepareModelFiles(request, &error)) {
                if (stop_) {
                    return false;
                }

                Fail("no voice model: " + error);
            }

            if (!engine_.Load(options_.model, OwnFolder(), *options_.voice, options_.threads, &error)) {
                Fail(error);
            }

            if (stop_) {
                return false;
            }

            Print("ready");
            return true;
        }

        void Speak(const std::string& line) {
            player_.Begin(engine_.SampleRate());

            engine_.Speak(line, [this](const float* samples, size_t count) {
                if (interrupted_) {
                    return false;
                }

                player_.Add(samples, count);
                return true;
            });

            if (interrupted_) {
                player_.Cut();  // Begin can come after the Cut of the line that interrupts this one
            } else {
                player_.End();
            }
        }

        double SecondsSinceLine() const {
            return std::chrono::duration<double>(Clock::now() - spokenLineTime_.load()).count();
        }

        // The player's thread. `line`: the line's number, from 1.
        void ReportLine(unsigned line, bool whole) {
            const bool hasSound = soundLine_ == line;

            if (!hasSound && whole) {
                PrintError("the model made no speech for the line");
                return;
            }

            // Nothing is spoken before the sample.
            const std::string of = sampleIsSpoken_ && line == 1 ? "sample " : "";

            if (!hasSound) {
                Print(of + "cut off before its first sound");
                return;
            }

            char text[64];
            const char* what = whole ? "spoken" : "cut off";
            snprintf(text, sizeof(text), "%s (first sound after %.2f s)", what, firstSoundS_);
            Print(of + text);
        }

        const Options options_;
        KokoroEngine engine_;  // Run's thread
        WasapiPlayer player_;
        std::atomic<bool> stop_{false};
        std::atomic<bool> interrupted_{false};             // the line that Run speaks is no longer wanted
        std::atomic<Clock::time_point> spokenLineTime_{};  // when the line that Run speaks came
        std::atomic<bool> sampleIsSpoken_{false};          // the first line that Run spoke is the sample
        unsigned soundLine_ = 0;  // the player's thread: the last line that had a sound
        double firstSoundS_ = 0;  // the player's thread: how long that sound came after the line
        std::mutex mutex_;        // held briefly, for the members below up to thread_
        std::condition_variable wake_;
        std::string line_;
        Clock::time_point lineTime_;
        bool hasLine_ = false;
        bool isSample_ = false;  // line_ is the sample
        std::thread thread_;     // Start and Stop
    };

}

int wmain(int argc, wchar_t** argv) {
    Options options;

    if (!ReadOptions(argc, argv, &options)) {
        fprintf(
            stderr,
            "usage: simoptix_speech --voice <name> [--sample <line>] [--model <folder>] [--threads <n>] "
            "[--address <url>]\n"
        );
        return 2;
    }

    // The game and OBS come first when the CPU is busy: the speech can come a little later.
    (void)SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);

    Speech speech(options);
    speech.Start();
    std::string line;

    while (std::getline(std::cin, line)) {
        if (!line.empty()) {
            speech.Say(line);
        }
    }

    speech.Stop();
    return 0;
}
