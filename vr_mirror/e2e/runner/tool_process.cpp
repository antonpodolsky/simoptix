// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "tool_process.h"

#include <tlhelp32.h>

#include <fstream>
#include <sstream>

#include "vr_mirror/frame_sources/openxr/openxr_share.h"

namespace {

    HWND FindToolWindow(DWORD pid) {
        struct Ctx {
            DWORD pid;
            HWND found;
        } ctx = {pid, nullptr};

        EnumWindows(
            [](HWND h, LPARAM lp) -> BOOL {
                auto* c = reinterpret_cast<Ctx*>(lp);
                DWORD p = 0;
                GetWindowThreadProcessId(h, &p);
                wchar_t cls[64];
                GetClassNameW(h, cls, 64);

                if (p == c->pid && wcscmp(cls, L"SimOptixVrMirror") == 0 && IsWindowVisible(h)) {
                    c->found = h;
                    return FALSE;
                }

                return TRUE;
            },
            reinterpret_cast<LPARAM>(&ctx)
        );

        return ctx.found;
    }

}

bool IsRunning(const wchar_t* exe) {
    const UniqueHandle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    PROCESSENTRY32W entry = {sizeof(entry)};

    if (!snapshot || !Process32FirstW(snapshot.Get(), &entry)) {
        return false;
    }

    do {
        if (_wcsicmp(entry.szExeFile, exe) == 0) {
            return true;
        }
    } while (Process32NextW(snapshot.Get(), &entry));

    return false;
}

bool EndChildrenWithThisProcess() {
    // Never closed: this process is in the job too, so closing it would end this process with
    // another exit code. Windows closes it after this process has exited, and then ends the rest.
    const HANDLE job = CreateJobObjectW(nullptr, nullptr);

    if (!job) {
        return false;
    }

    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits = {};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;

    if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits))
        || !AssignProcessToJobObject(job, GetCurrentProcess())) {
        CloseHandle(job);  // this process isn't in it yet
        return false;
    }

    return true;
}

bool ToolProcess::Launch(const fs::path& dir, const fs::path& exe, const fs::path& scenarioFile) {
    // Environment: inherit, plus the fake runtime's settings and the test hook.
    std::wstring env;

    for (wchar_t* e = GetEnvironmentStringsW(); *e; e += wcslen(e) + 1) {
        env += std::wstring(e) + L'\0';
    }

    env += L"SIMOPTIX_FAKE_PVR_SCENARIO=" + scenarioFile.wstring() + L'\0';
    env += L"SIMOPTIX_VR_MIRROR_SERVER_EXE=" + exe.filename().wstring() + L'\0';
    env += L"SIMOPTIX_VR_MIRROR_TRACE=" + (dir / L"tool_frames.csv").wstring() + L'\0';
    env += L'\0';

    SECURITY_ATTRIBUTES sa = {sizeof(sa), nullptr, TRUE};

    UniqueHandle logFile(CreateFileW(
        (dir / L"tool.log").c_str(),
        GENERIC_WRITE,
        FILE_SHARE_READ,
        &sa,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    ));

    STARTUPINFOW si = {sizeof(si)};
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = si.hStdError = logFile.Get();
    std::wstring cmd = L"\"" + exe.wstring() + L"\"";
    PROCESS_INFORMATION started = {};

    const BOOL ok = CreateProcessW(
        exe.c_str(),
        cmd.data(),
        nullptr,
        nullptr,
        TRUE,
        CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT,
        env.data(),
        dir.c_str(),
        &si,
        &started
    );

    logFile.Reset();  // the child has its own copy

    if (!ok) {
        return false;
    }

    process_.Reset(started.hProcess);
    const UniqueHandle thread(started.hThread);

    for (int i = 0; i < 100 && !window_; i++) {
        if (WaitForSingleObject(process_.Get(), 100) == WAIT_OBJECT_0) {
            return false;
        }

        window_ = FindToolWindow(started.dwProcessId);
    }

    return window_ != nullptr;
}

void ToolProcess::Close() {
    if (window_) {
        PostMessageW(window_, WM_CLOSE, 0, 0);
    }

    if (process_ && WaitForSingleObject(process_.Get(), 8000) != WAIT_OBJECT_0) {
        TerminateProcess(process_.Get(), 1);
    }

    process_.Reset();
    window_ = nullptr;
}

bool FakeGameProcess::Launch(
    const fs::path& dir,
    const fs::path& exe,
    const fs::path& scenarioFile,
    const std::wstring& stopEvent,
    const std::vector<std::wstring>& set
) {
    stop_.Reset(CreateEventW(nullptr, TRUE, FALSE, stopEvent.c_str()));

    if (!stop_) {
        return false;
    }

    // Builds this program's environment, where each NAME=value in `set` replaces the variable of that name.
    auto isSet = [&](const std::wstring& entry) {
        for (const std::wstring& s : set) {
            const size_t name = s.find(L'=') + 1;

            if (_wcsnicmp(entry.c_str(), s.c_str(), name) == 0) {
                return true;
            }
        }

        return false;
    };

    std::wstring env;

    for (wchar_t* e = GetEnvironmentStringsW(); *e; e += wcslen(e) + 1) {
        if (!isSet(e)) {
            env += std::wstring(e) + L'\0';
        }
    }

    for (const std::wstring& s : set) {
        env += s + L'\0';
    }

    env += L"SIMOPTIX_FAKE_OPENXR_SCENARIO=" + scenarioFile.wstring() + L'\0';
    env += L'\0';
    SECURITY_ATTRIBUTES sa = {sizeof(sa), nullptr, TRUE};

    UniqueHandle logFile(CreateFileW(
        (dir / L"fake_openxr.out").c_str(),
        GENERIC_WRITE,
        FILE_SHARE_READ,
        &sa,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    ));

    STARTUPINFOW si = {sizeof(si)};
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = si.hStdError = logFile.Get();
    std::wstring cmd = L"\"" + exe.wstring() + L"\"";
    PROCESS_INFORMATION started = {};

    const BOOL ok = CreateProcessW(
        exe.c_str(),
        cmd.data(),
        nullptr,
        nullptr,
        TRUE,
        CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT,
        env.data(),
        dir.c_str(),
        &si,
        &started
    );

    if (!ok) {
        return false;
    }

    process_.Reset(started.hProcess);
    const UniqueHandle thread(started.hThread);

    return true;
}

void FakeGameProcess::Stop() {
    if (stop_) {
        SetEvent(stop_.Get());
    }

    if (process_ && WaitForSingleObject(process_.Get(), 10000) != WAIT_OBJECT_0) {
        TerminateProcess(process_.Get(), 1);
    }

    process_.Reset();
    stop_.Reset();
}

bool FakeGameProcess::HasEnded() const {
    return process_ && WaitForSingleObject(process_.Get(), 0) == WAIT_OBJECT_0;
}

std::string FakeGameOutput(const fs::path& dir) {
    std::ifstream file(dir / "fake_openxr.out");
    std::ostringstream text;
    text << file.rdbuf();

    return text.str();
}

bool LayerMemoryExists() {
    const UniqueHandle mapping(OpenFileMappingW(FILE_MAP_READ, FALSE, openxr_share::kMappingName));
    return static_cast<bool>(mapping);
}
