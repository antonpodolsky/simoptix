// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// speech_e2e: the speech program (overlays\speech\, simoptix_speech.exe) as built, and the plugin's client
// for it (overlays\coach\speech_client.*), without OBS. The test has a web server of its own on this PC,
// which serves the tests' copy of the voice model (speech_model.h). It checks:
// - the download: into an empty folder whose name isn't ASCII, again for only the files that have a changed
//   byte, and that the program refuses a file that the server changed, and ends when there is no server
// - the lines: 10 lines, and the time from each line to its first sound
// - that a new line cuts off the one before it, and that the program ends when its input closes
// - the sample that a new voice speaks: it plays once, and a real line wins over it
// - the client: it starts the program, changes its voice, ends it, starts it again after it ended, and never
//   makes its caller wait
//
// It plays the lines on Windows' default audio device, and needs one. It takes about two minutes. The first
// run downloads the voice model (366 MB) from its GitHub release.
//
// Usage: speech_e2e.exe, from anywhere. It works in overlays\e2e\out\speech\.
#include <windows.h>
#include <tlhelp32.h>
#include <winsock2.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "overlays/coach/speech_client.h"
#include "overlays/e2e/speech_model.h"
#include "shared/e2e/child_processes.h"
#include "shared/log.h"
#include "shared/unique_handle.h"

namespace fs = std::filesystem;

namespace {

    constexpr const char* kLines[] = {
        "Three tenths on entry. Braked twelve metres early. Brake harder and shorter.",
        "One tenth on exit. Full throttle sooner.",
        "One point four seconds on entry. Slowest speed six kilometres an hour lower. Turn in earlier, carry "
        "more speed.",
        "Five tenths on exit. Full throttle eighteen metres later. Rotate the car, then full throttle.",
        "Two tenths on entry. Less lock: the front is scrubbing.",
        "One second on entry. Braked twenty five metres early. Brake off before the slowest point.",
        "Seven tenths on exit. Slowest speed four kilometres an hour lower. Less lock before the throttle.",
        "Four tenths on entry. Turn in slower, with less lock.",
        "Two point three seconds on entry. Braked forty metres early. Release the brake more slowly.",
        "Six tenths on exit. Full throttle eight metres later. Less throttle, later.",
    };

    constexpr double kReadyS = 60;        // the model's check, load and first lines, on a busy PC
    constexpr double kLineS = 20;         // a whole line, spoken
    constexpr double kBetweenLinesS = 2;  // enough to make each whole line before the next one cuts it off
    constexpr double kFirstSoundS = 0.3;  // what the 10 lines may take on average
    constexpr double kCutS = 0.2;
    constexpr double kEndS = 2;
    constexpr double kCallS = 0.005;  // a call of the client, which OBS's graphics thread makes

    int g_failures = 0;

