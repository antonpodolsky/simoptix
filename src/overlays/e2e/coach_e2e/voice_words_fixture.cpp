// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "voice_words_fixture.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <fstream>
#include <iterator>

#include "overlays/coach/coach_voice.h"
#include "overlays/e2e/speech_model.h"
#include "shared/e2e/test_files.h"
#include "shared/telemetry/telemetry_data.h"

namespace {

    constexpr int kMaxNumber = 1000;  // the overlay speaks a larger one as 999
    constexpr int kLastAction = static_cast<int>(kLastCornerAction);

    // Passes that each have one cause, with `number` in its unit. The lost time is that many tenths, up to
    // kIncidentS: a pass that lost more had an incident.
    std::array<ZonePass, 4> PassesWithNumber(int number) {
        const float value = static_cast<float>(number);
        const float lost = std::min(value / 10, kIncidentS);
        std::array<ZonePass, 4> passes = {};

        for (ZonePass& pass : passes) {
            pass.compared = true;
            pass.lost = lost;
        }

        passes[0].lostSides = passes[2].lostSides = {true, lost, 0};
        passes[1].lostSides = passes[3].lostSides = {true, 0, lost};
        passes[0].brakeEarlier = {true, value};
        passes[1].throttleLater = {true, value};
        passes[2].slowestLower = passes[3].slowestLower = {true, value / 3.6f};

        return passes;
    }

    // Adds the words of a voice line, as sherpa-onnx looks for them in the lexicons.
    void AddWords(const char* line, std::set<std::string>* words) {
        std::string word;

        for (const char* c = line;; c++) {
            if (std::isalnum(static_cast<unsigned char>(*c)) || *c == '\'') {
                word += static_cast<char>(std::tolower(static_cast<unsigned char>(*c)));
                continue;
            }

            if (!word.empty()) {
                words->insert(word);
                word.clear();
            }

            if (*c == 0) {
                return;
            }
        }
    }

    // Adds the first word of each line of a lexicon.
    bool ReadLexicon(const fs::path& path, std::set<std::string>* words, std::string* error) {
        std::ifstream file(path, std::ios::binary);
        std::string line;

        while (std::getline(file, line)) {
            words->insert(line.substr(0, line.find(' ')));
        }

        if (!file.eof()) {
            *error = "could not read " + path.string();
            return false;
        }

        return true;
    }

}

std::vector<std::string> WordsNotIn(const LexiconWords& lexicon, const VoiceWords& words) {
    std::vector<std::string> missing;

    std::set_difference(
        words.spoken.begin(),
        words.spoken.end(),
        lexicon.words.begin(),
        lexicon.words.end(),
        std::back_inserter(missing)
    );

    return missing;
}

VoiceWords VoiceWordsTest::WordsOfAllVoiceLines() const {
    VoiceWords words;

    for (int number = 1; number <= kMaxNumber; number++) {
        for (const ZonePass& pass : PassesWithNumber(number)) {
            for (int action = 0; action <= kLastAction; action++) {
                CornerData corner = {};
                corner.action = static_cast<CornerAction>(action);
                char line[kVoiceLineSize];

                if (VoiceLine(pass, &corner, line, sizeof(line))) {
                    words.longestLine = std::max(words.longestLine, strlen(line));
                    AddWords(line, &words.spoken);
                }
            }
        }
    }

    return words;
}

LexiconWords VoiceWordsTest::ReadLexicons(const std::string& accent) const {
    LexiconWords lexicon;

    if (!HasSpeechModelCopy()) {
        lexicon.error = MissingSpeechModelMessage();
        return lexicon;
    }

    const fs::path own = RepoFolder() / "src" / "overlays" / "speech" / ("coach_lexicon_" + accent + ".txt");
    const fs::path model = SpeechModelCopy() / ("lexicon-" + accent + "-en.txt");

    (void)(ReadLexicon(model, &lexicon.words, &lexicon.error)
           && ReadLexicon(own, &lexicon.words, &lexicon.error));  // a failure is in `lexicon`

    return lexicon;
}
