// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "openxr_publisher.h"

#include <d3d11_4.h>
#include <dxgi.h>

#include <algorithm>
#include <cstring>

#include "shared/log.h"

using Microsoft::WRL::ComPtr;
using openxr_share::EyeName;
using openxr_share::kEyes;

namespace {

    int64_t Counter() {
        LARGE_INTEGER c;
        QueryPerformanceCounter(&c);
        return c.QuadPart;
    }

    // The format family of a game's image, as a shared texture can hold it: typeless, so the reader can
    // view it as the game's colour format (an _SRGB view decodes what an _SRGB swapchain holds).
    DXGI_FORMAT Typeless(DXGI_FORMAT f) {
        switch (f) {
            case DXGI_FORMAT_R8G8B8A8_TYPELESS:
            case DXGI_FORMAT_R8G8B8A8_UNORM:
            case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
                return DXGI_FORMAT_R8G8B8A8_TYPELESS;
            case DXGI_FORMAT_B8G8R8A8_TYPELESS:
            case DXGI_FORMAT_B8G8R8A8_UNORM:
            case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
                return DXGI_FORMAT_B8G8R8A8_TYPELESS;
            case DXGI_FORMAT_R10G10B10A2_TYPELESS:
            case DXGI_FORMAT_R10G10B10A2_UNORM:
                return DXGI_FORMAT_R10G10B10A2_TYPELESS;
            case DXGI_FORMAT_R16G16B16A16_TYPELESS:
            case DXGI_FORMAT_R16G16B16A16_FLOAT:
                return DXGI_FORMAT_R16G16B16A16_TYPELESS;
            default:
                return f;
        }
    }

    // Whether the game turned on D3D11's multithread protection for its device context. Only read: the
    // layer copies on that context from the thread that ends the frame.
    openxr_share::ContextProtection ProtectionOf(ID3D11DeviceContext* context) {
        ComPtr<ID3D11Multithread> multithread;

        if (!context || FAILED(context->QueryInterface(IID_PPV_ARGS(&multithread)))) {
            return openxr_share::kProtectionUnknown;
        }

        return multithread->GetMultithreadProtected() ? openxr_share::kProtected : openxr_share::kUnprotected;
    }

    // The same family's plain format, for a device that won't share a typeless texture.
    DXGI_FORMAT Typed(DXGI_FORMAT f) {
        switch (Typeless(f)) {
            case DXGI_FORMAT_R8G8B8A8_TYPELESS:
                return DXGI_FORMAT_R8G8B8A8_UNORM;
            case DXGI_FORMAT_B8G8R8A8_TYPELESS:
                return DXGI_FORMAT_B8G8R8A8_UNORM;
            case DXGI_FORMAT_R10G10B10A2_TYPELESS:
                return DXGI_FORMAT_R10G10B10A2_UNORM;
            case DXGI_FORMAT_R16G16B16A16_TYPELESS:
                return DXGI_FORMAT_R16G16B16A16_FLOAT;
            default:
                return f;
        }
    }

}

bool OpenXrPublisher::Start(ID3D11Device* device, ClockReading clock, void* clockContext) {
    Stop();
    if (!device || !clock) {
        return false;
    }
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    frequency_ = f.QuadPart;

    bool existed = false;

    if (!OpenSharedMemory(&existed)) {
        return false;
    }

    device_ = device;
    device_->GetImmediateContext(&context_);
    multithreaded_ = (device_->GetCreationFlags() & D3D11_CREATE_DEVICE_SINGLETHREADED) == 0;
    clock_ = clock;
    clockContext_ = clockContext;

    ResetHeader();
    ResetCounters();

    // A reader waiting for the game opens the memory now.
    if (UniqueHandle waiting(OpenEventW(EVENT_MODIFY_STATE, FALSE, openxr_share::kSessionEvent)); waiting) {
        SetEvent(waiting.Get());
    }

    CoreLog(
        "frame source: shared memory ready (session %u%s; the game's device is %s)",
        session_,
        existed ? ", kept by a reader since the last one" : "",
        multithreaded_ ? "multithreaded" : "single-threaded"
    );

    thread_ = std::thread([this] {
        try {
            Run();
        } catch (...) {
            CoreLogError("frame source: its thread stopped by an unexpected error");
        }
    });

    return true;
}