    void Check(bool ok, const std::string& what) {
        printf("  %s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
        fflush(stdout);
        g_failures += ok ? 0 : 1;
    }

    double Now() {
        using Seconds = std::chrono::duration<double>;
        return std::chrono::duration_cast<Seconds>(std::chrono::steady_clock::now().time_since_epoch())
            .count();
    }

    std::string Seconds(double s) {
        char text[32];
        snprintf(text, sizeof(text), "%.2f s", s);
        return text;
    }

    // The lines that the program, or the client's log, wrote so far. Any thread adds, the test waits.
    class Reports {
    public:
        void Add(const std::string& line) {
            {
                const std::lock_guard<std::mutex> lock(mutex_);
                lines_.push_back(line);
            }

            wake_.notify_all();
        }

        size_t Count() {
            const std::lock_guard<std::mutex> lock(mutex_);
            return lines_.size();
        }

        // The first line with `text` in it from number `from` on, or "" if none came within `seconds`.
        std::string Wait(const std::string& text, size_t from, double seconds) {
            std::unique_lock<std::mutex> lock(mutex_);
            std::string found;

            wake_.wait_for(lock, std::chrono::duration<double>(seconds), [&] {
                for (size_t i = from; i < lines_.size(); i++) {
                    if (lines_[i].find(text) != std::string::npos) {
                        found = lines_[i];
                        return true;
                    }
                }

                return false;
            });

            return found;
        }

    private:
        std::mutex mutex_;
        std::condition_variable wake_;
        std::vector<std::string> lines_;
    };

    // Serves the files of one folder on this PC, one request at a time, and remembers which ones.
    class FileServer {
    public:
        explicit FileServer(fs::path folder) : folder_(std::move(folder)) {}
        FileServer(const FileServer&) = delete;
        FileServer& operator=(const FileServer&) = delete;

        ~FileServer() {
            closesocket(listener_);

            if (thread_.joinable()) {
                thread_.join();
            }
        }

        bool Start() {
            listener_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
            sockaddr_in address = {};
            address.sin_family = AF_INET;
            address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);  // port 0: Windows picks a free one
            int size = sizeof(address);

            if (listener_ == INVALID_SOCKET
                || bind(listener_, reinterpret_cast<sockaddr*>(&address), size) != 0
                || listen(listener_, SOMAXCONN) != 0
                || getsockname(listener_, reinterpret_cast<sockaddr*>(&address), &size) != 0) {
                return false;
            }

            port_ = ntohs(address.sin_port);
            thread_ = std::thread([this] { Run(); });
            return true;
        }

        std::wstring Address() const { return L"http://127.0.0.1:" + std::to_wstring(port_); }

        // The file that it changes a byte of from now on, or "".
        void Damage(const std::string& name) {
            const std::lock_guard<std::mutex> lock(mutex_);
            damaged_ = name;
        }

        // The files that it served since the last call, in their order, with a space after each.
        std::string TakeServed() {
            const std::lock_guard<std::mutex> lock(mutex_);
            return std::exchange(served_, {});
        }

    private:
        void Run() {
            for (;;) {
                const SOCKET client = accept(listener_, nullptr, nullptr);

                if (client == INVALID_SOCKET) {
                    return;  // the destructor closed the listener
                }

                Serve(client);
                closesocket(client);
            }
        }

        void Serve(SOCKET client) {
            char request[2048] = {};
            const int size = recv(client, request, sizeof(request) - 1, 0);
            const std::string text(request, size > 0 ? size : 0);
            const size_t end = text.find(" HTTP");

            if (text.rfind("GET /", 0) != 0 || end == std::string::npos) {
                return;
            }

            const std::string name = text.substr(5, end - 5);
            bool damage = false;

            {
                const std::lock_guard<std::mutex> lock(mutex_);
                served_ += name + " ";
                damage = name == damaged_;
            }

            std::ifstream file(folder_ / name, std::ios::binary);
            std::error_code ec;
            const uintmax_t length = fs::file_size(folder_ / name, ec);
            const std::string head = file ? "HTTP/1.1 200 OK\r\nContent-Length: " + std::to_string(length)
                                          : "HTTP/1.1 404 Not Found\r\nContent-Length: 0";
            SendAll(client, head + "\r\nConnection: close\r\n\r\n");
            std::string piece(1 << 18, '\0');

            while (file.read(piece.data(), piece.size()) || file.gcount() > 0) {
                std::string sent = piece.substr(0, static_cast<size_t>(file.gcount()));

                if (damage) {
                    sent[sent.size() / 2] ^= 1;
                }

                if (!SendAll(client, sent)) {
                    return;
                }
            }

            (void)shutdown(client, SD_SEND);
        }

        static bool SendAll(SOCKET client, const std::string& data) {
            for (size_t sent = 0; sent < data.size();) {
                const int size = send(client, data.data() + sent, static_cast<int>(data.size() - sent), 0);

                if (size <= 0) {
                    return false;
                }

                sent += size;
            }

            return true;
        }

        fs::path folder_;
        SOCKET listener_ = INVALID_SOCKET;
        unsigned short port_ = 0;
        std::thread thread_;
        std::mutex mutex_;  // for the two below
        std::string damaged_;
        std::string served_;
    };

