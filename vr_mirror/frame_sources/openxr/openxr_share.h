// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The memory the OpenXR layer shares with VR Mirror: what the layer publishes about each frame the
// game hands the headset, where its copies of the eyes' images are, and the little the readers report
// back to the layer. The layer (openxr_publisher.*) writes it, the OpenXR frame source in VR Mirror
// (openxr_source.*) reads it; the e2e tests' fake game writes it with the layer's own code.
//
// The layer makes it when the game's D3D11 session starts, as a named file mapping in this Windows
// session (kMappingName), and sets the event kNewImageEvent each time a copy of an image is finished;
// a reader sets kReaderEvent when it starts, and the layer sets a waiting reader's kSessionEvent.
// Only plain data and fixed sizes: no pointers, no OpenXR or D3D types, so both sides (64-bit) agree by
// construction. kVersion changes with each change that an older build of either side would read incorrectly.
//
// Two games can have a session at the same time, for example while one closes and the next one starts.
// The memory then belongs to the session that started last (Header::session). The layer in the other game
// writes nothing to it from then on, not even that its own session ended.
//
// Each eye has its own kTextures shared textures and its own readers (EyeCopies): a reader signs for the
// eye it shows, and the layer copies the image of each eye that a reader signs for, so two OBS sources
// can show the two eyes. With one eye read, the other is neither made nor copied.
//
// Each frame (Record), in order: the layer's frame number, the display time the game drew it for, the
// two eyes' poses and fields of view as the game passed them, and per eye (EyeImage) which of that eye's
// shared textures holds its image (-1: none, not copied) and how the game handed that image over (which
// swapchain image, on which threads). A record is written under a sequence count (odd while it is
// written), so a reader never takes half of one. The image in an eye's texture k is frame `frame[k]`'s
// once its copy is finished on the GPU; 0 while one is being copied in.
//
// Who may touch a texture: the layer copies into an eye's texture k only while no reader reads it
// (readerBusy's count for k is 0; several readers can read at once: two OBS sources, or OBS and the
// layer's check), and a reader reads texture k only while frame[k] still holds the frame it wants. Each
// side first writes its own mark (the layer: frame[k] = 0; a reader: its count up), then looks at the
// other's (all sequentially consistent), so at least one of them sees the other and backs off: the layer
// skips that frame's copy, or the reader skips that frame. Nobody waits.
//
// Times: XrTime (nanoseconds on the runtime's clock), as the game passes them. The clock reading (the
// runtime's time converted from a performance-counter moment, between two counter readings) lets the
// reader put them on the performance counter.
#pragma once

#include <atomic>
#include <cstdint>

namespace openxr_share {

    constexpr const wchar_t* kMappingName = L"Local\\SimOptix.OpenXR.FrameSource";
    // The name keeps the word the first layers shipped with, so installed layers and VR Mirror still meet.
    constexpr const wchar_t* kNewImageEvent = L"Local\\SimOptix.OpenXR.FrameSource.NewPicture";
    // Set by a reader when it starts reading, so the layer makes its textures at once rather than at its
    // thread's next tick (half a second).
    constexpr const wchar_t* kReaderEvent = L"Local\\SimOptix.OpenXR.FrameSource.Reader";
    // Made by a reader waiting for the game (manual reset), set by the layer when the game's session starts,
    // so the reader opens the memory at once rather than at its next look (once a second).
    constexpr const wchar_t* kSessionEvent = L"Local\\SimOptix.OpenXR.FrameSource.Session";
    constexpr uint32_t kMagic = 0x46584F53;  // "SOXF"
    constexpr uint32_t kVersion = 4;
    constexpr int kEyes = 2;      // the projection layer's views 0 (left) and 1 (right)
    constexpr int kTextures = 3;  // per eye

    // An eye's name, for the logs: "left" (0) or "right" (1).
    inline const char* EyeName(int eye) {
        return eye == 0 ? "left" : "right";
    }
    constexpr int kRecords = 256;  // about 2.8 s of frames at 90 Hz