bool OpenXrPublisher::OpenSharedMemory(bool* existed) {
    mapping_.Reset(CreateFileMappingW(
        INVALID_HANDLE_VALUE,
        nullptr,
        PAGE_READWRITE,
        0,
        sizeof(openxr_share::Header),
        openxr_share::kMappingName
    ));

    if (!mapping_) {
        CoreLogError("frame source: shared memory not made (%lu): no frames for VR Mirror", GetLastError());
        return false;
    }

    // A reader still holding the last session's memory keeps it alive: it is the same memory again.
    *existed = GetLastError() == ERROR_ALREADY_EXISTS;
    header_.Reset(
        static_cast<openxr_share::Header*>(MapViewOfFile(mapping_.Get(), FILE_MAP_ALL_ACCESS, 0, 0, 0))
    );

    event_.Reset(CreateEventW(nullptr, FALSE, FALSE, openxr_share::kNewImageEvent));
    reader_.Reset(CreateEventW(nullptr, FALSE, FALSE, openxr_share::kReaderEvent));
    stop_.Reset(CreateEventW(nullptr, TRUE, FALSE, nullptr));

    if (!header_ || !event_ || !reader_ || !stop_) {
        CoreLogError("frame source: shared memory not mapped (%lu): no frames for VR Mirror", GetLastError());
        Stop();
        return false;
    }

    return true;
}

void OpenXrPublisher::ResetHeader() {
    openxr_share::Header& h = *header_;

    // The memory is this session's from here: another game's layer stops writing to it.
    h.state.store(0);
    session_ = h.session.fetch_add(1) + 1;
    h.frames.store(0);
    for (openxr_share::EyeCopies& c : h.copies) {
        c.generation.store(0);
        for (auto& t : c.frame) {
            t.store(0);
        }
    }
    for (openxr_share::Record& r : h.records) {
        r.seq.store(0);
    }
    h.displayPeriod.store(0);
    h.clockSeq.store(0);

    h.magic = openxr_share::kMagic;
    h.version = openxr_share::kVersion;
    h.size = sizeof(openxr_share::Header);
    h.processId = GetCurrentProcessId();
    h.counterFrequency = frequency_;
    h.contextProtection = ProtectionOf(context_.Get());

    ComPtr<IDXGIDevice> dxgi;
    ComPtr<IDXGIAdapter> adapter;
    DXGI_ADAPTER_DESC desc = {};
    if (SUCCEEDED(device_.As(&dxgi)) && SUCCEEDED(dxgi->GetAdapter(&adapter))) {
        adapter->GetDesc(&desc);
    }
    h.adapterLow = desc.AdapterLuid.LowPart;
    h.adapterHigh = desc.AdapterLuid.HighPart;

    h.layerSigned.store(Counter());
    h.state.store(openxr_share::kRunning);
}

void OpenXrPublisher::ResetCounters() {
    frame_ = 0;
    stats_ = {};
    timeCount_ = 0;

    for (EyeState& eye : eyes_) {
        eye.next = 0;
        std::fill(eye.pending, eye.pending + openxr_share::kTextures, 0);
        std::fill(eye.held, eye.held + openxr_share::kTextures, 0);
        eye.loggedCopying = false;
        eye.readerSeen = 0;
        eye.readerWas = false;
        eye.state = kNone;
    }
}

void OpenXrPublisher::Stop() {
    if (stop_) {
        SetEvent(stop_.Get());
    }
    if (thread_.joinable()) {
        thread_.join();
    }

    if (readerCallback_) {
        readerCallback_(false, false);  // the session ended, so VR Mirror no longer reads its frames
    }

    if (header_ && OwnsMemory()) {
        header_->state.store(openxr_share::kEnded);
        for (openxr_share::EyeCopies& c : header_->copies) {
            c.generation.store(0);
            for (auto& t : c.frame) {
                t.store(0);
            }
        }
        if (event_) {
            SetEvent(event_.Get());  // the readers look at once
        }
    }

    for (int e = 0; e < kEyes; e++) {
        ReleaseTextures(e);
        eyes_[e].state = kNone;
    }

    context_.Reset();
    device_.Reset();
    header_.Reset();
    for (UniqueHandle* h : {&mapping_, &event_, &reader_, &stop_}) {
        h->Reset();
    }
}

