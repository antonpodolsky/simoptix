// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "kokoro_engine.h"

#include <sherpa-onnx/c-api/c-api.h>

namespace fs = std::filesystem;

namespace {

    // The silence between two sentences, as a share of the model's own.
    constexpr float kSilence = 0.2f;

    // sherpa-onnx's callback. No exception may go through its C code.
    int32_t PassOn(const float* samples, int32_t count, float, void* onAudio) {
        try {
            const bool more = (*static_cast<const KokoroEngine::OnAudio*>(onAudio))(
                samples,
                static_cast<size_t>(count)
            );
            return more ? 1 : 0;
        } catch (...) {
            return 0;
        }
    }

}

void KokoroEngine::Destroy::operator()(const SherpaOnnxOfflineTts* tts) const {
    SherpaOnnxDestroyOfflineTts(tts);
}

bool KokoroEngine::Load(
    const fs::path& modelFolder,
    const fs::path& coachFolder,
    const KokoroVoice& voice,
    int threads,
    std::string* error
) {
    const bool british = IsBritish(voice);
    const fs::path coachLexicon = coachFolder / (british ? "coach_lexicon_gb.txt" : "coach_lexicon_us.txt");
    std::error_code ec;

    // sherpa-onnx ends the program when a lexicon is missing.
    if (!fs::exists(coachLexicon, ec)) {
        *error = "no " + coachLexicon.u8string();
        return false;
    }

    const std::string model = (modelFolder / "model.onnx").u8string();
    const std::string voices = (modelFolder / "voices.bin").u8string();
    const std::string tokens = (modelFolder / "tokens.txt").u8string();
    const std::string
        lexicons = (modelFolder / (british ? "lexicon-gb-en.txt" : "lexicon-us-en.txt")).u8string() + ","
                   + coachLexicon.u8string();

    SherpaOnnxOfflineTtsConfig config = {};
    config.model.kokoro.model = model.c_str();
    config.model.kokoro.voices = voices.c_str();
    config.model.kokoro.tokens = tokens.c_str();
    config.model.kokoro.lexicon = lexicons.c_str();
    config.model.kokoro.length_scale = 1;
    config.model.num_threads = threads;
    config.model.provider = "cpu";
    config.max_num_sentences = 1;  // PassOn runs after each sentence

    tts_.reset(SherpaOnnxCreateOfflineTts(&config));
    voice_ = voice.number;

    if (!tts_) {
        *error = "sherpa-onnx couldn't load the model in " + modelFolder.u8string();
        return false;
    }

    return true;
}

int KokoroEngine::SampleRate() const {
    return SherpaOnnxOfflineTtsSampleRate(tts_.get());
}

void KokoroEngine::Speak(const std::string& line, const OnAudio& onAudio) const {
    SherpaOnnxGenerationConfig config = {};
    config.sid = voice_;
    config.speed = 1;
    config.silence_scale = kSilence;

    // The whole line's sound, which onAudio already has.
    const SherpaOnnxGeneratedAudio* audio = SherpaOnnxOfflineTtsGenerateWithConfig(
        tts_.get(),
        line.c_str(),
        &config,
        PassOn,
        const_cast<OnAudio*>(&onAudio)
    );
    SherpaOnnxDestroyOfflineTtsGeneratedAudio(audio);
}
