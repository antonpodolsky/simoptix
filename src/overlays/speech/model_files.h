// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The Kokoro v1.0 model's files: downloads the ones that a folder lacks, and checks each file against the
// size and the SHA-256 that this program has for it. The files are too large to come with SimOptix. A file
// gets its own name only after its check, so a download that stops halfway never looks like a whole file.
//
// It knows nothing about what the files are for.
#pragma once

#include <atomic>
#include <filesystem>
#include <functional>
#include <string>

// The model's folder in %LOCALAPPDATA%, if the caller has none of its own. It has the model's name and
// version, so a new model goes into a new folder.
inline constexpr const wchar_t* kModelFolder = L"simoptix\\speech\\kokoro_v1_0";

struct ModelFilesRequest {
    std::filesystem::path folder;                 // made if it isn't there
    std::wstring address;                         // the files' address on the web, without the last slash
    const std::atomic<bool>* stop = nullptr;      // true: give up soon
    std::function<void(int percent)> downloaded;  // of all the files to download, at each whole percent
};

// Makes the folder hold each file of the model. Returns false, with the reason, if it can't. Two programs can
// call it for one folder at the same time: the second waits for the first.
bool PrepareModelFiles(const ModelFilesRequest& request, std::string* error);
