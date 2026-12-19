// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "performance_recording.h"

#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>

#include <cstdio>

using Microsoft::WRL::ComPtr;

namespace {

    constexpr DWORD kVideo = static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM);

    // Whether `call` succeeded. If it didn't, `error` says so, with its result.
    bool HasSucceeded(HRESULT hr, const char* call, std::string* error) {
        if (SUCCEEDED(hr)) {
            return true;
        }

        char text[128];
        snprintf(text, sizeof(text), "%s failed (0x%08lx)", call, static_cast<unsigned long>(hr));
        *error = text;

        return false;
    }

    // Media Foundation for as long as an object of this lives.
    class MediaFoundation {
    public:
        MediaFoundation() = default;
        MediaFoundation(const MediaFoundation&) = delete;
        MediaFoundation& operator=(const MediaFoundation&) = delete;

        ~MediaFoundation() {
            if (started_) {
                (void)MFShutdown();  // nothing left to do if it fails: the recording is read
            }
        }

        bool Start(std::string* error) {
            started_ = HasSucceeded(MFStartup(MF_VERSION, MFSTARTUP_LITE), "MFStartup", error);
            return started_;
        }

    private:
        bool started_ = false;
    };

    // The bytes of a sample, locked for as long as an object of this lives.
    class LockedSample {
    public:
        LockedSample() = default;
        LockedSample(const LockedSample&) = delete;
        LockedSample& operator=(const LockedSample&) = delete;

        ~LockedSample() {
            if (pixels_) {
                (void)buffer_->Unlock();  // nothing left to do if it fails: the image is read
            }
        }

        bool Lock(IMFSample* sample, std::string* error) {
            HRESULT hr = sample->ConvertToContiguousBuffer(&buffer_);

            if (!HasSucceeded(hr, "ConvertToContiguousBuffer", error)) {
                return false;
            }

            hr = buffer_->Lock(&pixels_, nullptr, &size_);

            return HasSucceeded(hr, "IMFMediaBuffer::Lock", error);
        }

        const BYTE* Pixels() const { return pixels_; }
        DWORD Size() const { return size_; }

    private:
        ComPtr<IMFMediaBuffer> buffer_;
        BYTE* pixels_ = nullptr;
        DWORD size_ = 0;
    };

    bool
    OpenReader(const std::filesystem::path& recording, ComPtr<IMFSourceReader>* reader, std::string* error) {
        ComPtr<IMFAttributes> attributes;
        HRESULT hr = MFCreateAttributes(&attributes, 1);

        if (!HasSucceeded(hr, "MFCreateAttributes", error)) {
            return false;
        }

        hr = attributes->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);

        if (!HasSucceeded(hr, "IMFAttributes::SetUINT32", error)) {
            return false;
        }

        hr = MFCreateSourceReaderFromURL(
            recording.c_str(),
            attributes.Get(),
            reader->ReleaseAndGetAddressOf()
        );

        return HasSucceeded(hr, "MFCreateSourceReaderFromURL", error);
    }

    // Asks for the video as BGRX.
    bool SetOutput(IMFSourceReader* reader, std::string* error) {
        ComPtr<IMFMediaType> wanted;
        HRESULT hr = MFCreateMediaType(&wanted);

        if (!HasSucceeded(hr, "MFCreateMediaType", error)) {
            return false;
        }

        hr = wanted->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);

        if (!HasSucceeded(hr, "SetGUID(MF_MT_MAJOR_TYPE)", error)) {
            return false;
        }

        hr = wanted->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);

        if (!HasSucceeded(hr, "SetGUID(MF_MT_SUBTYPE)", error)) {
            return false;
        }

        hr = reader->SetCurrentMediaType(kVideo, nullptr, wanted.Get());

        return HasSucceeded(hr, "SetCurrentMediaType", error);
    }

    // Reads the size and the stride of the images that `reader` decodes.
    bool ReadFormat(IMFSourceReader* reader, RecordedImage* image, std::string* error) {
        ComPtr<IMFMediaType> type;
        HRESULT hr = reader->GetCurrentMediaType(kVideo, &type);

        if (!HasSucceeded(hr, "GetCurrentMediaType", error)) {
            return false;
        }

        UINT32 width = 0, height = 0;
        hr = MFGetAttributeSize(type.Get(), MF_MT_FRAME_SIZE, &width, &height);

        if (!HasSucceeded(hr, "MFGetAttributeSize", error)) {
            return false;
        }

        UINT32 stride = 0;  // a signed number in an unsigned field
        hr = type->GetUINT32(MF_MT_DEFAULT_STRIDE, &stride);

        if (!HasSucceeded(hr, "GetUINT32(MF_MT_DEFAULT_STRIDE)", error)) {
            return false;
        }

        if (static_cast<LONG>(stride) <= 0) {
            *error = "Windows decodes it from the bottom up";
            return false;
        }

        image->stride = static_cast<LONG>(stride);
        image->width = static_cast<int>(width);
        image->height = static_cast<int>(height);

        return true;
    }

}

bool ForEachImage(
    const std::filesystem::path& recording,
    const std::function<void(const RecordedImage&, double)>& see,
    std::string* error
) {
    MediaFoundation mediaFoundation;  // outlives the reader
    ComPtr<IMFSourceReader> reader;
    RecordedImage image;

    const bool opened = mediaFoundation.Start(error) && OpenReader(recording, &reader, error)
                        && SetOutput(reader.Get(), error) && ReadFormat(reader.Get(), &image, error);

    if (!opened) {
        return false;
    }

    while (true) {
        DWORD flags = 0;
        LONGLONG time = 0;  // 100 ns
        ComPtr<IMFSample> sample;
        const HRESULT hr = reader->ReadSample(kVideo, 0, nullptr, &flags, &time, &sample);

        if (!HasSucceeded(hr, "ReadSample", error)) {
            return false;
        }

        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) {
            return true;
        }

        if (!sample) {
            continue;  // a gap in the stream
        }

        LockedSample locked;

        if (!locked.Lock(sample.Get(), error)) {
            return false;
        }

        if (locked.Size() < static_cast<DWORD>(image.stride) * image.height) {
            *error = "Windows returned only a part of an image";
            return false;
        }

        image.pixels = locked.Pixels();
        see(image, static_cast<double>(time) * 1e-7);
    }
}
