// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "openxr_layer_log.h"

#include <windows.h>
#include <share.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>

#include "shared/local_files.h"
#include "shared/log.h"
#include "shared/unique_handle.h"

namespace {

    // The buffer holds 64 lines, which is plenty, because the layer logs a few lines per minute. At most 48
    // of them are held until a reader connects, so that 16 stay free for failures.
    constexpr int kMaxLines = 64;
    constexpr int kMaxHeld = 48;
    constexpr int kLineChars = 320;  // with the time of day in front

    // How long a game thread tries the buffer's lock before it skips its line. The lock is held only
    // while a line is copied into the buffer or while the writer thread copies the buffer out (at most 20
    // KB), which takes microseconds. A line is skipped only if the lock stays held longer, for example
    // because Windows preempted the thread that holds it.
    constexpr int64_t kLockWaitUs = 200;

    // The mode decides what the log does with a line that isn't a failure.
    enum Mode : int {
        kHold,   // no reader has connected yet: the line is buffered until one does
        kWrite,  // a connected reader has Debug on, or the last reader had it on when it disconnected
        kDrop,   // every connected reader has Debug off, or the last reader had it off
    };

    struct Lines {
        int count = 0;
        bool failure[kMaxLines] = {};  // a failure is written in every mode
        char text[kMaxLines][kLineChars];
    };

    // The readers' state and the resulting Mode, in one atomic value, so that two readers calling
    // SetLogReader from different threads can't overwrite each other's update. Bit 2r is set while reader r
    // (LayerLogReader) is connected, bit 2r + 1 while it has Debug on, and the bits from kModeShift hold the
    // Mode.
    constexpr uint32_t kConnectedBits = 0x5, kDebugBits = 0xA, kModeShift = 4;
    std::atomic<uint32_t> g_state{kHold << kModeShift};

    int ModeOf(uint32_t state) {
        return static_cast<int>(state >> kModeShift);
    }

    int ModeNow() {
        return ModeOf(g_state.load());
    }

    // The buffer of lines that wait to be written, or that are held until a reader connects. The game's
    // threads add lines with TryLockBriefly, so they never wait longer than kLockWaitUs. The writer thread
    // takes the lines with a short lock, and copies at most 20 KB while it holds the lock.
    std::mutex g_pendingMutex;
    Lines g_pending;
    std::atomic<uint32_t> g_skipped{0};  // lines skipped because the lock was held or the buffer was full
    HANDLE g_wake = nullptr;             // set when a line is ready, and the writer thread waits on it
    bool g_started = false;              // StartLayerLog succeeded
    std::atomic<bool> g_writerStarted{false};  // StartWriter ran, whether or not the thread started

    // Starts the writer thread if it hasn't started, and wakes it. Defined after the thread's function.
    void WakeWriter();

    // The path of this program start's log, set once by NoteDllLoaded or the writer thread.
    wchar_t g_path[MAX_PATH] = {};

    // The writer thread's own.
    FILE* g_file = nullptr;
    Lines g_writing;

    // This start's log's path in g_path, made once.
    bool MakePath() {
        if (g_path[0]) {
            return true;
        }

        if (!NewLocalFilePath(LocalFileKind::kLayerLog, g_path, MAX_PATH)
            || wcscat_s(g_path, MAX_PATH, L".log") != 0) {
            g_path[0] = L'\0';
            return false;
        }

        return true;
    }

    // Takes `lock` if it becomes free within kLockWaitUs, and returns whether it did. It spins rather than
    // waits, so that the game's thread doesn't sleep.
    bool TryLockBriefly(std::unique_lock<std::mutex>& lock) {
        if (lock.try_lock()) {
            return true;
        }

        LARGE_INTEGER frequency, start, now;
        QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&start);
        const int64_t limit = frequency.QuadPart * kLockWaitUs / 1000000;

        do {
            YieldProcessor();

            if (lock.try_lock()) {
                return true;
            }

            QueryPerformanceCounter(&now);
        } while (now.QuadPart - start.QuadPart < limit);