    // A reader of an eye counts as there while it signs within this long (performance-counter seconds); it
    // signs twice a second.
    constexpr double kReaderTimeoutS = 1.5;
    // An eye's textures are let go after its last reader has been gone this long (seconds).
    constexpr double kReleaseAfterS = 10.0;
    // The layer signs once a second; a reader takes it as gone after this long without a sign (seconds).
    constexpr double kLayerTimeoutS = 3.0;

    // OpenXR's pose: the orientation (x, y, z, w) and position (metres) in the game's reference space
    // (right-handed, +Y up, -Z forward).
    struct Pose {
        float qx, qy, qz, qw;
        float px, py, pz;
    };

    // OpenXR's field of view: the angles of the four edges from the view's axis (radians; left and down
    // negative).
    struct Fov {
        float left, right, up, down;
    };

    // One eye's image in a frame.
    struct EyeImage {
        int32_t texture;  // the eye's shared texture its image is copied into; -1: not copied
        // the part of the game's image copied (pixels); the texture holds it at 0, 0
        int32_t x, y, width, height;

        // How the game handed the image over, for the frame trace.
        int32_t gameImage;    // the swapchain image the frame shows; -1: none known
        uint32_t imagesHeld;  // that swapchain's images the game held acquired as it ended the frame
        uint32_t
            releasedDuringEnd;   // that swapchain's images it released while xrEndFrame was in the runtime
        uint32_t releaseThread;  // the game's thread that released the image
    };

    struct Record {
        std::atomic<uint64_t> seq;  // 2 * frame once written; odd while it is written
        uint64_t frame;             // the layer's count of frames in this session, from 1
        int64_t displayTime;        // XrTime (ns) the game drew it for (XrFrameEndInfo::displayTime)
        int64_t endFrameCounter;    // performance counter when xrEndFrame returned to the layer
        Pose eye[kEyes];            // the projection layer's views, as passed
        Fov fov[kEyes];
        EyeImage image[kEyes];
        uint32_t endThread;  // the game's thread that ended the frame (Windows thread id)
    };

    // One eye's shared textures (legacy D3D11 shared handles), made while a reader of the eye is there, and
    // its readers.
    struct EyeCopies {
        std::atomic<uint32_t> generation;  // changes each time they are made; 0: there are none. Each
                                           // session counts from 1 again: compare Header::session too
        uint32_t width, height;            // pixels
        uint32_t format;                   // DXGI_FORMAT of the shared textures
        uint32_t gameFormat;               // DXGI_FORMAT of the game's swapchain (its colour meaning)
        uint64_t handle[kTextures];
        std::atomic<uint64_t> frame[kTextures];  // the frame whose image texture k holds; 0: none

        // The readers' side.
        std::atomic<int64_t> readerSigned;  // performance counter of a reader's last sign; 0: no reader
        std::atomic<uint32_t> readerBusy;   // byte k: how many readers are reading texture k (ReaderCount)
    };

    enum ContextProtection : uint32_t {
        kProtectionUnknown = 0,
        kUnprotected = 1,  // the game's device context is not safe for two threads at once
        kProtected = 2,    // it is: the game turned D3D11's multithread protection on
    };

    enum State : uint32_t {
        kRunning = 1,  // the game's session runs
        kEnded = 2,    // it ended: let go of everything
    };

    struct Header {
        uint32_t magic;                 // kMagic
        uint32_t version;               // kVersion
        uint32_t size;                  // sizeof(Header)
        uint32_t processId;             // the game's (for the log only)
        std::atomic<uint32_t> session;  // the session the memory belongs to; each new one counts up, and its
                                        // frames count anew
        std::atomic<uint32_t> state;    // State
        uint32_t adapterLow;            // the game's graphics adapter (LUID), for the reader's device
        int32_t adapterHigh;
        int64_t counterFrequency;  // performance-counter ticks per second, as the layer read it
        // ContextProtection of the game's device context, which the layer copies on from the thread that
        // ends the frame
        uint32_t contextProtection;