    // The speech program, started by Start and ended by its destruction.
    class SpeechProgram {
    public:
        SpeechProgram() = default;
        SpeechProgram(const SpeechProgram&) = delete;
        SpeechProgram& operator=(const SpeechProgram&) = delete;

        ~SpeechProgram() {
            if (process_) {
                TerminateProcess(process_.Get(), 0);
                WaitForSingleObject(process_.Get(), 5000);
            }

            if (reader_.joinable()) {
                reader_.join();
            }
        }

        // `address`: "" for the program's own. `sample`: "" for none.
        bool Start(
            const fs::path& exe,
            const fs::path& model,
            const std::wstring& address,
            const std::string& sample = ""
        ) {
            UniqueHandle programInput;
            UniqueHandle programOutput;

            if (!CreatePipe(programInput.Receive(), input_.Receive(), nullptr, 0)
                || !CreatePipe(output_.Receive(), programOutput.Receive(), nullptr, 0)) {
                return false;
            }

            SetHandleInformation(programInput.Get(), HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
            SetHandleInformation(programOutput.Get(), HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);

            std::wstring command = L"\"" + exe.wstring() + L"\" --voice af_heart --model \"" + model.wstring()
                                   + L"\"";

            if (!address.empty()) {
                command += L" --address " + address;
            }

            if (!sample.empty()) {
                command += L" --sample \"" + std::wstring(sample.begin(), sample.end()) + L"\"";
            }

            STARTUPINFOW startup = {sizeof(startup)};
            startup.dwFlags = STARTF_USESTDHANDLES;
            startup.hStdInput = programInput.Get();
            startup.hStdOutput = programOutput.Get();
            startup.hStdError = programOutput.Get();
            PROCESS_INFORMATION process = {};

            const BOOL started = CreateProcessW(
                exe.c_str(),
                command.data(),
                nullptr,
                nullptr,
                TRUE,
                CREATE_NO_WINDOW,
                nullptr,
                nullptr,
                &startup,
                &process
            );

            if (!started) {
                return false;
            }

            process_.Reset(process.hProcess);
            CloseHandle(process.hThread);
            reader_ = std::thread([this] { Read(); });
            return true;
        }

        void Say(const std::string& line) {
            const std::string text = line + "\n";
            DWORD written = 0;
            WriteFile(input_.Get(), text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
        }

        void CloseInput() { input_.Reset(); }

        // Waits for its end, and returns its exit code, or -1 if it still runs after `seconds`.
        int WaitForEnd(double seconds) {
            DWORD code = 0;

            if (WaitForSingleObject(process_.Get(), static_cast<DWORD>(seconds * 1000)) != WAIT_OBJECT_0
                || !GetExitCodeProcess(process_.Get(), &code)) {
                return -1;
            }

            return static_cast<int>(code);
        }

        Reports reports;

    private:
        void Read() {
            std::string pending;
            char piece[512];
            DWORD size = 0;

            while (ReadFile(output_.Get(), piece, sizeof(piece), &size, nullptr)) {
                pending.append(piece, size);

                for (size_t end = pending.find('\n'); end != std::string::npos; end = pending.find('\n')) {
                    reports.Add(pending.substr(0, end));
                    pending.erase(0, end + 1);
                }
            }
        }

        UniqueHandle process_;
        UniqueHandle input_;
        UniqueHandle output_;
        std::thread reader_;
    };

    struct Paths {
        fs::path exe;
        fs::path modelCopy;  // the tests' copy, which stays
        fs::path out;
        fs::path model;  // the folder that the program downloads into
    };

    // Changes the byte in the middle of a file.
    void DamageFile(const fs::path& path) {
        std::fstream file(path, std::ios::binary | std::ios::in | std::ios::out);
        std::error_code ec;
        const std::streamoff middle = static_cast<std::streamoff>(fs::file_size(path, ec) / 2);
        file.seekg(middle);
        const char byte = static_cast<char>(file.get());
        file.seekp(middle);
        file.put(static_cast<char>(byte ^ 1));
    }

    // Whether the program gets ready with the tests' copy of the model. The first run downloads it.
    bool PrepareModelCopy(const Paths& paths) {
        std::error_code ec;

        if (!fs::exists(paths.modelCopy / "model.onnx", ec)) {
            printf("downloading the voice model (366 MB) into %ls (once)\n", paths.modelCopy.c_str());
        }

        SpeechProgram program;

        if (!program.Start(paths.exe, paths.modelCopy, L"")) {
            printf("simoptix_speech.exe didn't start (build it first)\n");
            return false;
        }

        // The program ends by itself if it can't get the model.
        for (double start = Now(); Now() - start < 1800;) {
            if (!program.reports.Wait("ready", 0, 1).empty()) {
                return true;
            }

            if (program.WaitForEnd(0) != -1) {
                break;
            }
        }

        printf("no voice model: %s\n", program.reports.Wait("error", 0, 1).c_str());
        return false;
    }

    void CheckDownload(const Paths& paths, FileServer* server) {
        printf("the download\n");
        std::error_code ec;

        {
            SpeechProgram program;
            const double start = Now();
            program.Start(paths.exe, paths.model, server->Address());
            const bool ready = !program.reports.Wait("ready", 0, kReadyS).empty();
            const std::string served = server->TakeServed();
            Check(ready, "ready " + Seconds(Now() - start) + " after its start with an empty model folder");
            Check(std::count(served.begin(), served.end(), ' ') == 5, "it downloaded 5 files: " + served);
            Check(
                !program.reports.Wait("downloading the voice model: 50 %", 0, 0).empty(),
                "it reported the download's progress"
            );
        }

        DamageFile(paths.model / "tokens.txt");
        DamageFile(paths.model / "voices.bin");

        {
            SpeechProgram program;
            program.Start(paths.exe, paths.model, server->Address());
            const bool ready = !program.reports.Wait("ready", 0, kReadyS).empty();
            const std::string served = server->TakeServed();
            Check(
                ready && served == "tokens.txt voices.bin ",
                "with a changed byte in tokens.txt and voices.bin, it downloaded: " + served
            );
        }

        DamageFile(paths.model / "tokens.txt");
        server->Damage("tokens.txt");

        {
            SpeechProgram program;
            program.Start(paths.exe, paths.model, server->Address());
            const int code = program.WaitForEnd(kReadyS);
            const std::string error = program.reports.Wait("error: ", 0, 1);
            Check(
                code == 1 && error.find("isn't the expected file") != std::string::npos,
                "a file that the server changed stops it: " + error
            );
            Check(!fs::exists(paths.model / "tokens.txt.part", ec), "it left no part of the refused file");
        }

        server->Damage("");

        {
            SpeechProgram program;
            program.Start(
                paths.exe,
                paths.model,
                L"http://127.0.0.1:9"
            );  // the discard port: nothing listens
            const int code = program.WaitForEnd(kReadyS);
            Check(code == 1, "no server stops it: " + program.reports.Wait("error: ", 0, 1));
        }
    }

    // The seconds in "... (first sound after 0.17 s)", or a large number for another report.
    double FirstSound(const std::string& report) {
        const std::string before = "first sound after ";
        const size_t at = report.find(before);
        return at == std::string::npos ? 1000 : strtod(report.c_str() + at + before.size(), nullptr);
    }

    void CheckLines(const Paths& paths, FileServer* server) {
        printf("the lines\n");
        SpeechProgram program;
        program.Start(paths.exe, paths.model, server->Address());

        if (program.reports.Wait("ready", 0, kReadyS).empty()) {
            Check(false, "the program is ready");
            return;
        }

        // Each line cuts off the one before it, which then has its report.
        double total = 0, longest = 0;

        for (const char* line : kLines) {
            const size_t before = program.reports.Count();
            program.Say(line);
            std::this_thread::sleep_for(std::chrono::duration<double>(kBetweenLinesS));
            program.Say("Good.");
            const std::string report = program.reports.Wait("first sound", before, 1);
            const double firstSoundS = FirstSound(report);
            (void)program.reports.Wait("spoken", before + 1, kLineS);
            Check(firstSoundS < 1, "\"" + std::string(line) + "\": " + report);
            total += firstSoundS;
            longest = std::max(longest, firstSoundS);
        }

        const double mean = total / std::size(kLines);
        Check(
            mean <= kFirstSoundS,
            "the first sound came " + Seconds(mean) + " after the line on average, of "
                + Seconds(kFirstSoundS) + " at most (longest " + Seconds(longest) + ")"
        );

        size_t before = program.reports.Count();
        program.Say(kLines[0]);
        const std::string whole = program.reports.Wait("spoken", before, kLineS);
        Check(!whole.empty(), "a line with no line after it, to its end: " + whole);

        before = program.reports.Count();
        program.Say(kLines[5]);
        std::this_thread::sleep_for(std::chrono::seconds(1));
        const double cut = Now();
        program.Say(kLines[7]);
        const bool wasCut = !program.reports.Wait("cut off", before, 5).empty();
        const double cutS = Now() - cut;
        Check(wasCut && cutS <= kCutS, "a new line cut off the line before it after " + Seconds(cutS));
        Check(!program.reports.Wait("spoken", before, kLineS).empty(), "the new line was spoken to its end");

        program.Say(kLines[0]);
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        const double closed = Now();
        program.CloseInput();
        const int code = program.WaitForEnd(10);
        const double endS = Now() - closed;
        Check(code == 0 && endS <= kEndS, "it ended " + Seconds(endS) + " after its input closed");
        Check(program.reports.Wait("error", 0, 0).empty(), "it reported no error");
    }

    void CheckSample(const Paths& paths, FileServer* server) {
        printf("the sample\n");

        {
            SpeechProgram program;
            program.Start(paths.exe, paths.model, server->Address(), kLines[0]);
            const std::string spoken = program.reports.Wait("sample spoken", 0, kReadyS + kLineS);
            Check(FirstSound(spoken) < 1, "a program with a sample, and no line: " + spoken);

            const size_t before = program.reports.Count();
            program.Say(kLines[1]);
            const std::string line = program.reports.Wait("spoken", before, kLineS);
            Check(line.rfind("spoken", 0) == 0, "the line after the sample isn't a sample: " + line);
        }

        // The program loads the model for about a second, so the line comes while the sample waits.
        {
            SpeechProgram program;
            program.Start(paths.exe, paths.model, server->Address(), kLines[0]);
            program.Say(kLines[1]);
            const bool waited = program.reports.Count() == 0;
            const std::string line = program.reports.Wait("spoken", 0, kReadyS + kLineS);
            std::this_thread::sleep_for(std::chrono::duration<double>(kBetweenLinesS));
            Check(
                waited && line.rfind("spoken", 0) == 0 && program.reports.Wait("sample", 0, 0).empty(),
                "a line that comes while the sample waits is spoken in its place: " + line
            );
        }

        // Right after "ready", the model makes the sample's first sentence.
        for (const double afterReadyS : {0.0, 1.0}) {
            SpeechProgram program;
            program.Start(paths.exe, paths.model, server->Address(), kLines[0]);
            (void)program.reports.Wait("ready", 0, kReadyS);
            std::this_thread::sleep_for(std::chrono::duration<double>(afterReadyS));
            program.Say(kLines[1]);
            const std::string cut = program.reports.Wait("sample cut off", 0, kLineS);
            const std::string line = program.reports.Wait("spoken", 0, kLineS);
            Check(
                !cut.empty() && line.rfind("spoken", 0) == 0 && FirstSound(line) < 1,
                "a line " + Seconds(afterReadyS) + " after the program was ready: " + cut + ", " + line
            );
        }
    }

    // The running speech programs.
    std::vector<DWORD> SpeechPrograms() {
        std::vector<DWORD> ids;
        const UniqueHandle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
        PROCESSENTRY32W entry = {sizeof(entry)};

        for (BOOL more = Process32FirstW(snapshot.Get(), &entry); more;
             more = Process32NextW(snapshot.Get(), &entry)) {
            if (_wcsicmp(entry.szExeFile, L"simoptix_speech.exe") == 0) {
                ids.push_back(entry.th32ProcessID);
            }
        }

        return ids;
    }

    // Waits until no speech program runs, for `seconds` at most.
    bool WaitForNoProgram(double seconds) {
        for (const double start = Now(); Now() - start < seconds;) {
            if (SpeechPrograms().empty()) {
                return true;
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }

        return false;
    }

    Reports g_log;  // what the client logs

    // Starts `client` and returns the time that the call took.
    double TimedStart(SpeechClient* client, const Paths& paths, const char* voice, const char* sample) {
        const double start = Now();
        client->Start(paths.exe.wstring(), voice, sample);
        return Now() - start;
    }

    // The client as the overlay uses it when the user selects voices, one after the other.
    void CheckClientSamples(const Paths& paths, SpeechClient* client) {
        size_t before = g_log.Count();
        double longest = TimedStart(client, paths, "bf_emma", kLines[0]);
        const std::string spoken = g_log.Wait("speech: sample spoken", before, kReadyS + kLineS);
        Check(!spoken.empty(), "a new voice speaks its sample: " + spoken);

        before = g_log.Count();
        longest = std::max(longest, TimedStart(client, paths, "bf_emma", kLines[0]));
        const std::string again = g_log.Wait("speech: sample spoken", before, kReadyS + kLineS);
        Check(!again.empty(), "the same voice with a sample speaks it too: " + again);

        // Each voice replaces the one before it: while a sample plays, and before its program is ready.
        before = g_log.Count();
        longest = std::max(longest, TimedStart(client, paths, "bm_fable", kLines[0]));
        (void)g_log.Wait("speech: ready", before, kReadyS);
        std::this_thread::sleep_for(std::chrono::seconds(1));

        for (const char* voice : {"af_bella", "am_michael", "am_fenrir", "bm_george"}) {
            longest = std::max(longest, TimedStart(client, paths, voice, kLines[0]));
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        const bool cut = !g_log.Wait("speech: sample cut off", before, kEndS).empty();
        const bool last = !g_log.Wait("speech: sample spoken", before, kReadyS + kLineS).empty();
        const size_t after = g_log.Count();
        const bool more = !g_log.Wait("sample", after, kBetweenLinesS).empty();
        Check(
            cut && last && !more && SpeechPrograms().size() == 1,
            "five voices, one right after the other: only the last one spoke its sample to the end"
        );
        Check(
            longest <= kCallS,
            "no start made its caller wait (the longest took " + std::to_string(longest * 1000) + " ms)"
        );
    }

    void CheckClient(const Paths& paths) {
        printf("the plugin's client\n");
        const fs::path appData = paths.out / "appdata";

        if (!LinkSpeechModel(paths.modelCopy, appData)) {
            Check(false, "the voice model's files linked into " + appData.u8string());
            return;
        }

        SetEnvironmentVariableW(L"LOCALAPPDATA", appData.c_str());
        SetCoreLog([](const char* line) { g_log.Add(line); });

        auto client = std::make_unique<SpeechClient>(nullptr);
        Check(!client->Say(kLines[0]), "it takes no line before its start");
        client->Start(paths.exe.wstring(), "af_heart", "");
        const bool ready = !g_log.Wait("speech: ready", 0, kReadyS).empty();
        Check(ready && SpeechPrograms().size() == 1, "it started the program, which is ready");
        Check(client->Say(kLines[1]), "it takes a line");
        const std::string spoken = g_log.Wait("speech: spoken", 0, kLineS);
        Check(!spoken.empty(), "the log has the line's report: " + spoken);

        const std::vector<DWORD> first = SpeechPrograms();
        client->Start(paths.exe.wstring(), "af_heart", "");
        Check(SpeechPrograms() == first, "a start with the same voice changes nothing");

        size_t before = g_log.Count();
        client->Start(paths.exe.wstring(), "bm_george", "");
        const bool readyAgain = !g_log.Wait("speech: ready", before, kReadyS).empty();
        const std::vector<DWORD> second = SpeechPrograms();
        Check(readyAgain && second.size() == 1 && second != first, "another voice starts the program again");
        Check(g_log.Wait("sample", 0, 0).empty(), "a start without a sample speaks none");

        Check(g_log.Wait("failed", 0, 0).empty(), "the log has no failure");

        // The program ends by itself here, as after a crash.
        if (second.size() == 1) {
            const UniqueHandle process(OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, second[0]));
            TerminateProcess(process.Get(), 1);
            WaitForSingleObject(process.Get(), 5000);
        }

        const std::string failure = g_log.Wait("speech failed: the speech program ended by itself", 0, 2);
        Check(!failure.empty(), "the log has the end of a program that ended by itself: " + failure);
        Check(!client->Say(kLines[0]), "it takes no line after the program ended by itself");
        before = g_log.Count();
        client->Start(paths.exe.wstring(), "bm_george", "");
        Check(!g_log.Wait("speech: ready", before, kReadyS).empty(), "the next start starts it again");

        CheckClientSamples(paths, client.get());

        double stopping = Now();
        client->Stop();
        const double callS = Now() - stopping;
        const bool stopped = WaitForNoProgram(kEndS);
        Check(
            stopped && callS <= kCallS,
            "Stop returned at once, and the program ended after " + Seconds(Now() - stopping)
        );

        client->Start(paths.exe.wstring(), "af_heart", "");
        (void)g_log.Wait("speech: ready", g_log.Count(), kReadyS);
        stopping = Now();
        client.reset();
        const double endS = Now() - stopping;
        Check(
            SpeechPrograms().empty() && endS < kEndS,
            "its destructor ended the program in " + Seconds(endS)
        );
        Check(g_log.Wait("failed", before, 0).empty(), "the log has no failure after the new start");
        SetCoreLog(nullptr);
    }

}

int wmain() {
    if (!EndChildrenWithThisProcess()) {
        printf("warning: a run stopped midway may leave the speech program running\n");
    }

    wchar_t self[MAX_PATH];
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    const fs::path repo = fs::path(self).parent_path().parent_path().parent_path().parent_path();

    Paths paths;
    paths.exe = repo / "overlays" / "speech" / "bin" / "simoptix_speech.exe";
    paths.modelCopy = SpeechModelCopy(repo);
    paths.out = repo / "overlays" / "e2e" / "out" / "speech";
    paths.model = paths.out / L"mod\u00e8le \u0436";

    if (!SpeechPrograms().empty()) {
        printf("close OBS first: its Coach Overlay runs the speech program\n");
        return 2;
    }

    std::error_code ec;
    fs::remove_all(paths.out, ec);
    fs::create_directories(paths.out, ec);

    if (!PrepareModelCopy(paths)) {
        return 2;
    }

    WSADATA sockets = {};
    FileServer server(paths.modelCopy);

    if (WSAStartup(MAKEWORD(2, 2), &sockets) != 0 || !server.Start()) {
        printf("the test's web server didn't start\n");
        return 2;
    }

    CheckDownload(paths, &server);
    CheckLines(paths, &server);
    CheckSample(paths, &server);
    CheckClient(paths);

    fs::remove_all(paths.out, ec);  // 732 MB of model files, which a run makes again
    printf("%s (%d failed)\n", g_failures ? "FAILED" : "passed", g_failures);
    return g_failures ? 1 : 0;
}
