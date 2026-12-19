// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The steps that each source's empty state asks for (empty_state.h), by the source's frame source. Knows
// nothing about when they are shown, or how they are drawn.
#pragma once

#include <string>
#include <vector>

#include "vr_mirror/frame_sources/openxr/openxr_source.h"
#include "vr_mirror/frame_sources/pimax/pimax_source.h"

// What the empty state asks for when the source on frame source `Frames` can't read the headset
// (MirrorView's `headsetSteps`).
template <class Frames>
std::vector<std::wstring> HeadsetSteps();

// Pimax Mirror reads the headset through Pimax Play.
template <>
inline std::vector<std::wstring> HeadsetSteps<PimaxSource>() {
    return {L"Turn the headset on", L"Start Pimax Play"};
}

// OpenXR Mirror reads it through whichever VR software is the active OpenXR runtime. Meta's runs the
// headset test only while the headset is worn (findings\obs_plugin.md, "The empty state's facts").
template <>
inline std::vector<std::wstring> HeadsetSteps<OpenXrSource>() {
    return {L"Turn the headset on and start its VR software", L"Put the headset on"};
}

// What the empty state asks for to start the game, for the source on frame source `Frames`
// (MirrorView's `gameStep`).
template <class Frames>
std::wstring GameStep();

template <>
inline std::wstring GameStep<PimaxSource>() {
    return L"Start LMU in VR";
}

// The OpenXR layer works in every OpenXR game.
template <>
inline std::wstring GameStep<OpenXrSource>() {
    return L"Start a game in VR";
}
