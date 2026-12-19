// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "speech_file_server.h"

#include <fstream>
#include <system_error>

namespace fs = std::filesystem;

namespace {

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
    if (listener_ != INVALID_SOCKET) {
        closesocket(listener_);
    }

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
    socketsStarted_ = WSAStartup(MAKEWORD(2, 2), &sockets) == 0;
    listener_ = socketsStarted_ ? socket(AF_INET, SOCK_STREAM, IPPROTO_TCP) : INVALID_SOCKET;

    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);  // port 0: Windows picks a free one
    int size = sizeof(address);

    if (listener_ == INVALID_SOCKET || bind(listener_, reinterpret_cast<sockaddr*>(&address), size) != 0
        || listen(listener_, SOMAXCONN) != 0
        || getsockname(listener_, reinterpret_cast<sockaddr*>(&address), &size) != 0) {
        *error = "the test's web server didn't start (error " + std::to_string(WSAGetLastError()) + ")";
        return false;
    }

    port_ = ntohs(address.sin_port);
    thread_ = std::thread([this] { Run(); });

    return true;
}

std::vector<std::string> SpeechFileServer::Sent() {
    const std::lock_guard<std::mutex> lock(mutex_);

    return sent_;
}

void SpeechFileServer::Run() {
    for (;;) {
        const SOCKET client = accept(listener_, nullptr, nullptr);

        if (client == INVALID_SOCKET) {
            return;  // the destructor closed the listener
        }

        Serve(client);
        closesocket(client);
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

    const std::string head = file ? "HTTP/1.1 200 OK\r\nContent-Length: " + std::to_string(length)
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

    (void)shutdown(client, SD_SEND);
}
