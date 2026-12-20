// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "model_files.h"

#include <windows.h>
#include <bcrypt.h>
#include <winhttp.h>

#include <cstdint>
#include <cstdio>
#include <memory>
#include <type_traits>
#include <vector>

#include "shared/unique_handle.h"

namespace fs = std::filesystem;

namespace {

    struct ModelFile {
        const wchar_t* name;
        uint64_t size;  // bytes
        const char* sha256;
    };

    // sherpa-onnx's kokoro-multi-lang-v1_0, without the files for Chinese.
    constexpr ModelFile kModelFiles[] = {
        {L"tokens.txt", 687, "6ebb6bb288f20f3ae8d004d3c2ca27697da27c037d75e81a60e2a6a663f95425"},
        {L"lexicon-us-en.txt", 5956885, "7daaab53a181be9885b853a8582bf1838186317e5dadacbcef9c426d6fa0da14"},
        {L"lexicon-gb-en.txt", 6366635, "c4cbb37316f62210dff52718a7afcaae24f50c032cc75ab47ae67b831d1049e7"},
        {L"voices.bin", 28200960, "1c5a5b983d3d50d8586d437a51f3faa2da7919ce76a013c081e65671a3447c29"},
        {L"model.onnx", 325560556, "b40f62b166ac8164b0627ef48a0b358eda0985e272fb03ef5252e7206305da11"},
    };

    constexpr wchar_t kMutexName[] = L"Local\\simoptix_speech_model";
    constexpr DWORD kMutexWaitMs = 200;       // between two looks at `stop`
    constexpr int kNetworkTimeoutMs = 15000;  // for each step of a download
    constexpr size_t kPieceBytes = 1 << 18;

    struct CloseInternet {
        void operator()(void* handle) const { WinHttpCloseHandle(handle); }
    };

    using InternetHandle = std::unique_ptr<void, CloseInternet>;

    std::string FailedCall(const char* call, DWORD code) {
        char text[96];
        snprintf(text, sizeof(text), "%s failed (%lu)", call, code);
        return text;
    }

    // SHA-256 of data that comes in pieces, with Windows' own implementation.
    class Sha256 {
    public:
        Sha256() { ok_ = BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE, &hash_, nullptr, 0, nullptr, 0, 0) >= 0; }
        ~Sha256() {
            if (hash_) {
                BCryptDestroyHash(hash_);
            }
        }
        Sha256(const Sha256&) = delete;
        Sha256& operator=(const Sha256&) = delete;

        void Add(const uint8_t* data, size_t size) {
            ok_ = ok_ && BCryptHashData(hash_, const_cast<PUCHAR>(data), static_cast<ULONG>(size), 0) >= 0;
        }

        // In lower-case hex. Empty if Windows couldn't compute it, which matches no file.
        std::string Finish() {
            uint8_t digest[32] = {};
            ok_ = ok_ && BCryptFinishHash(hash_, digest, sizeof(digest), 0) >= 0;

            if (!ok_) {
                return {};
            }

            std::string text;

            for (const uint8_t byte : digest) {
                char hex[3];
                snprintf(hex, sizeof(hex), "%02x", byte);
                text += hex;
            }

            return text;
        }

