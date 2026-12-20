// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The voice model (src\overlays\speech\model_files.cpp) for the Overlays plugin's tests. One copy of it, in
// src\overlays\e2e\out\kokoro_v1_0\, stays between the runs, because it is a download of 366 MB. The speech
// test downloads it when it isn't there. A test that gives the plugin a %LOCALAPPDATA% of its own links the
// files into it. Knows nothing about what the tests check.
#pragma once

#include <filesystem>
#include <string>

// The tests' copy of the model.
std::filesystem::path SpeechModelCopy();

// Whether the tests' copy has all its files.
bool HasSpeechModelCopy();
// The message of a test that needs the copy when it isn't there.
std::string MissingSpeechModelMessage();

// Puts the files of the tests' copy where the speech program looks for them in `localAppData`, as hard links.
// Don't write into them: that changes the tests' copy too. False, with the reason, if the copy isn't there or
// Windows refused.
bool LinkSpeechModel(const std::filesystem::path& localAppData, std::string* error);
