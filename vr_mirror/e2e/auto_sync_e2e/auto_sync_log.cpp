// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "auto_sync_log.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

    constexpr const char* kShifted = "[simoptix_vr_mirror] audio sync: ";

}

Settled ReadSettled(const std::string& log, int n) {
    Settled s;
    size_t at = log.find(kDone);

    for (int i = 0; i < n && at != std::string::npos; i++) {
        at = log.find(kDone, at + 1);
    }

    if (at == std::string::npos) {
        return s;
    }

    const size_t end = log.find_first_of("\r\n", at);

    s.line = log.substr(
        at + strlen(kDone),
        end == std::string::npos ? std::string::npos : end - at - strlen(kDone)
    );

    const char* sound = strstr(s.line.c_str(), "' has them ");
    double ms = 0;

    if (sound && sscanf_s(sound, "' has them %lf ms", &ms) == 1) {
        s.hasSound = true;
        s.soundLag = ms / 1000;
    }

    const char* moves = strstr(s.line.c_str(), "so it moves ");

    if (moves && sscanf_s(moves, "so it moves %lf ms", &ms) == 1) {
        s.correctionS = ms / 1000;
    }

    return s;
}

bool ReadDelay(const std::string& log, long long* delayMs) {
    bool found = false;

    for (size_t at = log.find(kShifted); at != std::string::npos; at = log.find(kShifted, at + 1)) {
        const size_t end = log.find_first_of("\r\n", at);
        const std::string line = log.substr(at, end == std::string::npos ? std::string::npos : end - at);
        const char* now = strstr(line.c_str(), " now ");
        long long ms = 0;

        if (now && strstr(now, "on top of their user sync offsets")
            && sscanf_s(now, " now %lld ms", &ms) == 1) {
            *delayMs = ms;
            found = true;
        }
    }

    return found;
}

std::string SavedSource(const std::string& json, const std::string& name) {
    std::vector<size_t> starts;
    std::string key;
    size_t found = 0;  // the nesting depth of the source's object once found, 0 until then

    for (size_t i = 0; i < json.size(); i++) {
        if (json[i] == '"') {
            const size_t end = json.find('"', i + 1);

            if (end == std::string::npos) {
                return {};
            }

            const std::string text = json.substr(i + 1, end - i - 1);
            const size_t next = json.find_first_not_of(" \t\r\n", end + 1);

            if (next != std::string::npos && json[next] == ':') {
                key = text;
            } else if (!found && key == "name" && text == name && starts.size() == 2) {
                found = starts.size();
            }

            i = end;
        } else if (json[i] == '{') {
            starts.push_back(i);
        } else if (json[i] == '}' && !starts.empty()) {
            if (found && starts.size() == found) {
                return json.substr(starts.back(), i - starts.back() + 1);
            }

            starts.pop_back();
        }
    }

    return {};
}

bool ReadNumber(const std::string& object, const std::string& key, long long* value) {
    const size_t at = object.find("\"" + key + "\"");

    if (at == std::string::npos) {
        return false;
    }

    const size_t colon = object.find(':', at);

    return colon != std::string::npos && sscanf_s(object.c_str() + colon + 1, " %lld", value) == 1;
}
