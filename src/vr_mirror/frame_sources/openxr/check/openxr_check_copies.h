// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The check program's reader: what VR Mirror would see of the layer, checked against what the check
// program submitted. On a D3D11 device of its own (as a reader in another process has), it signs as a
// reader of both eyes, as two OBS sources showing the two eyes do, reads every frame record the layer
// publishes and every finished copy of each eye's image, and compares them with the frames passed to
// Submitted: the display time and poses exactly, and each image by the frame number and eye the check
// program cleared it to (CheckColour). It also compares the layer's clock reading with the runtime's own
// conversion.
//
// It waits on the GPU when it reads an image back: it is the check program, not the game.
// It doesn't know how the check program drives OpenXR.
#pragma once

#include <windows.h>
#include <d3d11.h>
#include <wrl/client.h>

#include <cstdint>
#include <vector>

#include "shared/unique_handle.h"
#include "vr_mirror/frame_sources/openxr/openxr_d3d11.h"
#include "vr_mirror/frame_sources/openxr/openxr_share.h"

// The linear colour the check program clears eye `eye` (0 left, 1 right) to in frame `index`: 4 bits in
// each of red, green and blue (16 levels, so the sRGB encoding of the swapchain can't blur them), for the
// index's low 11 bits and the eye.
void CheckColour(int index, int eye, float rgba[4]);

// What was read of one eye's images.
struct EyeResults {
    uint64_t framesSinceFirst = 0;  // the frames since the first with a copy, that one included
    int copied = 0;                 // of those, the frames with a copy
    int right = 0, wrong = 0;       // copies read back that show their frame and eye, or don't
    int missed = 0;                 // copies not read back
};

struct CopyResults {
    int records = 0, recordsWrong = 0, recordsLost = 0;
    bool imagesCompared = false;
    EyeResults eyes[openxr_share::kEyes];
    bool canCompareClock = false;  // the instance has the runtime's own conversion
    int clockReadings = 0;
    int64_t clockWorstNs = 0;  // from the runtime's own conversion
};

void PrintResults(const CopyResults& results);

class OpenXrCheckCopies {
public:
    // A device of its own on the headset's adapter. `images`: the eyes' swapchains hold R8G8B8A8 (sRGB or
    // not, `srgb`), so images can be read back and compared.
    bool Start(LUID adapter, bool images, bool srgb);
    // The runtime's own conversion, to compare the layer's clock reading with (nullptr: not compared).
    void SetClock(XrInstance instance, PFN_XrCounterToTime counterToTime) {
        instance_ = instance;
        counterToTime_ = counterToTime;
    }

    // A frame the check program submitted (in order): its index (the colour), display time and views.
    void Submitted(int index, XrTime displayTime, const XrPosef pose[2], const XrFovf fov[2]);
    // Signs, and reads what is new; call after every frame.
    void Poll();
    CopyResults Results() const;

private:
    struct Sent {
        int index;
        XrTime displayTime;
        XrPosef pose[2];
        XrFovf fov[2];
    };

    struct Waiting {
        uint64_t frame;
        int texture;
        int index;
    };

    // What it reads of one eye's copies, and their results.
    struct Eye {
        Microsoft::WRL::ComPtr<ID3D11Texture2D> textures[openxr_share::kTextures], staging;
        uint32_t generation = 0;
        std::vector<Waiting> waiting;

        int withImage = 0;
        int imagesRight = 0, imagesWrong = 0, imagesMissed = 0;
        uint64_t firstCopied = 0;  // the first frame with an image
    };

    void Open();
    void CheckClock();
    void OpenTextures(int eye);
    void ReadRecords();
    void ReadWaiting(int eye);
    void ReadImage(int eye, const Waiting& w);

    Microsoft::WRL::ComPtr<ID3D11Device> device_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context_;
    bool images_ = false, srgb_ = false;
    UniqueHandle mapping_;
    MappedView<openxr_share::Header> header_;
    XrInstance instance_ = XR_NULL_HANDLE;
    PFN_XrCounterToTime counterToTime_ = nullptr;
    std::vector<Sent> sent_;
    uint64_t nextFrame_ = 1;
    Eye eyes_[openxr_share::kEyes];

    int records_ = 0, recordsWrong_ = 0, recordsLost_ = 0;
    int clockReadings_ = 0;
    int64_t clockWorstNs_ = 0;
};
