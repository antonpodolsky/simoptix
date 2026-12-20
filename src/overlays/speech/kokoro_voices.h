// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The English voices of the Kokoro v1.0 model: each voice's name, as Kokoro has it, and its number in
// voices.bin, as the speaker_names in model.onnx list them. The first letter of a name is the accent (a for
// American, b for British), the second is f for a female voice and m for a male one. The accent decides which
// lexicon a voice reads. Plain data.
#pragma once

struct KokoroVoice {
    const char* name;
    int number;
};

inline constexpr KokoroVoice kKokoroVoices[] = {
    {"af_alloy", 0},  {"af_aoede", 1},    {"af_bella", 2},     {"af_heart", 3}, {"af_jessica", 4},
    {"af_kore", 5},   {"af_nicole", 6},   {"af_nova", 7},      {"af_river", 8}, {"af_sarah", 9},
    {"af_sky", 10},   {"am_adam", 11},    {"am_echo", 12},     {"am_eric", 13}, {"am_fenrir", 14},
    {"am_liam", 15},  {"am_michael", 16}, {"am_onyx", 17},     {"am_puck", 18}, {"am_santa", 19},
    {"bf_alice", 20}, {"bf_emma", 21},    {"bf_isabella", 22}, {"bf_lily", 23}, {"bm_daniel", 24},
    {"bm_fable", 25}, {"bm_george", 26},  {"bm_lewis", 27},
};

inline constexpr bool IsBritish(const KokoroVoice& voice) {
    return voice.name[0] == 'b';
}
