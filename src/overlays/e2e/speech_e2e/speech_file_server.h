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
#include <utility>
#include <vector>

// The owner of a socket. It closes the socket when it goes out of scope.
class UniqueSocket {
public:
    UniqueSocket() = default;
    explicit UniqueSocket(SOCKET socket) : socket_(socket) {}
    UniqueSocket(const UniqueSocket&) = delete;
    UniqueSocket& operator=(const UniqueSocket&) = delete;
    ~UniqueSocket() { Reset(); }

    SOCKET Get() const { return socket_; }
    explicit operator bool() const { return socket_ != INVALID_SOCKET; }

    void Reset(SOCKET socket = INVALID_SOCKET) {
        if (socket_ != INVALID_SOCKET) {
            closesocket(socket_);
        }

        socket_ = socket;
    }

private:
    SOCKET socket_ = INVALID_SOCKET;
};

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
    std::vector<std::string> Sent() const;

private:
    bool Listen(std::string* error);
    void Run(SOCKET listener);
    void Serve(SOCKET client);

    // Start sets these before the thread runs.
    const std::filesystem::path folder_;
    std::string damaged_;
    unsigned short port_ = 0;

    bool socketsStarted_ = false;
    UniqueSocket listener_;
    std::thread thread_;
    mutable std::mutex mutex_;  // for sent_
    std::vector<std::string> sent_;
};
