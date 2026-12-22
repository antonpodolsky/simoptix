// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "wasapi_player.h"

#include <windows.h>
#include <audioclient.h>
#include <avrt.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstdio>

#include "shared/unique_handle.h"

using Microsoft::WRL::ComPtr;

namespace {

    // The device's buffer, in 100 ns units: 0.1 s, so a busy CPU doesn't interrupt the sound. It delays
    // nothing, because the device plays the first samples as soon as it starts.
    constexpr REFERENCE_TIME kBuffer = 1000000;
    constexpr DWORD kSignalWaitMs = 200;  // a device that is gone sends no more signals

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

    private:
        HRESULT result_;
    };

    // The default output device in shared mode, which signals `ready` when it wants samples.
    struct Output {
        ComPtr<IAudioClient> client;
        ComPtr<IAudioRenderClient> render;
        UniqueHandle ready;
        UINT32 bufferFrames = 0;
    };

    bool Succeeded(HRESULT hr, const char* call, std::string* error) {
        if (SUCCEEDED(hr)) {
            return true;
        }

        char text[96];
        snprintf(text, sizeof(text), "%s failed (0x%08lx)", call, hr);
        *error = text;
        return false;
    }

    bool Open(int sampleRate, Output* out, std::string* error) {
        ComPtr<IMMDeviceEnumerator> devices;
        HRESULT
        hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&devices));

        if (!Succeeded(hr, "CoCreateInstance(MMDeviceEnumerator)", error)) {
            return false;
        }

        ComPtr<IMMDevice> device;
        hr = devices->GetDefaultAudioEndpoint(eRender, eConsole, &device);

        if (!Succeeded(hr, "IMMDeviceEnumerator::GetDefaultAudioEndpoint", error)) {
            return false;
        }

        hr = device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, &out->client);

        if (!Succeeded(hr, "IMMDevice::Activate", error)) {
            return false;
        }

        WAVEFORMATEX format = {};
        format.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
        format.nChannels = 1;
        format.nSamplesPerSec = static_cast<DWORD>(sampleRate);
        format.wBitsPerSample = 32;
        format.nBlockAlign = sizeof(float);
        format.nAvgBytesPerSec = format.nSamplesPerSec * sizeof(float);

        hr = out->client->Initialize(
            AUDCLNT_SHAREMODE_SHARED,
            AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM
                | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
            kBuffer,
            0,
            &format,
            nullptr
        );

        if (!Succeeded(hr, "IAudioClient::Initialize", error)) {
            return false;
        }

        out->ready.Reset(CreateEventW(nullptr, FALSE, FALSE, nullptr));

        if (!out->ready) {
            return Succeeded(HRESULT_FROM_WIN32(GetLastError()), "CreateEvent", error);
        }

        hr = out->client->SetEventHandle(out->ready.Get());

        if (!Succeeded(hr, "IAudioClient::SetEventHandle", error)) {
            return false;
        }

        hr = out->client->GetBufferSize(&out->bufferFrames);

        if (!Succeeded(hr, "IAudioClient::GetBufferSize", error)) {
            return false;
        }

        return Succeeded(
            out->client->GetService(IID_PPV_ARGS(&out->render)),
            "IAudioClient::GetService",
            error
        );
    }

}

void WasapiPlayer::Start(Reports reports) {
    if (thread_.joinable()) {
        return;
    }

    reports_ = std::move(reports);
    stop_ = false;
    thread_ = std::thread([this] {
        // An exception escaping a thread would end the program; report it and play no more.
        try {
            Run();
        } catch (...) {
            reports_.failed("the player's thread stopped by an unexpected error");
        }
    });
}

void WasapiPlayer::Stop() {
    if (!thread_.joinable()) {
        return;
    }

    {
        const std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
        active_ = false;
    }

    wake_.notify_one();
    thread_.join();
}

void WasapiPlayer::Begin(int sampleRate) {
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        active_ = true;
        complete_ = false;
        line_++;
        sampleRate_ = sampleRate;
        samples_.clear();
        played_ = 0;
    }

    wake_.notify_one();
}

