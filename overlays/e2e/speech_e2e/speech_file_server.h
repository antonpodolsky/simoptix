// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// A web server of the test's own, which only this PC can reach. It serves the files of one folder, one
// request at a time. Knows nothing about what the files are.
#pragma once

#include <winsock2.h>

#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

class SpeechFileServer {
public:
    explicit SpeechFileServer(std::filesystem::path folder) : folder_(std::move(folder)) {}
    SpeechFileServer(const SpeechFileServer&) = delete;
    SpeechFileServer& operator=(const SpeechFileServer&) = delete;
    ~SpeechFileServer();

    // False, with the reason, if it didn't start. Call it once. `damaged`: the file that it changes a byte of
    // in each piece that it sends, or "".
    bool Start(const std::string& damaged, std::string* error);

    std::wstring Address() const { return L"http://127.0.0.1:" + std::to_wstring(port_); }

    // The files that it sent, in their order.
    std::vector<std::string> Sent();

private:
    void Run();
    void Serve(SOCKET client);

    const std::filesystem::path folder_;
    std::string damaged_;
    bool socketsStarted_ = false;
    SOCKET listener_ = INVALID_SOCKET;
    unsigned short port_ = 0;
    std::thread thread_;
    std::mutex mutex_;  // for sent_
    std::vector<std::string> sent_;
};
