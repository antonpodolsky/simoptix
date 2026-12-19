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
    constexpr const wchar_t* kSeedDate = L"20260101";

    // The number of a timed file's stem: 1 without one.
    long StemNumber(const std::wstring& file, const wchar_t* name) {
        const size_t second = wcslen(name) + 1 + kTimeChars;

        return file.size() > second && file[second] == L'-' ? wcstol(file.c_str() + second + 1, nullptr, 10)
                                                            : 1;
    }

    // Whether `a` is older than `b`: by their second, then by their number, then by the rest of their names.
    bool IsOlder(const std::wstring& a, const std::wstring& b, const wchar_t* name) {
        const size_t time = wcslen(name) + 1;
        const int bySecond = a.compare(time, kTimeChars, b, time, kTimeChars);

        if (bySecond != 0) {
            return bySecond < 0;
        }

        const long numberA = StemNumber(a, name), numberB = StemNumber(b, name);

        return numberA != numberB ? numberA < numberB : a < b;
    }

    // The length of a timed file's stem.
    size_t StemLength(const std::wstring& file, const wchar_t* name) {
        size_t stem = wcslen(name) + 1 + kTimeChars;

        if (stem < file.size() && file[stem] == L'-') {
            stem++;

            while (stem < file.size() && file[stem] >= L'0' && file[stem] <= L'9') {
                stem++;
            }
        }

        return stem;
    }

}

std::wstring SeedStem(const wchar_t* name, int i) {
    wchar_t stem[128];
    swprintf(stem, std::size(stem), L"%s_%s_%06d", name, kSeedDate, i);

    return stem;
}

std::vector<std::wstring> NotSeeded(const std::vector<std::wstring>& files, const wchar_t* name) {
    const std::wstring seeded = std::wstring(name) + L"_" + kSeedDate;
    std::vector<std::wstring> made;

    for (const std::wstring& file : files) {
        if (file.compare(0, seeded.size(), seeded) != 0) {
            made.push_back(file);
        }
    }

    return made;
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

        const int written = swprintf(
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

        if (written < 0) {
            *error = "the name of an older file is too long";
            return false;
        }

        stems->push_back(stem);
        ticks.QuadPart += 10'000'000;  // 1 s, in 100 ns ticks
    }

    return true;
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
