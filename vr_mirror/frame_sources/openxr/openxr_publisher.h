// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// OpenXrPublisher: the OpenXR layer's part that hands the game's frames to VR Mirror through the
// shared memory of openxr_share.h. Per frame, on the game's thread, after the frame went on to the
// runtime: a record of it (its display time, the eyes' poses and fields of view), and, for each eye that a
// reader is there for, one GPU copy of the eye's image into one of the eye's three shared textures, with a
// marker after it that a later frame checks without waiting or flushing; a finished copy is announced by an
// event. A thread of its own signs the layer's presence once a second, reads the runtime's clock for the
// readers, and makes an eye's textures when a reader of the eye comes (lets them go 10 s after the last
// one left).
//
// Nothing here ever makes the game wait: no locks, no CPU waits on the GPU, no flushes, nothing
// allocated per frame. An eye's image whose texture a reader still reads is simply not copied. Once another
// game's session has taken the shared memory over, this one copies nothing more and writes nothing to it.
//
// Plain D3D11 and Windows calls only: it doesn't know OpenXR (the layer passes plain values) and is also
// what the e2e tests' fake game publishes with, so the tests run the layer's own code.
#pragma once

#include <windows.h>
#include <d3d11.h>
#include <wrl/client.h>

#include <atomic>
#include <cstdint>
#include <thread>

#include "openxr_share.h"
#include "shared/unique_handle.h"

// One eye's image as the game handed it to the headset.
struct OpenXrPublishedImage {
    ID3D11Texture2D* texture = nullptr;  // the game's swapchain image; nullptr: none known
    UINT subresource = 0;
    D3D11_BOX box = {};       // the part of it the eye shows
    uint32_t gameFormat = 0;  // the swapchain's DXGI_FORMAT

    // How the game handed it over (openxr_share::EyeImage has their meaning).
    int32_t gameImage = -1;
    uint32_t imagesHeld = 0, releasedDuringEnd = 0, releaseThread = 0;
};

// One frame as the game handed it to the headset.
struct OpenXrPublishedFrame {
    int64_t displayTime = 0;      // XrTime (ns) it was drawn for
    int64_t endFrameCounter = 0;  // performance counter when xrEndFrame returned
    openxr_share::Pose eye[openxr_share::kEyes] = {};
    openxr_share::Fov fov[openxr_share::kEyes] = {};
    OpenXrPublishedImage image[openxr_share::kEyes];
    uint32_t endThread = 0;  // the game's thread that ended the frame
};

// The publisher's numbers since the last TakeStats (the game's thread).
struct OpenXrPublisherStats {
    uint32_t frames = 0;                        // frames published
    uint32_t copied[openxr_share::kEyes] = {};  // ...whose eye's image was copied, per eye
    uint32_t readerBusy = 0;   // eyes' images not copied: a reader was reading the next texture
    uint32_t copyPending = 0;  // ...: the next texture's copy wasn't finished yet
    uint32_t timed = 0;        // copies whose GPU time was read
    double gpuP50 = 0, gpuP99 = 0, gpuMax = 0;  // their GPU time (ms)
};

class OpenXrPublisher {
public:
    // The runtime's time (XrTime, ns) for performance-counter moment `counter`; false if it can't say.
    using ClockReading = bool (*)(void* context, int64_t counter, int64_t* time);
    // Called on the publisher's thread when VR Mirror connects or disconnects as a reader of any eye
    // (`connected`), or turns its Debug setting on or off (`debug`). Stop calls it with false, false.
    using ReaderCallback = void (*)(bool connected, bool debug);

    ~OpenXrPublisher() { Stop(); }

    // Sets the reader callback, which the layer's log uses to decide whether to write. Call it before Start.
    void SetReaderCallback(ReaderCallback callback) { readerCallback_ = callback; }

    // The game's D3D11 session started (the game's thread): makes the shared memory and starts the
    // publisher's own thread. `clock` reads the runtime's clock (any thread). False, with nothing made,
    // if the memory can't be made.
    bool Start(ID3D11Device* device, ClockReading clock, void* clockContext);
    // The session ends (the game's thread): notifies the readers, stops the thread, lets go of everything.
    void Stop();
    bool Started() const { return static_cast<bool>(header_); }