        return false;
    }

    // The caller holds g_pendingMutex.
    void Push(bool failure, const char* text) {
        g_pending.failure[g_pending.count] = failure;
        strncpy_s(g_pending.text[g_pending.count], kLineChars, text, _TRUNCATE);
        g_pending.count++;
    }

    void Add(bool failure, const char* message) {
        const int mode = ModeNow();
        if (!failure && mode == kDrop) {
            return;
        }
        SYSTEMTIME t;
        GetLocalTime(&t);
        char line[kLineChars];
        snprintf(
            line,
            sizeof(line),
            "%02d:%02d:%02d.%03d  %s",
            t.wHour,
            t.wMinute,
            t.wSecond,
            t.wMilliseconds,
            message
        );

        const int room = failure || mode == kWrite ? kMaxLines : kMaxHeld;
        std::unique_lock<std::mutex> lock(g_pendingMutex, std::defer_lock);
        if (!TryLockBriefly(lock) || g_pending.count >= room) {
            g_skipped++;
            return;
        }
        Push(failure, line);
        lock.unlock();

        if (failure || mode == kWrite) {
            WakeWriter();
        }
    }

    void AddLine(const char* message) {
        Add(false, message);
    }

    void AddFailure(const char* message) {
        Add(true, message);
    }

    void Discard(const char*) {}

    // The caller holds g_pendingMutex. Moves the lines to write now into g_writing, keeps the lines that are
    // still held, and discards the rest.
    void TakeLines(int mode) {
        g_writing.count = 0;
        int kept = 0;

        for (int i = 0; i < g_pending.count; i++) {
            if (g_pending.failure[i] || mode == kWrite) {
                memcpy(g_writing.text[g_writing.count++], g_pending.text[i], kLineChars);
            } else if (mode == kHold) {
                if (kept != i) {
                    g_pending.failure[kept] = false;
                    memcpy(g_pending.text[kept], g_pending.text[i], kLineChars);
                }
                kept++;
            }
        }

        g_pending.count = kept;
    }

    // Opens the log file when the first line is written, deletes the oldest logs, and returns how many it
    // deleted in `deleted`.
    bool OpenLog(int* deleted) {
        if (g_file) {
            return true;
        }
        if (!MakePath()) {
            return false;
        }

        g_file = _wfsopen(g_path, L"a", _SH_DENYWR);
        if (!g_file) {
            return false;
        }

        *deleted = PruneLocalFiles(LocalFileKind::kLayerLog, 0);
        return true;
    }

    DWORD WINAPI WriterThread(void*) {
        try {
            uint32_t skippedReported = 0;

            for (;;) {
                WaitForSingleObject(g_wake, INFINITE);
                {
                    std::lock_guard<std::mutex> lock(g_pendingMutex);
                    TakeLines(ModeNow());
                }

                int deleted = 0;
                if (g_writing.count == 0 || !OpenLog(&deleted)) {
                    continue;
                }

                for (int i = 0; i < g_writing.count; i++) {
                    fprintf(g_file, "%s\n", g_writing.text[i]);
                }
                if (deleted > 0) {
                    fprintf(g_file, "(%d older log(s) deleted)\n", deleted);
                }
                const uint32_t skipped = g_skipped.load();
                if (skipped != skippedReported) {
                    fprintf(
                        g_file,
                        "(%u log line(s) skipped so far: the buffer was locked for too long, or full)\n",
                        skipped
                    );
                    skippedReported = skipped;
                }

                fflush(g_file);  // the game may be closed or crash at any moment
            }
        } catch (...) {
            SetCoreLog(Discard);
            SetCoreLogError(Discard);
        }

        return 0;
    }

    // Starts the writer thread once, when the first line is to be written. Until then nothing holds the
    // DLL, so a program that only makes an OpenXR instance, or a game start that no source reads and that
    // has no failure, lets the OpenXR loader unload it. The writer then runs until the program exits, so
    // the DLL must stay loaded that long, even if the loader lets go of it when the program destroys its
    // instance. On a game's thread, it runs at most once, for the first failure.
    void StartWriter() {
        if (g_writerStarted.exchange(true)) {
            return;
        }

        HMODULE self = nullptr;
        const BOOL pinned = GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(&StartWriter),
            &self
        );

        if (!pinned) {
            return;
        }

        // The handle is closed when this function returns, and the thread keeps running.
        const UniqueHandle thread(CreateThread(nullptr, 0, WriterThread, nullptr, 0, nullptr));
    }

    void WakeWriter() {
        StartWriter();
        SetEvent(g_wake);
    }

}

void NoteDllLoaded() {
    MakePath();  // names the file after the time the DLL was loaded

    wchar_t exe[MAX_PATH];
    if (!GetModuleFileNameW(nullptr, exe, MAX_PATH)) {
        exe[0] = L'\0';
    }
    SYSTEMTIME t;
    GetLocalTime(&t);
    char line[kLineChars];  // holds the program's path, which tells the game apart from the check program
    snprintf(
        line,
        sizeof(line),
        "%04d-%02d-%02d %02d:%02d:%02d.%03d  loaded into process %lu, %ls",
        t.wYear,
        t.wMonth,
        t.wDay,
        t.wHour,
        t.wMinute,
        t.wSecond,
        t.wMilliseconds,
        GetCurrentProcessId(),
        exe
    );

    const std::lock_guard<std::mutex> lock(g_pendingMutex);
    if (g_pending.count < kMaxLines) {
        Push(false, line);
    }
}

bool StartLayerLog() {
    if (g_started) {
        return true;
    }
    SetCoreLog(Discard);  // never stdout: the program owns it
    SetCoreLogError(Discard);

    // An auto-reset event, never closed: the writer thread waits on it until the program exits.
    g_wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!g_wake) {
        return false;
    }

    g_started = true;
    SetCoreLog(AddLine);
    SetCoreLogError(AddFailure);
    return true;
}

void SetLogReader(LayerLogReader reader, bool connected, bool debug) {
    const int shift = 2 * static_cast<int>(reader);
    const uint32_t readerMask = 3u << shift;
    const uint32_t readerBits = ((connected ? 1u : 0u) | (connected && debug ? 2u : 0u)) << shift;
    uint32_t state = g_state.load();
    uint32_t next = 0;

    // With no reader connected, the mode stays as it was, so the last lines of a session that a reader with
    // Debug on was reading are still written.
    do {
        const uint32_t readers = (state & (kConnectedBits | kDebugBits) & ~readerMask) | readerBits;
        int mode = ModeOf(state);

        if (readers & kDebugBits) {
            mode = kWrite;
        } else if (readers & kConnectedBits) {
            mode = kDrop;
        }

        next = readers | static_cast<uint32_t>(mode) << kModeShift;
    } while (!g_state.compare_exchange_weak(state, next));

    if (ModeOf(next) != ModeOf(state)) {
        WakeWriter();  // the writer thread now writes or discards the buffered lines
    }
}
