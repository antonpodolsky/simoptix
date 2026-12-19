// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "overlays/e2e/speech_model.h"

#include <system_error>

#include "shared/e2e/test_files.h"

fs::path SpeechModelCopy() {
    return RepoFolder() / "overlays" / "e2e" / "out" / "kokoro_v1_0";
}

bool HasSpeechModelCopy() {
    std::error_code ec;

    return fs::exists(SpeechModelCopy() / "model.onnx", ec);  // the program downloads it last
}

std::string NoSpeechModelCopy() {
    return "no voice model in " + SpeechModelCopy().string()
           + ": run the speech test first, which downloads it (ctest -L speech)";
}

bool LinkSpeechModel(const fs::path& localAppData, std::string* error) {
    if (!HasSpeechModelCopy()) {
        *error = NoSpeechModelCopy();
        return false;
    }

    const fs::path folder = localAppData / "simoptix" / "speech" / "kokoro_v1_0";
    std::error_code ec;
    fs::create_directories(folder, ec);

    for (const fs::directory_entry& file : fs::directory_iterator(SpeechModelCopy(), ec)) {
        fs::create_hard_link(file.path(), folder / file.path().filename(), ec);

        if (ec) {
            break;
        }
    }

    if (ec) {
        *error = "could not link the voice model into " + folder.string() + ": " + ec.message();
        return false;
    }

    return true;
}