    // The display period from xrWaitFrame (ns). Any thread.
    void SetDisplayPeriod(int64_t ns) {
        if (header_ && OwnsMemory()) {
            header_->displayPeriod.store(ns, std::memory_order_relaxed);
        }
    }

    // The game's thread, after the frame went on to the runtime: records it, and copies the image of each
    // eye that a reader is there for, if the eye's next texture is free.
    void Publish(const OpenXrPublishedFrame& f);

    // The game's thread: the numbers since the last call.
    OpenXrPublisherStats TakeStats();

private:
    enum TextureState : int { kNone, kReady, kRetiring, kRetired };

    struct Textures {
        Microsoft::WRL::ComPtr<ID3D11Texture2D> texture[openxr_share::kTextures];
        Microsoft::WRL::ComPtr<ID3D11Query> done[openxr_share::kTextures];
        Microsoft::WRL::ComPtr<ID3D11Query> disjoint[openxr_share::kTextures];
        Microsoft::WRL::ComPtr<ID3D11Query> before[openxr_share::kTextures];
        Microsoft::WRL::ComPtr<ID3D11Query> after[openxr_share::kTextures];
        uint32_t width = 0, height = 0, format = 0;
    };

    // One eye's copies: its textures and the copies on their way.
    struct EyeState {
        // The textures: made and let go by the publisher's thread (or the game's for a single-threaded
        // device), used by the game's thread only in kReady; the game's thread confirms kRetiring with
        // kRetired, after which it no longer touches them.
        Textures textures;
        std::atomic<int> state{kNone};
        // game's thread
        std::atomic<uint32_t> wantedWidth{0}, wantedHeight{0}, wantedFormat{0}, gameFormat{0};

        // The thread that makes the textures.
        uint16_t timesMade = 0;  // how often the textures were made, for EyeCopies::generation

        // The publisher's thread.
        int64_t readerSeen = 0;  // performance counter when a reader of the eye was last there
        bool readerWas = false;

        // The game's thread.
        int next = 0;
        uint64_t pending[openxr_share::kTextures] = {};  // the frame whose copy is on the GPU; 0 none
        uint64_t held[openxr_share::kTextures] = {};     // the frame whose finished copy the texture holds
        bool loggedCopying = false;
    };

    void Run();
    void TendTextures(int eye, int64_t now, bool there);  // the publisher's thread
    bool OpenSharedMemory(bool* existed);
    void ResetHeader();
    // Whether the memory still belongs to this session, not to a later one of another game. Any thread.
    bool OwnsMemory() const { return header_->session.load() == session_; }
    void ResetCounters();
    int UpdateTextureState(int eye);
    void NoteSource(int eye, const OpenXrPublishedImage& image, bool reader);
    int PrepareCopy(int eye, const OpenXrPublishedImage& image, int64_t now);
    int ClaimTexture(int eye, int state, bool reader, const OpenXrPublishedImage& image);
    void WriteRecord(uint64_t n, const OpenXrPublishedFrame& f, const int texture[openxr_share::kEyes]);
    void Copy(int eye, int k, uint64_t n, const OpenXrPublishedImage& image);
    bool ReaderThere(int eye, int64_t now) const;
    // from the eye's wanted*; the publisher's thread, or the game's for a single-threaded device
    bool MakeTextures(int eye);
    void ReleaseTextures(int eye);
    void CheckCopies(int eye);  // the game's thread: marks finished copies, reads their GPU time
    void ReadClock();           // the publisher's thread

    Microsoft::WRL::ComPtr<ID3D11Device> device_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context_;  // the game's immediate context: the game's thread
    bool multithreaded_ = true;  // the device may be used from the publisher's thread
    ClockReading clock_ = nullptr;
    void* clockContext_ = nullptr;
    ReaderCallback readerCallback_ = nullptr;
    UniqueHandle mapping_, event_, stop_, reader_;
    MappedView<openxr_share::Header> header_;
    uint32_t session_ = 0;   // this session's number in the memory, set before the thread starts
    int64_t frequency_ = 1;  // performance-counter ticks per second
    std::thread thread_;

    EyeState eyes_[openxr_share::kEyes];

    // The game's thread.
    uint64_t frame_ = 0;
    OpenXrPublisherStats stats_;
    static constexpr int kTimes = 1024;
    double times_[kTimes] = {};  // GPU copy times since TakeStats (ms)
    int timeCount_ = 0;
};
