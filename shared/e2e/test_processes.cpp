// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/e2e/test_processes.h"

#include <windows.h>
#include <tlhelp32.h>

#include "shared/unique_handle.h"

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