        EyeCopies copies[kEyes];

        // 1 while the reader has its Debug setting on, else 0. The reader writes it before each update of
        // its eye's readerSigned. The layer writes its log only while a reader has Debug on
        // (openxr_layer_log.h). With two readers, it holds the value from the reader that wrote it last.
        std::atomic<uint32_t> readerDebug;

        // The layer's side, besides the frames.
        std::atomic<int64_t> layerSigned;    // performance counter of the layer's last sign
        std::atomic<int64_t> displayPeriod;  // ns, from xrWaitFrame; 0 unknown
        std::atomic<uint32_t> clockSeq;      // the clock reading's sequence count (odd while written)
        int64_t clockCounterBefore, clockCounterAfter;  // performance counter around...
        int64_t clockTime;  // ...the runtime's time for the moment between them (XrTime, ns)

        std::atomic<uint64_t> frames;  // records written: the newest is records[(frames - 1) % kRecords]
        Record records[kRecords];
    };

    static_assert(std::atomic<uint64_t>::is_always_lock_free, "the shared memory needs lock-free atomics");
    static_assert(std::atomic<int64_t>::is_always_lock_free, "the shared memory needs lock-free atomics");
    static_assert(std::atomic<uint32_t>::is_always_lock_free, "the shared memory needs lock-free atomics");

    // ---- The reader's side of the rules above, for every reader (VR Mirror, the layer's check). ----

    // Frame `frame`'s record, if it is still there whole (not yet written over by a frame kRecords later).
    inline bool ReadRecord(const Header& h, uint64_t frame, Record* out) {
        const Record& r = h.records[(frame - 1) % kRecords];
        const uint64_t before = r.seq.load(std::memory_order_acquire);
        if (before != 2 * frame) {
            return false;
        }
        out->frame = r.frame;
        out->displayTime = r.displayTime;
        out->endFrameCounter = r.endFrameCounter;
        for (int e = 0; e < kEyes; e++) {
            out->eye[e] = r.eye[e], out->fov[e] = r.fov[e], out->image[e] = r.image[e];
        }
        out->endThread = r.endThread;
        std::atomic_thread_fence(std::memory_order_acquire);
        return r.seq.load(std::memory_order_relaxed) == before && out->frame == frame;
    }

    // The latest clock reading: the runtime's time `time` (ns) at performance-counter moment `counter`.
    inline bool ReadClock(const Header& h, int64_t* counter, int64_t* time) {
        const uint32_t before = h.clockSeq.load(std::memory_order_acquire);
        if (before == 0 || (before & 1)) {
            return false;
        }
        const int64_t c0 = h.clockCounterBefore, c1 = h.clockCounterAfter, t = h.clockTime;
        std::atomic_thread_fence(std::memory_order_acquire);
        if (h.clockSeq.load(std::memory_order_relaxed) != before) {
            return false;
        }
        *counter = c0 + (c1 - c0) / 2;
        *time = t;
        return true;
    }

    // How many readers are reading texture k, from readerBusy.
    inline uint32_t ReaderCount(uint32_t busy, int k) {
        return (busy >> (8 * k)) & 0xFF;
    }

    // Before reading an eye's texture k for frame `frame`: counts this reader in, then checks the texture
    // still holds that frame's finished copy. False (and counted out again): it doesn't, skip the frame.
    inline bool ClaimTexture(EyeCopies& c, int k, uint64_t frame) {
        c.readerBusy.fetch_add(1u << (8 * k));
        if (c.frame[k].load() == frame) {
            return true;
        }
        c.readerBusy.fetch_sub(1u << (8 * k));
        return false;
    }

    // Once this reader's GPU has finished reading an eye's texture k.
    inline void ReleaseTexture(EyeCopies& c, int k) {
        c.readerBusy.fetch_sub(1u << (8 * k));
    }

}
