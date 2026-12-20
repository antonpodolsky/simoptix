// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "speech_client.h"

#include <cstring>
#include <utility>
#include <vector>

#include "shared/log.h"

namespace {

    constexpr const char* kError = "error: ";  // how a report of a failure starts
    constexpr DWORD kFailExitCode = 1;         // the program's, when it reports a failure and ends
    constexpr DWORD kEndWaitMs = 2000;
    constexpr DWORD kPipeBytes = 1 << 16;  // many lines, so that a write never waits for the program

    bool Failed(const char* call) {
        CoreLogError("Coach Overlay: speech failed: %s (%lu)", call, GetLastError());
        return false;
    }

    // A pipe with one end for the program, which it inherits, and one end for this process.
    bool MakePipe(bool toProgram, UniqueHandle* programEnd, UniqueHandle* ownEnd) {
        UniqueHandle* readEnd = toProgram ? programEnd : ownEnd;
        UniqueHandle* writeEnd = toProgram ? ownEnd : programEnd;

        if (!CreatePipe(readEnd->Receive(), writeEnd->Receive(), nullptr, kPipeBytes)) {
            return Failed("CreatePipe");
        }

        if (!SetHandleInformation(programEnd->Get(), HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT)) {
            return Failed("SetHandleInformation");
        }

        return true;
    }

    // A job that Windows ends, with the program in it, when the last handle to it closes.
    bool MakeJob(UniqueHandle* out) {
        out->Reset(CreateJobObjectW(nullptr, nullptr));

        if (!*out) {
            return Failed("CreateJobObject");
        }

        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits = {};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;

        const BOOL set = SetInformationJobObject(
            out->Get(),
            JobObjectExtendedLimitInformation,
            &limits,
            sizeof(limits)
        );

        return set ? true : Failed("SetInformationJobObject");
    }

    // What CreateProcess gets besides the command line: the only handles that the program inherits, and the
    // job that it starts in. Other threads of OBS start programs too, and must not hand theirs the pipes.
    class StartAttributes {
    public:
        StartAttributes() = default;
        ~StartAttributes() {
            if (list_) {
                DeleteProcThreadAttributeList(list_);
            }
        }
        StartAttributes(const StartAttributes&) = delete;
        StartAttributes& operator=(const StartAttributes&) = delete;

        bool Init(HANDLE input, HANDLE output, HANDLE job) {
            inherited_[0] = input;
            inherited_[1] = output;
            job_ = job;

            SIZE_T size = 0;
            (void)InitializeProcThreadAttributeList(nullptr, 2, 0, &size);  // asks for the size only
            memory_.resize(size);
            const auto list = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(memory_.data());

            if (!InitializeProcThreadAttributeList(list, 2, 0, &size)) {
                return Failed("InitializeProcThreadAttributeList");
            }

            list_ = list;

            return Add(PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherited_, sizeof(inherited_))
                   && Add(PROC_THREAD_ATTRIBUTE_JOB_LIST, &job_, sizeof(job_));
        }

        LPPROC_THREAD_ATTRIBUTE_LIST List() const { return list_; }

    private:
        bool Add(DWORD_PTR attribute, void* value, SIZE_T size) {
            if (!UpdateProcThreadAttribute(list_, 0, attribute, value, size, nullptr, nullptr)) {
                return Failed("UpdateProcThreadAttribute");
            }

            return true;
        }

        std::vector<char> memory_;
        LPPROC_THREAD_ATTRIBUTE_LIST list_ = nullptr;
        HANDLE inherited_[2] = {};  // the list keeps pointers to these two
        HANDLE job_ = nullptr;
    };

}

SpeechClient::~SpeechClient() {
    if (!thread_.joinable()) {
        return;
    }

    {
        const std::lock_guard<std::mutex> lock(mutex_);
        exit_ = true;
    }

    wake_.notify_one();
    thread_.join();
}

void SpeechClient::Start(const std::wstring& program, const std::string& voice, const std::string& sample) {
    Want({program, voice, sample});

    if (!thread_.joinable()) {
        thread_ = std::thread([this] {
            const ScopedLogGate gate(logGate_);

            // An exception escaping a thread would end OBS on the spot.
            try {
                Run();
            } catch (...) {
                CoreLogError("Coach Overlay: speech failed: speech thread stopped by an unexpected error");
            }
        });
    }
}

void SpeechClient::Stop() {
    Want({});
}

void SpeechClient::Want(Wanted wanted) {
    {
        const std::lock_guard<std::mutex> lock(mutex_);

        if (wanted.voice == wanted_.voice && wanted.sample.empty() && !ended_) {
            return;
        }

        wanted_ = std::move(wanted);
        changed_ = true;
        ended_ = false;
        ready_ = false;
        hasLine_ = false;
    }

    wake_.notify_one();
}

bool SpeechClient::Say(const char* line) {
    std::unique_lock<std::mutex> lock(mutex_, std::try_to_lock);

    if (!lock.owns_lock() || !ready_) {
        return false;
    }

    line_ = line;
    hasLine_ = true;
    lock.unlock();
    wake_.notify_one();
    return true;
}

