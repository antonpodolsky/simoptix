// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "sapi_speaker.h"

#include <windows.h>
#include <sapi.h>
#include <wrl/client.h>

#include <cstdio>
#include <iterator>

#include "shared/log.h"

namespace {

    // COM on this thread, for the object's lifetime.
    class ComScope {
    public:
        ComScope() : result_(CoInitializeEx(nullptr, COINIT_MULTITHREADED)) {}
        ~ComScope() {
            if (SUCCEEDED(result_)) {
                CoUninitialize();
            }
        }
        ComScope(const ComScope&) = delete;
        ComScope& operator=(const ComScope&) = delete;

        HRESULT Result() const { return result_; }

    private:
        HRESULT result_;
    };

}

void SapiSpeaker::Start(const std::atomic<bool>* logGate) {
    if (thread_.joinable()) {
        return;
    }

    {
        const std::lock_guard<std::mutex> lock(mutex_);
        running_ = true;
        stop_ = false;
        hasLine_ = false;
    }

    thread_ = std::thread([this, logGate] {
        const ScopedLogGate gate(logGate);

        // An exception escaping a thread would end OBS on the spot; log it and stop speaking.
        try {
            Run();
        } catch (...) {
            CoreLogError("Coach Overlay: voice: speech thread stopped by an unexpected error");
        }
    });
}

void SapiSpeaker::Stop() {
    if (!thread_.joinable()) {
        return;
    }

    {
        const std::lock_guard<std::mutex> lock(mutex_);
        running_ = false;
        stop_ = true;
    }

    wake_.notify_one();
    thread_.join();
}

bool SapiSpeaker::Say(const char* line) {
    std::unique_lock<std::mutex> lock(mutex_, std::try_to_lock);

    if (!lock.owns_lock() || !running_) {
        return false;
    }

    snprintf(line_, sizeof(line_), "%s", line);
    hasLine_ = true;
    lock.unlock();
    wake_.notify_one();
    return true;
}

void SapiSpeaker::Run() {
    // Without Windows' speech, Say takes no more lines: it returns false.
    const auto stopTaking = [this] {
        const std::lock_guard<std::mutex> lock(mutex_);
        running_ = false;
    };
    const ComScope com;

    if (FAILED(com.Result())) {
        CoreLogError("Coach Overlay: voice: CoInitializeEx failed (0x%08lx)", com.Result());
        stopTaking();
        return;
    }

    Microsoft::WRL::ComPtr<ISpVoice> voice;
    const HRESULT created = CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&voice));

    if (FAILED(created)) {
        CoreLogError("Coach Overlay: voice: no Windows speech (CoCreateInstance 0x%08lx)", created);
        stopTaking();
        return;
    }

    CoreLog("Coach Overlay: voice: ready");
    bool failed = false;  // a failure of Speak is logged once

    for (;;) {
        wchar_t text[256];

        {
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait(lock, [this] { return stop_ || hasLine_; });

            if (stop_) {
                break;
            }

            if (MultiByteToWideChar(CP_UTF8, 0, line_, -1, text, static_cast<int>(std::size(text))) == 0) {
                text[0] = 0;
            }
            hasLine_ = false;
        }

        // Asynchronous: SAPI speaks on its own thread, and a new line cuts off the one before it.
        const HRESULT spoken = voice->Speak(text, SPF_ASYNC | SPF_PURGEBEFORESPEAK | SPF_IS_NOT_XML, nullptr);

        if (FAILED(spoken) && !failed) {
            failed = true;
            CoreLogError("Coach Overlay: voice: ISpVoice::Speak failed (0x%08lx)", spoken);
        }
    }

    // Stops the line that it is speaking; nothing is left to do if this fails.
    (void)voice->Speak(nullptr, SPF_PURGEBEFORESPEAK, nullptr);
}
