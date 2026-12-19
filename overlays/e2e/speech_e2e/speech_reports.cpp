// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "speech_reports.h"

#include <chrono>

namespace {

    bool StartsWith(const std::string& line, const std::string& text) {
        return line.compare(0, text.size(), text) == 0;
    }

}

double SpeechClock() {
    using Seconds = std::chrono::duration<double>;

    return Seconds(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void SpeechReports::Add(const std::string& line) {
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        lines_.push_back({SpeechClock(), line});
    }

    wake_.notify_all();
}

void SpeechReports::Close() {
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        closed_ = true;
    }

    wake_.notify_all();
}

bool SpeechReports::Wait(const std::string& text, size_t from, double seconds) {
    std::unique_lock<std::mutex> lock(mutex_);
    bool found = false;

    wake_.wait_for(lock, std::chrono::duration<double>(seconds), [&] {
        for (size_t i = from; i < lines_.size() && !found; i++) {
            found = StartsWith(lines_[i].text, text);
        }

        return found || closed_;
    });

    return found;
}

size_t SpeechReports::Count() {
    const std::lock_guard<std::mutex> lock(mutex_);

    return lines_.size();
}

std::vector<SpeechReport> SpeechReports::From(size_t from) {
    const std::lock_guard<std::mutex> lock(mutex_);

    if (from >= lines_.size()) {
        return {};
    }

    return {lines_.begin() + from, lines_.end()};
}

std::vector<SpeechReport>
ReportsThatStartWith(const std::vector<SpeechReport>& reports, const std::string& text) {
    std::vector<SpeechReport> found;

    for (const SpeechReport& report : reports) {
        if (StartsWith(report.text, text)) {
            found.push_back(report);
        }
    }

    return found;
}

std::string TextOf(const std::vector<SpeechReport>& reports) {
    std::string text = "the reports:";

    for (const SpeechReport& report : reports) {
        text += "\n  " + report.text;
    }

    return text;
}
