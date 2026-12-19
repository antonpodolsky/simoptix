// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "local_files_folder.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cwchar>
#include <fstream>
#include <regex>

namespace {

    constexpr size_t kTimeChars = 15;  // yyyymmdd_hhmmss

    // The number of a timed file's stem: 1 without one.
    long StemNumber(const std::wstring& file, const wchar_t* name) {
        const size_t second = wcslen(name) + 1 + kTimeChars;

        return file.size() > second && file[second] == L'-' ? wcstol(file.c_str() + second + 1, nullptr, 10)
                                                            : 1;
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
    swprintf(stem, 128, L"%s_20260101_%06d", name, i);
    return stem;
}

std::wstring StemFromNow(const wchar_t* name, int offsetS) {
    SYSTEMTIME local;
    GetLocalTime(&local);
    FILETIME time;
    SystemTimeToFileTime(&local, &time);

    ULARGE_INTEGER ticks;
    ticks.LowPart = time.dwLowDateTime;
    ticks.HighPart = time.dwHighDateTime;
    ticks.QuadPart += static_cast<uint64_t>(offsetS) * 10000000;  // 100 ns ticks
    time.dwLowDateTime = ticks.LowPart;
    time.dwHighDateTime = ticks.HighPart;
    FileTimeToSystemTime(&time, &local);

    wchar_t stem[128];
    swprintf(
        stem,
        128,
        L"%s_%04d%02d%02d_%02d%02d%02d",
        name,
        local.wYear,
        local.wMonth,
        local.wDay,
        local.wHour,
        local.wMinute,
        local.wSecond
    );

    return stem;
}

bool Touch(const fs::path& path, const char* text) {
    std::ofstream file(path, std::ios::binary);
    file << text;
    return file.good();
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

    const size_t time = wcslen(name) + 1;

    std::sort(files.begin(), files.end(), [name, time](const std::wstring& a, const std::wstring& b) {
        const int bySecond = a.compare(time, kTimeChars, b, time, kTimeChars);
        const long numberA = StemNumber(a, name), numberB = StemNumber(b, name);
        return bySecond != 0 ? bySecond < 0 : numberA != numberB ? numberA < numberB : a < b;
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

bool WriteFakePvrScenario(const fs::path& file, double gameStartS) {
    const std::string text = "log=" + (file.parent_path() / "fake_pvr.log").string()
                             + "\ngame_start_s=" + std::to_string(gameStartS) + "\n";

    return Touch(file, text.c_str());
}

std::vector<std::wstring> FakePvrEnvironment(const fs::path& scenario) {
    return {
        L"SIMOPTIX_FAKE_PVR_SCENARIO=" + scenario.wstring(),
        L"SIMOPTIX_VR_MIRROR_SERVER_EXE=obs64.exe",  // the fake runtime's frame signal is OBS's own
    };
}
