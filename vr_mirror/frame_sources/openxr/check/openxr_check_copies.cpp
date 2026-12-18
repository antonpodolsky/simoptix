// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "openxr_check_copies.h"

#include <dxgi.h>
#include <gtest/gtest.h>

#include <cmath>
#include <cstdio>
#include <cstring>

using Microsoft::WRL::ComPtr;
using openxr_share::EyeName;
using openxr_share::kEyes;

namespace {

    int64_t Counter() {
        LARGE_INTEGER c;
        QueryPerformanceCounter(&c);
        return c.QuadPart;
    }

    float Linear(uint8_t byte, bool srgb) {
        const float c = byte / 255.0f;
        if (!srgb) {
            return c;
        }
        return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
    }

    bool SamePose(const XrPosef& a, const openxr_share::Pose& b) {
        return a.orientation.x == b.qx && a.orientation.y == b.qy && a.orientation.z == b.qz
               && a.orientation.w == b.qw && a.position.x == b.px && a.position.y == b.py
               && a.position.z == b.pz;
    }

    bool SameFov(const XrFovf& a, const openxr_share::Fov& b) {
        return a.angleLeft == b.left && a.angleRight == b.right && a.angleUp == b.up && a.angleDown == b.down;
    }

    // The 12 bits CheckColour encodes for frame `index` of eye `eye`.
    int ColourCode(int index, int eye) {
        return (index & 0x7FF) | (eye << 11);
    }

}

void CheckColour(int index, int eye, float rgba[4]) {
    const int code = ColourCode(index, eye);
    rgba[0] = float(code & 15) / 15;
    rgba[1] = float((code >> 4) & 15) / 15;
    rgba[2] = float((code >> 8) & 15) / 15;
    rgba[3] = 1;
}

bool OpenXrCheckCopies::Start(LUID adapter, bool images, bool srgb) {
    images_ = images;
    srgb_ = srgb;

    ComPtr<IDXGIFactory1> factory;
    ComPtr<IDXGIAdapter1> a, found;

    if (SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) {
        for (UINT i = 0; factory->EnumAdapters1(i, &a) != DXGI_ERROR_NOT_FOUND; i++) {
            DXGI_ADAPTER_DESC1 d;
            a->GetDesc1(&d);
            if (memcmp(&d.AdapterLuid, &adapter, sizeof(LUID)) == 0) {
                found = a;
                break;
            }
        }
    }

    return SUCCEEDED(D3D11CreateDevice(
        found.Get(),
        found ? D3D_DRIVER_TYPE_UNKNOWN : D3D_DRIVER_TYPE_HARDWARE,
        nullptr,
        0,
        nullptr,
        0,
        D3D11_SDK_VERSION,
        &device_,
        nullptr,
        &context_
    ));
}

void OpenXrCheckCopies::Submitted(int index, XrTime displayTime, const XrPosef pose[2], const XrFovf fov[2]) {
    sent_.push_back({index, displayTime, {pose[0], pose[1]}, {fov[0], fov[1]}});
}

void OpenXrCheckCopies::Open() {
    mapping_.Reset(OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, openxr_share::kMappingName));
    if (!mapping_) {
        return;
    }
    header_.Reset(
        static_cast<openxr_share::Header*>(MapViewOfFile(mapping_.Get(), FILE_MAP_ALL_ACCESS, 0, 0, 0))
    );

    if (header_
        && (header_->magic != openxr_share::kMagic || header_->version != openxr_share::kVersion
            || header_->size != sizeof(openxr_share::Header))) {
        printf("  the layer's shared memory has another layout (version %u)\n", header_->version);
        header_.Reset();
    }

    if (!header_) {
        mapping_.Reset();
        return;
    }

    printf("  reading the layer's frames (session %u)\n", header_->session.load());
}

void OpenXrCheckCopies::Poll() {
    if (!header_) {
        Open();
    }
    if (!header_ || !device_) {
        return;
    }

    // Reads as VR Mirror with Debug on, so that the layer writes the log whose path the check prints at the
    // end.
    header_->readerDebug.store(1);
    const int64_t now = Counter();

    for (openxr_share::EyeCopies& c : header_->copies) {
        c.readerSigned.store(now);
    }

    CheckClock();
    ReadRecords();

    for (int e = 0; e < kEyes; e++) {
        OpenTextures(e);
        ReadWaiting(e);
    }
}

