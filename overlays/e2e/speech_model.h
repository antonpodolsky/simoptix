// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The voice model (overlays\speech\model_files.cpp) for the Overlays plugin's tests. One copy of it, in
// overlays\e2e\out\kokoro_v1_0\, stays between the runs, because it is a download of 366 MB. speech_e2e
// downloads it when it isn't there. A test that gives the plugin a %LOCALAPPDATA% of its own links the files
// into it. Knows nothing about what the tests check.
#pragma once

#include <filesystem>
#include <system_error>

// The tests' copy of the model, in `repo`.
inline std::filesystem::path SpeechModelCopy(const std::filesystem::path& repo) {
    return repo / "overlays" / "e2e" / "out" / "kokoro_v1_0";
}

// Puts the files of `model` where the speech program looks for them in `localAppData`, as hard links. Don't
// write into them: that changes the tests' copy too. False if the copy has no files, or Windows refused.
inline bool LinkSpeechModel(const std::filesystem::path& model, const std::filesystem::path& localAppData) {
    const std::filesystem::path folder = localAppData / "simoptix" / "speech" / "kokoro_v1_0";
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    int linked = 0;

    for (const auto& file : std::filesystem::directory_iterator(model, ec)) {
        std::filesystem::create_hard_link(file.path(), folder / file.path().filename(), ec);

        if (ec) {
            return false;
        }

        linked++;
    }

    return linked > 0;
}
