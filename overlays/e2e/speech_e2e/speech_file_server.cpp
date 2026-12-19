// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "speech_file_server.h"

#include <fstream>
#include <system_error>

namespace fs = std::filesystem;

namespace {

    // For the call that has just failed.
    std::string StartError(const char* call) {
        return std::string("the test's web server didn't start: ") + call + " failed (error "
               + std::to_string(WSAGetLastError()) + ")";
    }

    bool SendAll(SOCKET client, const std::string& data) {
        for (size_t sent = 0; sent < data.size();) {
            const int size = send(client, data.data() + sent, static_cast<int>(data.size() - sent), 0);

            if (size <= 0) {
                return false;
            }

            sent += size;
        }

        return true;
    }

}

SpeechFileServer::~SpeechFileServer() {
    listener_.Reset();  // ends the wait in Run

    if (thread_.joinable()) {
        thread_.join();
    }

    if (socketsStarted_) {
        WSACleanup();
    }
}

bool SpeechFileServer::Start(const std::string& damaged, std::string* error) {
    damaged_ = damaged;

    WSADATA sockets = {};
    const int result = WSAStartup(MAKEWORD(2, 2), &sockets);

    if (result != 0) {
        *error = "the test's web server didn't start: no sockets (error " + std::to_string(result) + ")";
        return false;
    }

    socketsStarted_ = true;

    if (!Listen(error)) {
        return false;
    }

    thread_ = std::thread([this, listener = listener_.Get()] {
        // An exception that escapes a thread would end the test program, and its other tests with it.
        try {
            Run(listener);
        } catch (...) {
            // The speech program gets no more answers, and reports that.
        }
    });

    return true;
}

std::vector<std::string> SpeechFileServer::Sent() const {
    const std::lock_guard<std::mutex> lock(mutex_);

    return sent_;
}

bool SpeechFileServer::Listen(std::string* error) {
    listener_.Reset(socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));

    if (!listener_) {
        *error = StartError("socket");
        return false;
    }

    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);  // port 0: Windows picks a free one
    int size = sizeof(address);

    if (bind(listener_.Get(), reinterpret_cast<sockaddr*>(&address), size) != 0) {
        *error = StartError("bind");
        return false;
    }

    if (listen(listener_.Get(), SOMAXCONN) != 0) {
        *error = StartError("listen");
        return false;
    }

    if (getsockname(listener_.Get(), reinterpret_cast<sockaddr*>(&address), &size) != 0) {
        *error = StartError("getsockname");
        return false;
    }

    port_ = ntohs(address.sin_port);

    return true;
}

void SpeechFileServer::Run(SOCKET listener) {
    for (;;) {
        const UniqueSocket client(accept(listener, nullptr, nullptr));

        if (!client) {
            return;  // the destructor closed the listener
        }

        Serve(client.Get());
    }
}

void SpeechFileServer::Serve(SOCKET client) {
    char request[2048] = {};
    const int size = recv(client, request, sizeof(request) - 1, 0);
    const std::string text(request, size > 0 ? size : 0);
    const size_t end = text.find(" HTTP");

    if (text.rfind("GET /", 0) != 0 || end == std::string::npos) {
        return;
    }

    const std::string name = text.substr(5, end - 5);

    {
        const std::lock_guard<std::mutex> lock(mutex_);
        sent_.push_back(name);
    }

    std::ifstream file(folder_ / name, std::ios::binary);
    std::error_code ec;
    const uintmax_t length = fs::file_size(folder_ / name, ec);

    const std::string head = file && !ec ? "HTTP/1.1 200 OK\r\nContent-Length: " + std::to_string(length)
                                         : "HTTP/1.1 404 Not Found\r\nContent-Length: 0";

    if (!SendAll(client, head + "\r\nConnection: close\r\n\r\n")) {
        return;
    }

    std::string piece(1 << 18, '\0');

    while (file.read(piece.data(), piece.size()) || file.gcount() > 0) {
        std::string sent = piece.substr(0, static_cast<size_t>(file.gcount()));

        if (name == damaged_) {
            sent[sent.size() / 2] ^= 1;
        }

        if (!SendAll(client, sent)) {
            return;
        }
    }

    (void)shutdown(client, SD_SEND);  // the speech program can have closed the connection already
}
