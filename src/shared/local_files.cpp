// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/local_files.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <iterator>
#include <string>
#include <vector>

namespace {

    // The files that match a pattern, one at a time. Closes the search at its end.
    class FileSearch {
    public:
        explicit FileSearch(const wchar_t* pattern)
            : search_(FindFirstFileW(pattern, &file_)),
              hasFile_(search_ != INVALID_HANDLE_VALUE) {}

        FileSearch(const FileSearch&) = delete;
        FileSearch& operator=(const FileSearch&) = delete;

        ~FileSearch() {
            if (search_ != INVALID_HANDLE_VALUE) {
                FindClose(search_);
            }
        }

        bool HasFile() const { return hasFile_; }
        const WIN32_FIND_DATAW& File() const { return file_; }
        void Next() { hasFile_ = FindNextFileW(search_, &file_) != FALSE; }

    private:
        WIN32_FIND_DATAW file_ = {};  // before search_, whose start fills it
        HANDLE search_;               // not a UniqueHandle: FindClose closes it, not CloseHandle
        bool hasFile_;
    };

    struct Kind {
        const wchar_t* folder;  // under %LOCALAPPDATA%\simoptix, or empty
        const wchar_t* name;
        const wchar_t* extension;  // empty: any
        int kept;                  // or kKeepAllFiles
    };

    // In LocalFileKind's order. Most kinds keep 10, as OBS keeps 10 of its own logs. A trace is 100-300 MB
    // per hour, a dump a few MB, a layer log a few KB, the full telemetry 0.3-0.9 GB per hour at 100 updates
    // a second. A recorded lap is a GB or more, and the demo plays only the newest, so only it is kept. A
    // corner reference (about 160 KB) is kept for each car and track.
    constexpr Kind kKinds[] = {
        {L"traces", L"trace", L".csv", 10},
        {L"", L"obs", L".dmp", 10},
        {L"", L"openxr_frame_source", L".log", 10},
        {L"recorded_laps", L"recorded_lap", L"", 1},
        {L"traces", L"full_telemetry", L".csv", 10},
        {L"references", L"corner_reference", L".bin", kKeepAllFiles},
    };

    constexpr size_t kTimeChars = 15;  // yyyymmdd_hhmmss

    const Kind& KindOf(LocalFileKind kind) {
        return kKinds[static_cast<int>(kind)];
    }

    // "%LOCALAPPDATA%\simoptix[\<folder>]", made if missing. False if it doesn't fit in `size` characters.
    bool Folder(const Kind& kind, wchar_t* path, size_t size) {
        const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", path, static_cast<DWORD>(size));

        if (n == 0 || n >= size) {
            return false;
        }

        if (wcscat_s(path, size, L"\\simoptix") != 0) {
            return false;
        }

        CreateDirectoryW(path, nullptr);  // fails harmlessly if it exists

        if (!kind.folder[0]) {
            return true;
        }

        if (wcscat_s(path, size, L"\\") != 0 || wcscat_s(path, size, kind.folder) != 0) {
            return false;
        }

        CreateDirectoryW(path, nullptr);
        return true;
    }

    // The length of the stem of `file` ("trace_20261109_133311" or "trace_20261109_133311-2"), or 0 if the
    // name is of another form: the kind's name, the time, perhaps '-' and a number, then '_' or '.', ending
    // in its extension.
    size_t StemLength(const Kind& kind, const wchar_t* file) {
        const size_t nameChars = wcslen(kind.name);
        size_t stem = nameChars + 1 + kTimeChars;
        const size_t fileChars = wcslen(file);
        const size_t extensionChars = wcslen(kind.extension);

        if (fileChars < stem + extensionChars || wcsncmp(file, kind.name, nameChars) != 0
            || file[nameChars] != L'_') {
            return 0;
        }

        for (size_t i = 0; i < kTimeChars; i++) {
            const wchar_t c = file[nameChars + 1 + i];
            const bool ok = i == 8 ? c == L'_' : c >= L'0' && c <= L'9';

            if (!ok) {
                return 0;
            }
        }

        if (file[stem] == L'-') {
            size_t digits = 0;

            while (file[stem + 1 + digits] >= L'0' && file[stem + 1 + digits] <= L'9') {
                digits++;
            }

            if (digits == 0) {
                return 0;
            }

            stem += 1 + digits;
        }

        if (fileChars < stem + extensionChars || (file[stem] != L'_' && file[stem] != L'.')) {
            return 0;
        }

        if (_wcsicmp(file + fileChars - extensionChars, kind.extension) != 0) {
            return 0;
        }

        return stem;
    }

    // The number of a stem of `kind` (StemLength): 1 for the first of its second, n for "-<n>".
    long StemNumber(const Kind& kind, const wchar_t* file) {
        const size_t second = wcslen(kind.name) + 1 + kTimeChars;

        return file[second] == L'-' ? wcstol(file + second + 1, nullptr, 10) : 1;
    }

    // Whether `a` is older than `b`, both files of `kind`: by their second, then by their number. The
    // files of one stem keep the order of their names.
    bool IsOlder(const Kind& kind, const std::wstring& a, const std::wstring& b) {
        const size_t time = wcslen(kind.name) + 1;
        const int bySecond = a.compare(time, kTimeChars, b, time, kTimeChars);

        if (bySecond != 0) {
            return bySecond < 0;
        }

        const long numberA = StemNumber(kind, a.c_str()), numberB = StemNumber(kind, b.c_str());

        return numberA != numberB ? numberA < numberB : a < b;
    }