    private:
        BCRYPT_HASH_HANDLE hash_ = nullptr;
        bool ok_ = false;
    };

    // Holds the files for this program, so that a second one doesn't write them at the same time.
    class ModelLock {
    public:
        ModelLock() : mutex_(CreateMutexW(nullptr, FALSE, kMutexName)) {}
        ~ModelLock() {
            if (held_) {
                ReleaseMutex(mutex_.Get());
            }
        }
        ModelLock(const ModelLock&) = delete;
        ModelLock& operator=(const ModelLock&) = delete;

        // False when `stop` became true first, or Windows has no mutex for it.
        bool Take(const std::atomic<bool>& stop) {
            while (mutex_ && !held_ && !stop) {
                const DWORD waited = WaitForSingleObject(mutex_.Get(), kMutexWaitMs);

                if (waited == WAIT_FAILED) {
                    return false;
                }

                // Abandoned: the other program ended while it wrote a file. The checks below find that.
                held_ = waited == WAIT_OBJECT_0 || waited == WAIT_ABANDONED;
            }

            return held_;
        }

    private:
        UniqueHandle mutex_;
        bool held_ = false;
    };

    // Whether `path` is the file, whole and unchanged. The size first, because it costs nothing.
    bool IsGood(const fs::path& path, const ModelFile& file, const std::atomic<bool>& stop) {
        std::error_code ec;

        if (fs::file_size(path, ec) != file.size || ec) {
            return false;
        }

        const UniqueHandle input(CreateFileW(
            path.c_str(),
            GENERIC_READ,
            FILE_SHARE_READ,
            nullptr,
            OPEN_EXISTING,
            FILE_FLAG_SEQUENTIAL_SCAN,
            nullptr
        ));

        if (!input) {
            return false;
        }

        std::vector<uint8_t> piece(kPieceBytes);
        Sha256 hash;
        DWORD size = 0;

        do {
            if (stop || !ReadFile(input.Get(), piece.data(), kPieceBytes, &size, nullptr)) {
                return false;
            }

            hash.Add(piece.data(), size);
        } while (size > 0);

        return hash.Finish() == file.sha256;
    }

    // Reports the share of all the bytes to download, once for each whole percent.
    class Progress {
    public:
        Progress(uint64_t total, const std::function<void(int)>& report) : total_(total), report_(report) {}

        void Add(uint64_t bytes) {
            done_ += bytes;
            const int percent = static_cast<int>(done_ * 100 / total_);

            if (percent != percent_) {
                percent_ = percent;
                report_(percent);
            }
        }

    private:
        uint64_t total_;
        uint64_t done_ = 0;
        int percent_ = 0;
        const std::function<void(int)>& report_;
    };

    // The answer to a GET request for one file.
    struct Download {
        InternetHandle session;
        InternetHandle connection;
        InternetHandle request;
    };

    bool OpenDownload(const std::wstring& address, Download* out, std::string* error) {
        wchar_t host[256] = {};
        wchar_t path[1024] = {};
        URL_COMPONENTS parts = {};
        parts.dwStructSize = sizeof(parts);
        parts.lpszHostName = host;
        parts.dwHostNameLength = static_cast<DWORD>(std::size(host));
        parts.lpszUrlPath = path;
        parts.dwUrlPathLength = static_cast<DWORD>(std::size(path));

        if (!WinHttpCrackUrl(address.c_str(), 0, 0, &parts)) {
            *error = FailedCall("WinHttpCrackUrl", GetLastError());
            return false;
        }

        out->session.reset(
            WinHttpOpen(L"SimOptix", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0)
        );

        if (!out->session) {
            *error = FailedCall("WinHttpOpen", GetLastError());
            return false;
        }

        const BOOL timed = WinHttpSetTimeouts(
            out->session.get(),
            kNetworkTimeoutMs,
            kNetworkTimeoutMs,
            kNetworkTimeoutMs,
            kNetworkTimeoutMs
        );

        if (!timed) {
            *error = FailedCall("WinHttpSetTimeouts", GetLastError());
            return false;
        }

        out->connection.reset(WinHttpConnect(out->session.get(), host, parts.nPort, 0));

        if (!out->connection) {
            *error = FailedCall("WinHttpConnect", GetLastError());
            return false;
        }

        const DWORD flags = parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0;
        out->request.reset(
            WinHttpOpenRequest(out->connection.get(), L"GET", path, nullptr, nullptr, nullptr, flags)
        );

        if (!out->request) {
            *error = FailedCall("WinHttpOpenRequest", GetLastError());
            return false;
        }

        if (!WinHttpSendRequest(out->request.get(), nullptr, 0, nullptr, 0, 0, 0)) {
            *error = FailedCall("WinHttpSendRequest", GetLastError());
            return false;
        }

        if (!WinHttpReceiveResponse(out->request.get(), nullptr)) {
            *error = FailedCall("WinHttpReceiveResponse", GetLastError());
            return false;
        }

        DWORD status = 0;
        DWORD size = sizeof(status);
        const BOOL answered = WinHttpQueryHeaders(
            out->request.get(),
            WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            nullptr,
            &status,
            &size,
            nullptr
        );

        if (!answered) {
            *error = FailedCall("WinHttpQueryHeaders", GetLastError());
            return false;
        }

        if (status != HTTP_STATUS_OK) {
            *error = "the server answered " + std::to_string(status);
            return false;
        }

        return true;
    }

    // Writes the file's bytes to `path`, and checks them.
    bool SaveDownload(
        const Download& download,
        const ModelFile& file,
        const fs::path& path,
        const std::atomic<bool>& stop,
        Progress* progress,
        std::string* error
    ) {
        const UniqueHandle output(CreateFileW(
            path.c_str(),
            GENERIC_WRITE,
            0,
            nullptr,
            CREATE_ALWAYS,
            FILE_ATTRIBUTE_NORMAL,
            nullptr
        ));

        if (!output) {
            *error = FailedCall("CreateFile", GetLastError());
            return false;
        }

        std::vector<uint8_t> piece(kPieceBytes);
        Sha256 hash;
        uint64_t received = 0;

        for (;;) {
            DWORD size = 0;

            if (stop) {
                *error = "stopped";
                return false;
            }

            if (!WinHttpReadData(download.request.get(), piece.data(), kPieceBytes, &size)) {
                *error = FailedCall("WinHttpReadData", GetLastError());
                return false;
            }

            if (size == 0) {
                break;
            }

            received += size;

            if (received > file.size) {
                break;
            }

            DWORD written = 0;

            if (!WriteFile(output.Get(), piece.data(), size, &written, nullptr)) {
                *error = FailedCall("WriteFile", GetLastError());
                return false;
            }

            hash.Add(piece.data(), size);
            progress->Add(size);
        }

        if (received != file.size || hash.Finish() != file.sha256) {
            *error = "the download isn't the expected file";
            return false;
        }

        return true;
    }

    bool DownloadFile(
        const ModelFilesRequest& request,
        const ModelFile& file,
        Progress* progress,
        std::string* error
    ) {
        const fs::path path = request.folder / file.name;
        fs::path unchecked = path;
        unchecked += L".part";

        Download download;
        bool ok = OpenDownload(request.address + L"/" + file.name, &download, error)
                  && SaveDownload(download, file, unchecked, *request.stop, progress, error);

        if (ok && !MoveFileExW(unchecked.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            *error = FailedCall("MoveFileEx", GetLastError());
            ok = false;
        }

        if (!ok) {
            (void)DeleteFileW(unchecked.c_str());  // the next download replaces one that stays
            *error = fs::path(file.name).u8string() + ": " + *error;
        }

        return ok;
    }

}

bool PrepareModelFiles(const ModelFilesRequest& request, std::string* error) {
    ModelLock lock;

    if (!lock.Take(*request.stop)) {
        *error = "another program holds the model's files";
        return false;
    }

    std::error_code ec;
    fs::create_directories(request.folder, ec);

    if (ec) {
        *error = "can't make the folder " + request.folder.u8string() + " (" + std::to_string(ec.value())
                 + ")";
        return false;
    }

    std::vector<const ModelFile*> missing;
    uint64_t total = 0;

    for (const ModelFile& file : kModelFiles) {
        if (!IsGood(request.folder / file.name, file, *request.stop)) {
            missing.push_back(&file);
            total += file.size;
        }
    }

    Progress progress(total, request.downloaded);

    for (const ModelFile* file : missing) {
        if (*request.stop) {
            *error = "stopped";
            return false;
        }

        if (!DownloadFile(request, *file, &progress, error)) {
            return false;
        }
    }

    return true;
}
