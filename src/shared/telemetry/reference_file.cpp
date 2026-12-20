// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/telemetry/reference_file.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>

#include "shared/local_files.h"
#include "shared/unique_handle.h"

namespace {

    struct Header {
        char mark[8];  // kMark
        uint32_t version;
        uint32_t size;  // sizeof(CornerReference::Track)
    };

    constexpr char kMark[8] = "SXCREF";
    constexpr uint32_t kVersion = 1;  // increase when the meaning of the struct's fields changes

    // The file's path: its name is the car and the track.
    bool PathOf(const char* car, const char* track, wchar_t* path, size_t size) {
        char name[160];
        snprintf(name, sizeof(name), "%s at %s", car, track);
        return NamedLocalFilePath(LocalFileKind::kCornerReference, name, path, size);
    }

    void Empty(const char* car, const char* track, CornerReference::Track* out) {
        memset(out, 0, sizeof(*out));
        strncpy_s(out->car, car, _TRUNCATE);
        strncpy_s(out->track, track, _TRUNCATE);
    }

}

bool LoadReference(const char* car, const char* track, CornerReference::Track* out) {
    Empty(car, track, out);
    wchar_t path[MAX_PATH];

    if (!PathOf(car, track, path, MAX_PATH)) {
        return false;
    }

    const UniqueHandle file(CreateFileW(
        path,
        GENERIC_READ,
        FILE_SHARE_READ,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    ));

    if (!file) {
        return false;
    }

    Header header = {};
    DWORD read = 0;

    if (!ReadFile(file.Get(), &header, sizeof(header), &read, nullptr) || read != sizeof(header)) {
        return false;
    }

    if (memcmp(header.mark, kMark, sizeof(kMark)) != 0 || header.version != kVersion
        || header.size != sizeof(*out)) {
        return false;
    }

    // The zone count is an index into the struct: a damaged file must not lead the reader past its end.
    if (!ReadFile(file.Get(), out, sizeof(*out), &read, nullptr) || read != sizeof(*out)
        || out->zoneCount > CornerReference::kMaxZones) {
        Empty(car, track, out);
        return false;
    }

    // The names are the ones asked for, whatever the file holds.
    strncpy_s(out->car, car, _TRUNCATE);
    strncpy_s(out->track, track, _TRUNCATE);
    return true;
}

bool SaveReference(const CornerReference::Track& reference) {
    wchar_t path[MAX_PATH], temporary[MAX_PATH];

    if (!PathOf(reference.car, reference.track, path, MAX_PATH)
        || swprintf(temporary, MAX_PATH, L"%s.new", path) < 0) {
        return false;
    }

    {
        const UniqueHandle file(
            CreateFileW(temporary, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)
        );

        if (!file) {
            return false;
        }

        Header header = {};
        memcpy(header.mark, kMark, sizeof(kMark));
        header.version = kVersion;
        header.size = sizeof(reference);
        DWORD written = 0;

        if (!WriteFile(file.Get(), &header, sizeof(header), &written, nullptr) || written != sizeof(header)) {
            return false;
        }

        if (!WriteFile(file.Get(), &reference, sizeof(reference), &written, nullptr)
            || written != sizeof(reference)) {
            return false;
        }
    }

    return MoveFileExW(temporary, path, MOVEFILE_REPLACE_EXISTING) != 0;
}