    // The highest number of the stems of `kind` in `folder` that have the second `second`
    // ("trace_20261109_133311"), or 0 if no file has it. Windows' own calls only (NewLocalFilePath).
    long LastNumber(const Kind& kind, const wchar_t* folder, const wchar_t* second) {
        wchar_t pattern[MAX_PATH];

        if (swprintf(pattern, std::size(pattern), L"%s\\%s*", folder, second) < 0) {
            return 0;  // never: the caller's path is shorter
        }

        const size_t secondChars = wcslen(second);
        long last = 0;

        // The pattern also matches the files' short names: the long name decides.
        for (FileSearch search(pattern); search.HasFile(); search.Next()) {
            const wchar_t* name = search.File().cFileName;

            if (StemLength(kind, name) != 0 && wcsncmp(name, second, secondChars) == 0) {
                last = std::max(last, StemNumber(kind, name));
            }
        }

        return last;
    }

    // Every file of `kind` in `folder`, oldest first.
    std::vector<std::wstring> FilesOf(const Kind& kind, const std::wstring& folder) {
        const std::wstring pattern = folder + L"\\" + kind.name + L"_*";
        std::vector<std::wstring> files;

        for (FileSearch search(pattern.c_str()); search.HasFile(); search.Next()) {
            const WIN32_FIND_DATAW& file = search.File();

            if (!(file.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && StemLength(kind, file.cFileName)) {
                files.push_back(file.cFileName);
            }
        }

        std::sort(files.begin(), files.end(), [&kind](const std::wstring& a, const std::wstring& b) {
            return IsOlder(kind, a, b);
        });

        return files;
    }

    // The kind's stems, oldest first, from its files (FilesOf).
    std::vector<std::wstring> StemsOf(const Kind& kind, const std::vector<std::wstring>& files) {
        std::vector<std::wstring> stems;

        for (const std::wstring& file : files) {
            std::wstring stem = file.substr(0, StemLength(kind, file.c_str()));

            if (stems.empty() || stems.back() != stem) {
                stems.push_back(std::move(stem));
            }
        }

        return stems;
    }

}

int LocalFilesKept(LocalFileKind kind) {
    return KindOf(kind).kept;
}

bool NewLocalFilePath(LocalFileKind kind, wchar_t* path, size_t size) {
    const Kind& kindInfo = KindOf(kind);

    if (!Folder(kindInfo, path, size)) {
        return false;
    }

    SYSTEMTIME t;
    GetLocalTime(&t);
    const size_t folderChars = wcslen(path);

    const int n = swprintf(
        path + folderChars,
        size - folderChars,
        L"\\%s_%04d%02d%02d_%02d%02d%02d",
        kindInfo.name,
        t.wYear,
        t.wMonth,
        t.wDay,
        t.wHour,
        t.wMinute,
        t.wSecond
    );

    if (n <= 0) {
        return false;
    }

    // A later stem of the second adds its number: one more than the highest so far.
    path[folderChars] = 0;
    const long last = LastNumber(kindInfo, path, path + folderChars + 1);
    path[folderChars] = L'\\';

    if (last == 0) {
        return true;
    }

    const size_t used = folderChars + n;

    return swprintf(path + used, size - used, L"-%ld", last + 1) > 0;
}

int PruneLocalFiles(LocalFileKind kind, int room) {
    const Kind& kindInfo = KindOf(kind);
    wchar_t folder[MAX_PATH];

    if (!Folder(kindInfo, folder, MAX_PATH)) {
        return 0;
    }

    const std::vector<std::wstring> files = FilesOf(kindInfo, folder);
    const std::vector<std::wstring> stems = StemsOf(kindInfo, files);
    const int excess = static_cast<int>(stems.size()) + room - kindInfo.kept;

    if (excess <= 0) {
        return 0;
    }

    const std::vector<std::wstring> doomed(
        stems.begin(),
        stems.begin() + std::min<size_t>(excess, stems.size())
    );
    int deleted = 0;

    for (const std::wstring& stem : doomed) {
        bool all = true;

        for (const std::wstring& file : files) {
            if (file.compare(0, stem.size(), stem) == 0
                && StemLength(kindInfo, file.c_str()) == stem.size()) {
                all = DeleteFileW((std::wstring(folder) + L"\\" + file).c_str()) && all;  // in use: stays
            }
        }

        deleted += all;
    }

    return deleted;
}

bool NamedLocalFilePath(LocalFileKind kind, const char* name, wchar_t* path, size_t size) {
    const Kind& kindInfo = KindOf(kind);

    if (!Folder(kindInfo, path, size)) {
        return false;
    }

    wchar_t wide[128] = {};  // MultiByteToWideChar doesn't add the end when the length is given
    const int room = static_cast<int>(std::size(wide)) - 1;
    const int bytes = static_cast<int>(strnlen(name, room));

    if (bytes > 0 && MultiByteToWideChar(CP_UTF8, 0, name, bytes, wide, room) == 0) {
        return false;
    }

    for (wchar_t* c = wide; *c; c++) {
        if (*c < 32 || wcschr(L"<>:\"/\\|?*", *c)) {
            *c = L'_';
        }
    }

    const size_t used = wcslen(path);

    return swprintf(path + used, size - used, L"\\%s_%s%s", kindInfo.name, wide, kindInfo.extension) > 0;
}

bool NewestLocalFile(LocalFileKind kind, wchar_t* path, size_t size) {
    const Kind& kindInfo = KindOf(kind);
    wchar_t folder[MAX_PATH];

    if (!Folder(kindInfo, folder, MAX_PATH)) {
        return false;
    }

    const std::vector<std::wstring> files = FilesOf(kindInfo, folder);

    if (files.empty()) {
        return false;
    }

    const std::wstring newest = std::wstring(folder) + L"\\" + files.back();

    if (newest.size() >= size) {
        return false;
    }

    wcscpy_s(path, size, newest.c_str());
    return true;
}
