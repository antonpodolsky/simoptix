// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The fixture of the voice words test: the words of all the voice lines that the Coach Overlay can speak, and
// the words of the lexicons that the speech program reads. Needs the tests' copy of the voice model
// (speech_model.h). Knows nothing about which words a lexicon must have.
#pragma once

#include <gtest/gtest.h>

#include <cstddef>
#include <set>
#include <string>
#include <vector>

struct VoiceWords {
    std::set<std::string> spoken;  // in lower case, without the punctuation
    size_t longestLine = 0;        // characters
};

struct LexiconWords {
    std::set<std::string> words;
    std::string error;  // why a lexicon was not read, or empty
};

// The spoken words that the lexicons do not have.
std::vector<std::string> WordsNotIn(const LexiconWords& lexicon, const VoiceWords& words);

class VoiceWordsTest : public testing::Test {
protected:
    // Makes the line of each cause with each number, and with each action.
    VoiceWords WordsOfAllVoiceLines() const;
    // Reads the two lexicons of an accent, "us" or "gb": the voice model's, and the overlay's own.
    LexiconWords ReadLexicons(const std::string& accent) const;
};