void WasapiPlayer::Add(const float* samples, size_t count) {
    {
        const std::lock_guard<std::mutex> lock(mutex_);

        if (!active_) {
            return;
        }

        samples_.insert(samples_.end(), samples, samples + count);
    }

    wake_.notify_one();
}

void WasapiPlayer::End() {
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        complete_ = true;
    }

    wake_.notify_one();
}

void WasapiPlayer::Cut() {
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        active_ = false;
    }

    wake_.notify_one();
}

void WasapiPlayer::Run() {
    const ComScope com;  // a failure shows in the first call that needs COM
    bool failed = false;

    // Windows' scheduling class for sound: the thread keeps up while a game uses the whole CPU. Without it,
    // only a gap in the sound is more likely. Windows takes the class back when the thread ends.
    DWORD task = 0;
    (void)AvSetMmThreadCharacteristicsW(L"Audio", &task);

    for (;;) {
        unsigned line = 0;
        int sampleRate = 0;

        {
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait(lock, [this] { return stop_ || active_; });

            if (stop_) {
                return;
            }

            line = line_;
            sampleRate = sampleRate_;
        }

        std::string error;

        if (Play(line, sampleRate, &error)) {
            failed = false;
            continue;
        }

        if (!failed) {
            failed = true;
            reports_.failed(error);
        }

        // The rest of a line that can't play is dropped.
        const std::lock_guard<std::mutex> lock(mutex_);
        active_ = active_ && line_ != line;
    }
}

bool WasapiPlayer::Play(unsigned line, int sampleRate, std::string* error) {
    Output out;

    // The device opens while the first sentence is still being made, so it costs the line no time.
    if (!Open(sampleRate, &out, error)) {
        return false;
    }

    {
        std::unique_lock<std::mutex> lock(mutex_);
        wake_.wait(lock, [&] { return !IsCurrent(line) || complete_ || !samples_.empty(); });
    }

    Line state = Line::kPlays;

    if (!Fill(line, out.client.Get(), out.render.Get(), out.bufferFrames, &state, error)) {
        return false;
    }

    if (state == Line::kPlays) {
        if (!Succeeded(out.client->Start(), "IAudioClient::Start", error)) {
            return false;
        }

        reports_.started(line);
    }

    while (state == Line::kPlays) {
        (void)WaitForSingleObject(out.ready.Get(), kSignalWaitMs);  // Fill finds a device that is gone

        if (!Fill(line, out.client.Get(), out.render.Get(), out.bufferFrames, &state, error)) {
            return false;
        }
    }

    (void)out.client->Stop();  // the client is released next
    reports_.ended(line, state == Line::kEnded);
    return true;
}

bool WasapiPlayer::Fill(
    unsigned line,
    IAudioClient* client,
    IAudioRenderClient* render,
    unsigned bufferFrames,
    Line* state,
    std::string* error
) {
    UINT32 padding = 0;

    if (!Succeeded(client->GetCurrentPadding(&padding), "IAudioClient::GetCurrentPadding", error)) {
        return false;
    }

    const std::lock_guard<std::mutex> lock(mutex_);

    if (!IsCurrent(line)) {
        *state = Line::kCut;
        return true;
    }

    const size_t left = samples_.size() - played_;

    if (left == 0) {
        if (complete_ && padding == 0) {
            active_ = false;
            *state = Line::kEnded;
        }

        return true;
    }

    const UINT32 count = static_cast<UINT32>(std::min<size_t>(left, bufferFrames - padding));

    if (count == 0) {
        return true;
    }

    BYTE* data = nullptr;

    if (!Succeeded(render->GetBuffer(count, &data), "IAudioRenderClient::GetBuffer", error)) {
        return false;
    }

    std::copy_n(samples_.data() + played_, count, reinterpret_cast<float*>(data));
    played_ += count;
    return Succeeded(render->ReleaseBuffer(count, 0), "IAudioRenderClient::ReleaseBuffer", error);
}