bool OpenXrPublisher::ReaderThere(int eye, int64_t now) const {
    if (!OwnsMemory()) {
        return false;  // it reads the other game's frames
    }

    const int64_t signed_ = header_->copies[eye].readerSigned.load();
    return signed_ != 0 && now - signed_ < static_cast<int64_t>(openxr_share::kReaderTimeoutS * frequency_);
}

// The publisher's thread: twice a second, and at once when a reader starts, it signs, reads the clock while a
// reader is there, and makes or lets go of each eye's textures.
void OpenXrPublisher::Run() {
    bool readerWas = false, debugWas = false;
    const HANDLE wake[2] = {stop_.Get(), reader_.Get()};

    // A reader's event wakes one thread, so it is left to the game that the memory belongs to.
    while (WaitForMultipleObjects(OwnsMemory() ? 2 : 1, wake, FALSE, 500) != WAIT_OBJECT_0) {
        const int64_t now = Counter();

        if (OwnsMemory()) {
            header_->layerSigned.store(now);

            // A game that ends while this session starts can write its end over this session's state, because
            // it checked just before that the memory was its own. This session still runs.
            uint32_t ended = openxr_share::kEnded;
            header_->state.compare_exchange_strong(ended, openxr_share::kRunning);
        }

        bool there[kEyes] = {};
        bool anyThere = false;

        for (int e = 0; e < kEyes; e++) {
            there[e] = ReaderThere(e, now);
            anyThere = anyThere || there[e];
        }

        const bool debug = anyThere && header_->readerDebug.load() != 0;

        // Call the callback before logging, so the log lines below are written or dropped according to the
        // reader's new Debug setting.
        if (readerCallback_ && (anyThere != readerWas || debug != debugWas)) {
            readerCallback_(anyThere, debug);
        }

        for (int e = 0; e < kEyes; e++) {
            if (there[e] != eyes_[e].readerWas) {
                CoreLog(
                    "frame source: VR Mirror %s the %s eye",
                    there[e] ? "reads" : "stopped reading",
                    EyeName(e)
                );
            }

            eyes_[e].readerWas = there[e];
        }

        readerWas = anyThere;
        debugWas = debug;

        if (anyThere) {
            ReadClock();
        }

        for (int e = 0; e < kEyes; e++) {
            TendTextures(e, now, there[e]);
        }
    }
}

// Makes the eye's textures for a reader that is there, and lets them go 10 s after the last one left, or
// when the game's image changed size. The publisher's thread.
void OpenXrPublisher::TendTextures(int eye, int64_t now, bool there) {
    EyeState& s = eyes_[eye];

    if (!there) {
        if (s.state == kReady && s.readerSeen
            && now - s.readerSeen > openxr_share::kReleaseAfterS * frequency_) {
            s.state = kRetiring;  // the game's thread lets go of them at its next frame
        }
    } else {
        s.readerSeen = now;
    }

    const uint32_t w = s.wantedWidth, h = s.wantedHeight, f = s.wantedFormat;
    if (s.state == kReady
        && (w != s.textures.width || h != s.textures.height
            || Typed(DXGI_FORMAT(f)) != Typed(DXGI_FORMAT(s.textures.format)))) {
        s.state = kRetiring;  // the game's image changed size: made again once let go
    }

    if (!multithreaded_) {
        return;  // the game's thread does the rest itself
    }
    if (s.state == kRetired) {
        ReleaseTextures(eye);
        s.state = kNone;
    }

    if (s.state == kNone && there && w && h) {
        if (MakeTextures(eye)) {
            s.state = kReady;
        }
    }
}

