// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "local_files_folder.h"

#include <windows.h>

#include <algorithm>
#include <cwchar>
#include <fstream>
#include <iterator>
#include <regex>

namespace {

    constexpr size_t kTimeChars = 15;  // yyyymmdd_hhmmss

    size_t TimeStart(const wchar_t* name) {
        return wcslen(name) + 1;
    }

    size_t TimeEnd(const wchar_t* name) {
        return TimeStart(name) + kTimeChars;
    }

    // 1 for a file without a number.
    long StemNumber(const std::wstring& file, const wchar_t* name) {
        const size_t end = TimeEnd(name);

        if (file.size() <= end || file[end] != L'-') {
            return 1;
        }

        return wcstol(file.c_str() + end + 1, nullptr, 10);
    }

    // With the number, if the file has one.
    size_t StemLength(const std::wstring& file, const wchar_t* name) {
        size_t length = TimeEnd(name);

        if (length < file.size() && file[length] == L'-') {
            length++;

            while (length < file.size() && file[length] >= L'0' && file[length] <= L'9') {
                length++;
            }
        }

        return length;
    }

    bool IsOlder(const std::wstring& file, const std::wstring& than, const wchar_t* name) {
        const size_t start = TimeStart(name);
        const int byTime = file.compare(start, kTimeChars, than, start, kTimeChars);

        if (byTime != 0) {
            return byTime < 0;
        }

        const long number = StemNumber(file, name), thanNumber = StemNumber(than, name);

        return number != thanNumber ? number < thanNumber : file < than;
    }

}

std::wstring SeedStem(const wchar_t* name, int i) {
    wchar_t stem[128];
    swprintf(stem, 128, L"%s_20260101_%06d", name, i);
    return stem;
}

bool StemsOfNextSeconds(
    const wchar_t* name,
    int count,
    std::vector<std::wstring>* stems,
    std::string* error
) {
    // Read once: a clock read for each file could leave a second out between two of them.
    SYSTEMTIME now;
    GetLocalTime(&now);
    FILETIME start;

    if (!SystemTimeToFileTime(&now, &start)) {
        *error = "SystemTimeToFileTime failed (error " + std::to_string(GetLastError()) + ")";
        return false;
    }

    ULARGE_INTEGER ticks;
    ticks.LowPart = start.dwLowDateTime;
    ticks.HighPart = start.dwHighDateTime;

    for (int i = 0; i < count; i++) {
        const FILETIME second = {ticks.LowPart, ticks.HighPart};
        SYSTEMTIME local;

        if (!FileTimeToSystemTime(&second, &local)) {
            *error = "FileTimeToSystemTime failed (error " + std::to_string(GetLastError()) + ")";
            return false;
        }

        wchar_t stem[128];

        swprintf(
            stem,
            std::size(stem),
            L"%s_%04d%02d%02d_%02d%02d%02d",
            name,
            local.wYear,
            local.wMonth,
            local.wDay,
            local.wHour,
            local.wMinute,
            local.wSecond
        );

        stems->push_back(stem);
        ticks.QuadPart += 10'000'000;  // 1 s, in 100 ns ticks
    }

    return true;
}

bool Touch(const fs::path& path, const char* text) {
    std::ofstream file(path, std::ios::binary);
    file << text;
    return file.good();
}

std::vector<std::wstring> NewFiles(const fs::path& dir, const std::vector<std::wstring>& files) {
    const std::vector<std::string> older = {kOlderText};
    std::vector<std::wstring> made;

    for (const std::wstring& file : files) {
        if (Lines(dir / file) != older) {
            made.push_back(file);
        }
    }

    return made;
}

std::vector<std::wstring> TimedFiles(const fs::path& dir, const wchar_t* name, const wchar_t* extension) {
    std::vector<std::wstring> files;
    std::error_code ec;

    if (!fs::is_directory(dir, ec)) {
        return files;
    }

    const std::wregex timed(std::wstring(name) + L"_\\d{8}_\\d{6}(-\\d+)?([_.].*)?");

    for (const fs::directory_entry& entry : fs::directory_iterator(dir, ec)) {
        const std::wstring file = entry.path().filename().wstring();
        const size_t extensionChars = wcslen(extension);

        const bool endsRight = file.size() > extensionChars
                               && _wcsicmp(file.c_str() + file.size() - extensionChars, extension) == 0;

        if (entry.is_regular_file() && endsRight && std::regex_match(file, timed)) {
            files.push_back(file);
        }
    }

    std::sort(files.begin(), files.end(), [name](const std::wstring& a, const std::wstring& b) {
        return IsOlder(a, b, name);
    });

    return files;
}

std::vector<std::wstring> StemsOf(const std::vector<std::wstring>& files, const wchar_t* name) {
    std::vector<std::wstring> stems;

    for (const std::wstring& file : files) {
        const std::wstring stem = file.substr(0, StemLength(file, name));

        if (stems.empty() || stems.back() != stem) {
            stems.push_back(stem);
        }
    }

    return stems;
}

std::vector<std::string> Lines(const fs::path& path) {
    std::vector<std::string> lines;
    std::ifstream file(path);
    std::string line;

    while (std::getline(file, line)) {
        lines.push_back(line);
    }

    return lines;
}

bool Exists(const fs::path& path) {
    std::error_code ec;
    return fs::exists(path, ec);
}

std::string MissingFiles(const fs::path& dir, const std::vector<const wchar_t*>& names) {
    std::string missing;

    for (const wchar_t* name : names) {
        if (!Exists(dir / name)) {
            missing += fs::path(name).string() + " ";
        }
    }

    return missing;
}

bool Contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}