void OpenXrCheckCopies::CheckClock() {
    openxr_share::Header& h = *header_;
    int64_t counter = 0, time = 0;
    if (openxr_share::ReadClock(h, &counter, &time) && counterToTime_) {
        LARGE_INTEGER c;
        c.QuadPart = counter;
        XrTime own = 0;
        if (XR_SUCCEEDED(counterToTime_(instance_, &c, &own))) {
            clockReadings_++;
            clockWorstNs_ = (std::max)(clockWorstNs_, std::llabs(own - time));
        }
    }
}

void OpenXrCheckCopies::OpenTextures(int eye) {
    const openxr_share::EyeCopies& c = header_->copies[eye];
    Eye& s = eyes_[eye];
    const uint32_t generation = c.generation.load();

    if (generation == s.generation) {
        return;
    }

    s.generation = generation;
    for (auto& t : s.textures) {
        t.Reset();
    }
    s.staging.Reset();

    if (!generation) {
        return;
    }

    for (int k = 0; k < openxr_share::kTextures; k++) {
        device_->OpenSharedResource(reinterpret_cast<HANDLE>(c.handle[k]), IID_PPV_ARGS(&s.textures[k]));
    }

    D3D11_TEXTURE2D_DESC sd = {};
    sd.Width = sd.Height = 1;
    sd.MipLevels = sd.ArraySize = 1;
    sd.Format = DXGI_FORMAT(c.format);
    sd.SampleDesc.Count = 1;
    sd.Usage = D3D11_USAGE_STAGING;
    sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    device_->CreateTexture2D(&sd, nullptr, &s.staging);
    printf(
        "  the layer's textures of the %s eye: %ux%u, format %u%s\n",
        EyeName(eye),
        c.width,
        c.height,
        c.format,
        s.textures[0] && s.staging ? "" : " (not opened here)"
    );
}

void OpenXrCheckCopies::ReadRecords() {
    openxr_share::Header& h = *header_;
    const uint64_t frames = h.frames.load();
    if (frames >= nextFrame_ + openxr_share::kRecords) {
        recordsLost_ += int(frames - openxr_share::kRecords + 1 - nextFrame_);
        nextFrame_ = frames - openxr_share::kRecords + 1;
    }

    for (; nextFrame_ <= frames; nextFrame_++) {
        openxr_share::Record r;
        if (!openxr_share::ReadRecord(h, nextFrame_, &r)) {
            recordsLost_++;
            continue;
        }

        records_++;
        const Sent* s = nullptr;
        for (auto it = sent_.rbegin(); it != sent_.rend() && !s; ++it) {
            if (it->displayTime == r.displayTime) {
                s = &*it;
            }
        }

        if (!s || !SamePose(s->pose[0], r.eye[0]) || !SamePose(s->pose[1], r.eye[1])
            || !SameFov(s->fov[0], r.fov[0]) || !SameFov(s->fov[1], r.fov[1])) {
            if (recordsWrong_++ < 5) {
                printf(
                    "  frame %llu: its record doesn't match what was submitted\n",
                    static_cast<unsigned long long>(r.frame)
                );
            }

            continue;
        }

        for (int e = 0; e < kEyes; e++) {
            const int texture = r.image[e].texture;

            if (texture < 0 || texture >= openxr_share::kTextures) {
                continue;
            }

            Eye& eye = eyes_[e];
            eye.withImage++;
            if (!eye.firstCopied) {
                eye.firstCopied = r.frame;
            }
            eye.waiting.push_back({r.frame, texture, s->index});
        }
    }
}

void OpenXrCheckCopies::ReadWaiting(int eye) {
    const openxr_share::EyeCopies& c = header_->copies[eye];
    std::vector<Waiting>& waiting = eyes_[eye].waiting;

    for (size_t i = 0; i < waiting.size();) {
        const Waiting w = waiting[i];
        const uint64_t held = c.frame[w.texture].load();
        if (held == w.frame) {
            ReadImage(eye, w);
        } else if (held < w.frame && waiting.size() < 8) {
            i++;  // its copy isn't finished yet
            continue;
        } else {
            eyes_[eye].imagesMissed++;  // written over before it was read
        }

        waiting.erase(waiting.begin() + i);
    }
}

