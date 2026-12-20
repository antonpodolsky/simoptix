// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The fixture of the speech test's downloads: the speech program as built, with a voice model folder of the
// test's own, downloads the model from the test's web server (speech_file_server.h). Knows nothing about what
// the program must download.
#pragma once

#include <windows.h>

#include <string>
#include <vector>

#include "speech_fixture.h"

struct DownloadSetup {
    bool emptyFolder = false;               // otherwise the folder starts as a copy of the whole model
    std::vector<std::string> changedFiles;  // the files in the folder that get one changed byte
    bool serverAnswers = true;
    std::string damagedByServer;  // the file that the server changes, or ""
};

struct DownloadRun {
    std::vector<SpeechReport> reports;
    bool ready = false;                   // it had the whole model
    std::vector<std::string> downloaded;  // what the server sent, in its order
    std::vector<std::string> partFiles;   // the files of unfinished downloads that stayed in the folder
    DWORD exitCode = 0;
    std::string error;  // why the run failed, or empty
};

class SpeechDownloadTest : public SpeechTest {
protected:
    // Runs the program until it is ready, or ends by itself.
    DownloadRun RunDownload(const DownloadSetup& setup) const;
};