void OpenXrPublisher::ReadClock() {
    // The runtime converts a given counter moment exactly, so the reading has no gap around it.
    const int64_t counter = Counter();
    int64_t time = 0;
    if (!clock_(clockContext_, counter, &time)) {
        return;
    }
    openxr_share::Header& h = *header_;
    const uint32_t s = h.clockSeq.load();
    h.clockSeq.store(s + 1);  // odd: being written
    h.clockCounterBefore = h.clockCounterAfter = counter;
    h.clockTime = time;
    h.clockSeq.store(s + 2);
}

bool OpenXrPublisher::MakeTextures(int eye) {
    EyeState& s = eyes_[eye];
    const uint32_t w = s.wantedWidth, h = s.wantedHeight;
    const DXGI_FORMAT game = DXGI_FORMAT(s.wantedFormat.load());
    const int64_t t0 = Counter();
    Textures t;

    D3D11_TEXTURE2D_DESC td = {};
    td.Width = w;
    td.Height = h;
    td.MipLevels = td.ArraySize = 1;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    td.MiscFlags = D3D11_RESOURCE_MISC_SHARED;

    for (DXGI_FORMAT format : {Typeless(game), Typed(game)}) {
        td.Format = format;
        bool ok = true;
        for (auto& tex : t.texture) {
            ok = ok && SUCCEEDED(device_->CreateTexture2D(&td, nullptr, &tex));
        }
        if (ok) {
            break;
        }
        for (auto& tex : t.texture) {
            tex.Reset();
        }
    }

    if (!t.texture[0]) {
        CoreLogError(
            "frame source: shared textures of the %s eye %ux%u (format %u) not made",
            EyeName(eye),
            w,
            h,
            unsigned(game)
        );

        return false;
    }

    t.width = w, t.height = h, t.format = td.Format;
    D3D11_QUERY_DESC event = {D3D11_QUERY_EVENT, 0}, disjoint = {D3D11_QUERY_TIMESTAMP_DISJOINT, 0},
                     stamp = {D3D11_QUERY_TIMESTAMP, 0};

    uint64_t handles[openxr_share::kTextures] = {};
    for (int k = 0; k < openxr_share::kTextures; k++) {
        if (FAILED(device_->CreateQuery(&event, &t.done[k]))) {
            return false;
        }
        device_->CreateQuery(&disjoint, &t.disjoint[k]);  // timing is optional
        device_->CreateQuery(&stamp, &t.before[k]);
        device_->CreateQuery(&stamp, &t.after[k]);
        ComPtr<IDXGIResource> res;
        HANDLE shared = nullptr;
        if (FAILED(t.texture[k].As(&res)) || FAILED(res->GetSharedHandle(&shared))) {
            return false;
        }
        handles[k] = reinterpret_cast<uint64_t>(shared);
    }

    // Making the textures takes a few milliseconds, in which another game's session can have started.
    if (!OwnsMemory()) {
        return false;
    }

    s.textures = t;
    openxr_share::EyeCopies& c = header_->copies[eye];
    c.width = w;
    c.height = h;
    c.format = td.Format;
    c.gameFormat = s.gameFormat;
    for (int k = 0; k < openxr_share::kTextures; k++) {
        c.handle[k] = handles[k];
        c.frame[k].store(0);
    }

    if (++s.timesMade == 0) {
        s.timesMade = 1;  // generation 0 means none
    }

    // The session's number is in the upper half, so that no two sessions have the same generation.
    c.generation.store(session_ << 16 | s.timesMade);

    CoreLog(
        "frame source: 3 shared textures of the %s eye %ux%u, format %u, %.0f MB, made in %.1f ms",
        EyeName(eye),
        w,
        h,
        unsigned(td.Format),
        3.0 * w * h * 4 / 1e6,
        double(Counter() - t0) * 1000 / frequency_
    );

    return true;
}

void OpenXrPublisher::ReleaseTextures(int eye) {
    EyeState& s = eyes_[eye];

    if (!s.textures.texture[0]) {
        return;
    }

    if (header_ && OwnsMemory()) {
        openxr_share::EyeCopies& c = header_->copies[eye];
        c.generation.store(0);
        for (auto& t : c.frame) {
            t.store(0);
        }
    }

    s.textures = {};
    CoreLog("frame source: shared textures of the %s eye let go", EyeName(eye));
}

