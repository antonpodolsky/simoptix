// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The voice words test: each word of the voice lines is in the lexicons of both accents, because the speech
// program leaves a word out that is in none. Needs neither OBS nor LMU. Needs the voice model, which the
// speech test downloads (src\overlays\e2e\speech_e2e\).
//
// Usage: coach_scripts.exe --gtest_filter=VoiceWordsTest.*, from anywhere.
#include <gmock/gmock.h>

#include "overlays/coach/coach_voice.h"
#include "voice_words_fixture.h"

namespace {

    using testing::IsEmpty;
    using testing::Lt;
    using testing::Not;

    TEST_F(VoiceWordsTest, ShouldFitInBuffer_ForLongestLine) {
        const VoiceWords words = WordsOfAllVoiceLines();

        ASSERT_THAT(words.spoken, Not(IsEmpty()));
        // A line that is cut short has kVoiceLineSize - 1 characters.
        EXPECT_THAT(words.longestLine, Lt(kVoiceLineSize - 1));
    }

    TEST_F(VoiceWordsTest, ShouldBeInAmericanLexicons) {
        const VoiceWords words = WordsOfAllVoiceLines();
        const LexiconWords lexicon = ReadLexicons("us");

        ASSERT_EQ(lexicon.error, "");
        ASSERT_THAT(words.spoken, Not(IsEmpty()));
        EXPECT_THAT(WordsNotIn(lexicon, words), IsEmpty());
    }

    TEST_F(VoiceWordsTest, ShouldBeInBritishLexicons) {
        const VoiceWords words = WordsOfAllVoiceLines();
        const LexiconWords lexicon = ReadLexicons("gb");

        ASSERT_EQ(lexicon.error, "");
        ASSERT_THAT(words.spoken, Not(IsEmpty()));
        EXPECT_THAT(WordsNotIn(lexicon, words), IsEmpty());
    }

}