bool SpeechClient::Launch(const Wanted& wanted, Program* out) {
    UniqueHandle programInput;
    UniqueHandle programOutput;

    if (!MakePipe(true, &programInput, &out->input) || !MakePipe(false, &programOutput, &out->output)
        || !MakeJob(&out->job)) {
        return false;
    }

    StartAttributes attributes;

    if (!attributes.Init(programInput.Get(), programOutput.Get(), out->job.Get())) {
        return false;
    }

    STARTUPINFOEXW start = {};
    start.StartupInfo.cb = sizeof(start);
    start.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    start.StartupInfo.hStdInput = programInput.Get();
    start.StartupInfo.hStdOutput = programOutput.Get();
    start.lpAttributeList = attributes.List();

    // The names and the sample are ASCII, and the sample has no quotes.
    const std::wstring voice(wanted.voice.begin(), wanted.voice.end());
    const std::wstring sample(wanted.sample.begin(), wanted.sample.end());
    std::wstring command = L"\"" + wanted.program + L"\" --voice " + voice;

    if (!sample.empty()) {
        command += L" --sample \"" + sample + L"\"";
    }

    PROCESS_INFORMATION process = {};

    const BOOL started = CreateProcessW(
        wanted.program.c_str(),
        command.data(),
        nullptr,
        nullptr,
        TRUE,
        CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT,
        nullptr,
        nullptr,
        &start.StartupInfo,
        &process
    );

    if (!started) {
        return Failed("CreateProcess");
    }

    out->process.Reset(process.hProcess);
    CloseHandle(process.hThread);
    return true;
}

void SpeechClient::Run() {
    for (;;) {
        Wanted wanted;

        {
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait(lock, [this] { return !IsCurrent(); });

            if (exit_) {
                return;
            }

            changed_ = false;
            wanted = wanted_;
        }

        if (wanted.voice.empty()) {
            continue;
        }

        // Without this, the thread would end, and a new voice setting would start no program.
        try {
            RunProgram(wanted);
        } catch (...) {
            CoreLogError("Coach Overlay: speech failed: speech program stopped by an unexpected error");
        }

        MarkEnded();
    }
}

void SpeechClient::RunProgram(const Wanted& wanted) {
    Program program;
    failed_ = false;

    if (!Launch(wanted, &program)) {
        return;
    }

    std::thread reader([this, output = program.output.Get()] {
        const ScopedLogGate gate(logGate_);

        try {
            ReadReports(output);
        } catch (...) {
            CoreLogError("Coach Overlay: speech failed: report thread stopped by an unexpected error");
        }

        // The program has ended, or nothing reads what it says: WriteLines returns.
        MarkEnded();
        wake_.notify_one();
    });

    // An exception must not skip the join below: a thread that nobody joins ends OBS.
    try {
        WriteLines(program.input.Get());
    } catch (...) {
        CoreLogError("Coach Overlay: speech failed: line thread stopped by an unexpected error");
    }

    bool stopped = false;

    {
        const std::lock_guard<std::mutex> lock(mutex_);
        stopped = !IsCurrent();
    }

    program.input.Reset();  // the program ends when its input closes
    (void)WaitForSingleObject(program.process.Get(), kEndWaitMs);
    DWORD code = 0;
    (void)GetExitCodeProcess(program.process.Get(), &code);
    program.job.Reset();  // ends a program that still runs, for example one that waits for a download
    reader.join();        // the program's end closed its output

    // A crash reports nothing. A program that can't speak reports why as the last thing, and ends with its
    // own exit code. After a failure of the sound device it goes on, so that report explains no end.
    const bool explained = failed_ && code == kFailExitCode;

    if (!stopped && !explained) {
        CoreLogError(
            "Coach Overlay: speech failed: the speech program ended by itself (exit code 0x%lX)",
            code
        );
    }
}

void SpeechClient::WriteLines(HANDLE input) {
    for (;;) {
        std::string line;

        {
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait(lock, [this] { return !IsCurrent() || ended_ || hasLine_; });

            if (!IsCurrent() || ended_) {
                return;
            }

            line.swap(line_);
            hasLine_ = false;
        }

        line += '\n';
        DWORD written = 0;

        if (!WriteFile(input, line.data(), static_cast<DWORD>(line.size()), &written, nullptr)) {
            (void)Failed("WriteFile");
            return;
        }
    }
}

void SpeechClient::ReadReports(HANDLE output) {
    std::string pending;
    char piece[512];
    DWORD size = 0;

    // It fails once the program has ended.
    while (ReadFile(output, piece, sizeof(piece), &size, nullptr)) {
        pending.append(piece, size);

        for (size_t end = pending.find('\n'); end != std::string::npos; end = pending.find('\n')) {
            std::string report = pending.substr(0, end);
            pending.erase(0, end + 1);

            if (!report.empty() && report.back() == '\r') {
                report.pop_back();
            }

            Report(report);
        }
    }
}

void SpeechClient::Report(const std::string& report) {
    if (report == "ready") {
        const std::lock_guard<std::mutex> lock(mutex_);
        ready_ = IsCurrent();
    }

    failed_ = report.rfind(kError, 0) == 0;

    if (failed_) {
        CoreLogError("Coach Overlay: speech failed: %s", report.c_str() + strlen(kError));
    } else {
        CoreLog("Coach Overlay: speech: %s", report.c_str());
    }
}

void SpeechClient::MarkEnded() {
    const std::lock_guard<std::mutex> lock(mutex_);

    // After a change, the members are about the next program.
    if (IsCurrent()) {
        ended_ = true;
        ready_ = false;
    }
}