void OpenXrPublisher::CheckCopies(int eye) {
    EyeState& s = eyes_[eye];
    Textures& t = s.textures;
    bool finished = false;

    for (int k = 0; k < openxr_share::kTextures; k++) {
        if (!s.pending[k]) {
            continue;
        }
        if (context_->GetData(t.done[k].Get(), nullptr, 0, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) {
            continue;
        }

        if (OwnsMemory()) {
            header_->copies[eye].frame[k].store(s.pending[k]);
        }

        s.held[k] = s.pending[k];
        s.pending[k] = 0;
        finished = true;

        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dj;
        UINT64 b = 0, a = 0;
        if (t.disjoint[k] && t.before[k] && t.after[k]
            && context_->GetData(t.disjoint[k].Get(), &dj, sizeof(dj), D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK
            && context_->GetData(t.before[k].Get(), &b, sizeof(b), D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK
            && context_->GetData(t.after[k].Get(), &a, sizeof(a), D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK
            && !dj.Disjoint && dj.Frequency && a >= b && timeCount_ < kTimes) {
            times_[timeCount_++] = double(a - b) * 1000 / double(dj.Frequency);
        }
    }

    if (finished) {
        SetEvent(event_.Get());
    }
}

void OpenXrPublisher::Publish(const OpenXrPublishedFrame& f) {
    if (!header_) {
        return;
    }

    const int64_t now = Counter();
    stats_.frames++;

    int texture[kEyes];
    for (int e = 0; e < kEyes; e++) {
        texture[e] = PrepareCopy(e, f.image[e], now);
    }

    if (!OwnsMemory()) {
        return;
    }

    const uint64_t n = ++frame_;

    WriteRecord(n, f, texture);

    for (int e = 0; e < kEyes; e++) {
        if (texture[e] >= 0) {
            Copy(e, texture[e], n, f.image[e]);
        }
    }
}

// One eye's part of a frame before its record is written: the textures' state, the copies found finished,
// and the texture this frame's image goes into (-1: not copied). The game's thread.
int OpenXrPublisher::PrepareCopy(int eye, const OpenXrPublishedImage& image, int64_t now) {
    int state = UpdateTextureState(eye);
    const bool reader = ReaderThere(eye, now);

    NoteSource(eye, image, reader);

    if (!multithreaded_ && state == kNone && reader && image.texture && MakeTextures(eye)) {
        eyes_[eye].state = state = kReady;
    }
    if (state == kReady) {
        CheckCopies(eye);
    }

    return ClaimTexture(eye, state, reader, image);
}

int OpenXrPublisher::UpdateTextureState(int eye) {
    // The textures' state: what the publisher's thread asked for, or (single-threaded device) all of it.
    EyeState& s = eyes_[eye];
    int state = s.state;

    if (state == kRetiring) {
        std::fill(s.pending, s.pending + openxr_share::kTextures, 0);  // their copies are no longer looked at
        std::fill(s.held, s.held + openxr_share::kTextures, 0);
        if (multithreaded_) {
            s.state = state = kRetired;
        } else {
            ReleaseTextures(eye);
            s.state = state = kNone;
        }
    }

    return state;
}

void OpenXrPublisher::NoteSource(int eye, const OpenXrPublishedImage& image, bool reader) {
    if (!image.texture) {
        return;
    }

    EyeState& s = eyes_[eye];
    const uint32_t width = image.box.right - image.box.left, height = image.box.bottom - image.box.top;
    D3D11_TEXTURE2D_DESC sd;
    image.texture->GetDesc(&sd);
    const bool changed = width != s.wantedWidth || height != s.wantedHeight || sd.Format != s.wantedFormat;
    s.wantedWidth = width, s.wantedHeight = height, s.wantedFormat = sd.Format,
    s.gameFormat = image.gameFormat;

    // The image's size is known now (the first frame, or a new size): the publisher's thread makes
    // the textures at once for a reader that is there, not at its next tick.
    if (changed && reader) {
        SetEvent(reader_.Get());
    }
}

int OpenXrPublisher::ClaimTexture(int eye, int state, bool reader, const OpenXrPublishedImage& image) {
    EyeState& s = eyes_[eye];
    const uint32_t width = image.box.right - image.box.left, height = image.box.bottom - image.box.top;

    if (state != kReady || !reader || !image.texture || width != s.textures.width
        || height != s.textures.height) {
        return -1;
    }

    openxr_share::EyeCopies& c = header_->copies[eye];
    const int candidate = s.next;

    if (s.pending[candidate]) {
        stats_.copyPending++;
        return -1;
    }

    // This side's mark first, then the readers' (openxr_share.h): one of the two backs off.
    c.frame[candidate].store(0);
    if (openxr_share::ReaderCount(c.readerBusy.load(), candidate) != 0) {
        c.frame[candidate].store(s.held[candidate]);
        stats_.readerBusy++;
        return -1;
    }

    s.held[candidate] = 0;
    s.next = (s.next + 1) % openxr_share::kTextures;
    return candidate;
}

void OpenXrPublisher::WriteRecord(uint64_t n, const OpenXrPublishedFrame& f, const int texture[kEyes]) {
    openxr_share::Header& h = *header_;

    openxr_share::Record& r = h.records[(n - 1) % openxr_share::kRecords];
    r.seq.store(2 * n - 1);
    r.frame = n;
    r.displayTime = f.displayTime;
    r.endFrameCounter = f.endFrameCounter;
    std::memcpy(r.eye, f.eye, sizeof(r.eye));
    std::memcpy(r.fov, f.fov, sizeof(r.fov));

    for (int e = 0; e < kEyes; e++) {
        const OpenXrPublishedImage& from = f.image[e];
        openxr_share::EyeImage& to = r.image[e];
        to.texture = texture[e];
        to.x = int32_t(from.box.left), to.y = int32_t(from.box.top);
        to.width = int32_t(from.box.right - from.box.left),
        to.height = int32_t(from.box.bottom - from.box.top);
        to.gameImage = from.gameImage, to.imagesHeld = from.imagesHeld;
        to.releasedDuringEnd = from.releasedDuringEnd, to.releaseThread = from.releaseThread;
    }

    r.endThread = f.endThread;
    r.seq.store(2 * n);
    h.frames.store(n);
}

void OpenXrPublisher::Copy(int eye, int k, uint64_t n, const OpenXrPublishedImage& image) {
    EyeState& s = eyes_[eye];
    Textures& t = s.textures;

    if (!s.loggedCopying) {
        CoreLog(
            "frame source: copying the %s eye's image, %ux%u from %d,%d of format %u",
            EyeName(eye),
            image.box.right - image.box.left,
            image.box.bottom - image.box.top,
            int(image.box.left),
            int(image.box.top),
            unsigned(image.gameFormat)
        );

        s.loggedCopying = true;
    }

    const bool timed = t.disjoint[k] && t.before[k] && t.after[k];
    if (timed) {
        context_->Begin(t.disjoint[k].Get());
        context_->End(t.before[k].Get());
    }

    context_->CopySubresourceRegion(
        t.texture[k].Get(),
        0,
        0,
        0,
        0,
        image.texture,
        image.subresource,
        &image.box
    );
    if (timed) {
        context_->End(t.after[k].Get());
        context_->End(t.disjoint[k].Get());
    }

    context_->End(t.done[k].Get());
    s.pending[k] = n;
    stats_.copied[eye]++;
}

OpenXrPublisherStats OpenXrPublisher::TakeStats() {
    OpenXrPublisherStats s = stats_;
    s.timed = uint32_t(timeCount_);
    if (timeCount_ > 0) {
        std::sort(times_, times_ + timeCount_);
        s.gpuP50 = times_[timeCount_ / 2];
        s.gpuP99 = times_[std::min(timeCount_ - 1, int(timeCount_ * 0.99))];
        s.gpuMax = times_[timeCount_ - 1];
    }

    stats_ = {};
    timeCount_ = 0;
    return s;
}
