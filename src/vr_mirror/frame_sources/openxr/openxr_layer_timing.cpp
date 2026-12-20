// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "openxr_layer_timing.h"

#include "openxr_session_device.h"

namespace {

    OpenXrFrameTiming g_timing;
    bool g_started = false;  // the game's thread that makes and destroys sessions

}

void TimingSetReaderCallback(OpenXrFrameTiming::ReaderCallback callback) {
    g_timing.SetReaderCallback(callback);
}

void TimingSessionCreated(const XrSessionCreateInfo& info) {
    ID3D11Device* const device = D3d11DeviceOf(info);
    g_started = device && g_timing.Start(device);
}

void TimingSessionDestroyed() {
    g_timing.Stop();
    g_started = false;
}

void TimingWaitCalled() {
    g_timing.WaitCalled();
}

void TimingWaitReturned(XrDuration period) {
    g_timing.WaitReturned(period);
}

void TimingFrameBegun() {
    g_timing.FrameBegun();
}

void TimingFrameEnding() {
    g_timing.FrameEnding();
}

void TimingFrameEnded(bool succeeded) {
    g_timing.FrameEnded(succeeded);
}

bool TimingTakeStats(OpenXrFrameTimingStats* stats) {
    if (!g_started) {
        return false;
    }

    *stats = g_timing.TakeStats();
    return true;
}
