// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// KokoroEngine: turns a line into speech with the Kokoro model, which it keeps loaded. An adapter to
// sherpa-onnx's C API: it runs the model on the CPU with ONNX Runtime. It returns the sound one sentence at a
// time, so that the first sentence can play while it makes the others. A word that is in no lexicon is left
// out of the speech, so the lexicons must have each word of the lines.
//
// It knows nothing about where the model files come from, or how the sound is played.
#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>

#include "kokoro_voices.h"

struct SherpaOnnxOfflineTts;

class KokoroEngine {
public:
    // Gets the next samples: mono, from -1 to 1. Returns false to stop the line.
    using OnAudio = std::function<bool(const float* samples, size_t count)>;

    // Loads the model in `modelFolder`, with the lexicon of the voice's accent and then the coach's own
    // lexicon for it in `coachFolder`. Takes about a second. False, with the reason, if it can't.
    bool Load(
        const std::filesystem::path& modelFolder,
        const std::filesystem::path& coachFolder,
        const KokoroVoice& voice,
        int threads,
        std::string* error
    );

    int SampleRate() const;

    // Speaks `line` (UTF-8), and returns when the whole line is made or `onAudio` stopped it. Call Load
    // first.
    void Speak(const std::string& line, const OnAudio& onAudio) const;

private:
    struct Destroy {
        void operator()(const SherpaOnnxOfflineTts* tts) const;
    };

    std::unique_ptr<const SherpaOnnxOfflineTts, Destroy> tts_;
    int voice_ = 0;
};