void OpenXrCheckCopies::ReadImage(int eye, const Waiting& w) {
    openxr_share::EyeCopies& c = header_->copies[eye];
    Eye& s = eyes_[eye];

    if (!images_ || !s.textures[w.texture] || !s.staging
        || !openxr_share::ClaimTexture(c, w.texture, w.frame)) {
        s.imagesMissed++;
        return;
    }

    D3D11_BOX box = {
        c.width / 2,
        c.height / 2,
        0,
        c.width / 2 + 1,
        c.height / 2 + 1,
        1,
    };

    context_->CopySubresourceRegion(s.staging.Get(), 0, 0, 0, 0, s.textures[w.texture].Get(), 0, &box);
    D3D11_MAPPED_SUBRESOURCE m;

    // waits: the check, not the game
    const HRESULT hr = context_->Map(s.staging.Get(), 0, D3D11_MAP_READ, 0, &m);
    openxr_share::ReleaseTexture(c, w.texture);
    if (FAILED(hr)) {
        s.imagesMissed++;
        return;
    }

    const uint8_t* p = static_cast<const uint8_t*>(m.pData);
    int levels[3];
    for (int i = 0; i < 3; i++) {
        levels[i] = int(std::lround(Linear(p[i], srgb_) * 15));
    }
    context_->Unmap(s.staging.Get(), 0);
    const int shown = levels[0] | levels[1] << 4 | levels[2] << 8;
    const int expected = ColourCode(w.index, eye);

    if (shown == expected) {
        s.imagesRight++;
    } else if (s.imagesWrong++ < 5) {
        printf(
            "  frame %llu: the %s eye's copy shows frame %d of the %s eye, not frame %d\n",
            static_cast<unsigned long long>(w.frame),
            EyeName(eye),
            shown & 0x7FF,
            EyeName(shown >> 11),
            w.index & 0x7FF
        );
    }
}

// One eye's images: printed, and checked.
void OpenXrCheckCopies::ReportEye(int eye) const {
    const Eye& s = eyes_[eye];
    const uint64_t since = s.firstCopied ? nextFrame_ - s.firstCopied : 0;
    printf(
        "images of the %s eye: %d copied of %llu frames since the first copy; read back %d right, %d wrong, "
        "%d missed\n",
        EyeName(eye),
        s.withImage,
        static_cast<unsigned long long>(since),
        s.imagesRight,
        s.imagesWrong,
        s.imagesMissed
    );

    if (!images_) {
        return;
    }

    EXPECT_EQ(s.imagesWrong, 0) << "images of the " << EyeName(eye)
                                << " eye that don't show their frame and eye";
    EXPECT_GT(s.imagesRight, 0) << "no image of the " << EyeName(eye) << " eye shows its frame and eye";

    if (since > 0) {
        EXPECT_GE(s.withImage, 0.9 * double(since)) << "too few frames of the " << EyeName(eye)
                                                    << " eye copied, of " << since << " since the first copy";
    }
}

void OpenXrCheckCopies::Report() const {
    printf(
        "frame records: %d read, %d not matching what was submitted, %d lost\n",
        records_,
        recordsWrong_,
        recordsLost_
    );

    EXPECT_GT(records_, 0) << "no frame record was read";
    EXPECT_EQ(recordsWrong_, 0) << "frame records that don't match what was submitted";
    EXPECT_EQ(recordsLost_, 0) << "frame records were lost";

    for (int e = 0; e < kEyes; e++) {
        ReportEye(e);
    }

    if (!images_) {
        printf("  (the swapchains aren't R8G8B8A8: images not compared)\n");
    }

    if (!counterToTime_) {
        ADD_FAILURE() << "the instance has no " << kXrTimeConversionExtension
                      << " (the layer should have added it)";
        return;
    }

    printf(
        "clock: %d readings, worst %lld ns from the runtime's own conversion\n",
        clockReadings_,
        static_cast<long long>(clockWorstNs_)
    );

    EXPECT_GT(clockReadings_, 0) << "the layer's clock was not read";
    EXPECT_LE(clockWorstNs_, int64_t{100000})
        << "the worst clock reading is too far from the runtime's own conversion (ns)";
}
