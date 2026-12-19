// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "speech_download_fixture.h"

#include <fstream>
#include <system_error>

#include "overlays/e2e/speech_model.h"
#include "shared/e2e/test_files.h"
#include "speech_file_server.h"
#include "speech_process.h"

namespace {

    // The discard port: nothing listens on it.
    constexpr const wchar_t* kNoServer = L"http://127.0.0.1:9";

    // Changes the byte in the middle of a file.
    bool ChangeFile(const fs::path& path) {
        std::fstream file(path, std::ios::binary | std::ios::in | std::ios::out);
        std::error_code ec;
        const std::streamoff middle = static_cast<std::streamoff>(fs::file_size(path, ec) / 2);
        file.seekg(middle);
        const char byte = static_cast<char>(file.get());
        file.seekp(middle);
        file.put(static_cast<char>(byte ^ 1));

        return file.good() && !ec;
    }

    bool MakeModelFolder(const fs::path& folder, const DownloadSetup& setup, std::string* error) {
        if (!MakeEmptyFolder(folder, error)) {
            return false;
        }

        if (setup.emptyFolder) {
            return true;
        }

        std::error_code ec;
        fs::copy(SpeechModelCopy(), folder, ec);

        if (ec) {
            *error = "could not copy the voice model into " + folder.u8string() + ": " + ec.message();
            return false;
        }

        for (const std::string& name : setup.changedFiles) {
            if (!ChangeFile(folder / name)) {
                *error = "could not change " + name;
                return false;
            }
        }

        return true;
    }

    bool ListPartFiles(const fs::path& folder, std::vector<std::string>* names, std::string* error) {
        std::error_code ec;

        for (const fs::directory_entry& file : fs::directory_iterator(folder, ec)) {
            if (file.path().extension() == ".part") {
                names->push_back(file.path().filename().string());
            }
        }

        if (ec) {
            *error = "could not list " + folder.u8string() + ": " + ec.message();
            return false;
        }

        return true;
    }

}

DownloadRun SpeechDownloadTest::RunDownload(const DownloadSetup& setup) const {
    DownloadRun run;
    const fs::path folder = OutFolder() / L"mod\u00e8le \u0436";  // not ASCII, as a user's folder can be
    SpeechFileServer server(SpeechModelCopy());
    SpeechProcess program;

    if (!MakeModelFolder(folder, setup, &run.error)) {
        return run;
    }

    if (!server.Start(setup.damagedByServer, &run.error)) {
        return run;
    }

    const std::wstring address = setup.serverAnswers ? server.Address() : kNoServer;

    if (!program.Launch({folder, address, ""}, &run.error)) {
        return run;
    }

    run.ready = program.reports.Wait(kReady, 0, kReadyS);
    program.CloseInput();

    if (!program.WaitForEnd(kEndWaitS, &run.exitCode)) {
        run.error = "the program did not end. " + TextOf(program.reports.From(0));
        return run;
    }

    run.reports = program.reports.From(0);
    run.downloaded = server.Sent();
    (void)ListPartFiles(folder, &run.partFiles, &run.error);  // a failure is in run.error

    return run;
}
