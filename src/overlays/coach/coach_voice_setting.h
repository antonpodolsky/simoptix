// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// CoachVoiceSetting: the Coach Overlay's Voice setting, which is Off or one of the speech program's voices.
// It has the list in the properties, and runs the speech program (speech_client.h) while a voice is
// selected. When the user selects a voice, that voice speaks the sample line (coach_voice.h).
//
// OBS's side of the voice: it knows nothing of the telemetry, or of when the overlay speaks a line.
#pragma once

#include <obs-module.h>

#include <atomic>
#include <string>

#include "speech_client.h"

class CoachVoiceSetting {
public:
    // `source`: the overlay, whose setting this is. Its threads use `logGate` as their log gate flag
    // (src\shared\log.h).
    CoachVoiceSetting(obs_source_t* source, const std::atomic<bool>* logGate);
    CoachVoiceSetting(const CoachVoiceSetting&) = delete;
    CoachVoiceSetting& operator=(const CoachVoiceSetting&) = delete;

    static void SetDefault(obs_data_t* settings);
    // UI thread: adds the list to the properties of the overlay with this setting. `setting`: null for
    // properties without a source.
    static void AddList(obs_properties_t* properties, CoachVoiceSetting* setting);

    // Reads the setting, and starts or stops the speech program with it. Speaks the sample if the user has
    // just selected the voice. Called when OBS makes or updates the overlay, on one thread at a time.
    void Read(obs_data_t* settings);

    // Whether a voice is selected. Any thread.
    bool IsOn() const { return on_; }
    // Speaks `line`. It never waits: false if the speech program didn't take the line (SpeechClient::Say).
    bool Say(const char* line) { return speech_.Say(line); }
    // Ends the speech program. The destructor waits for its end.
    void Stop() { speech_.Stop(); }

private:
    static bool
    OnListChanged(void* data, obs_properties_t* properties, obs_property_t*, obs_data_t* settings);

    void FindProgram();

    obs_source_t* const source_;
    // Set by the constructor: the speech program's path, or "" and why there is none.
    std::wstring program_;
    std::string programError_;
    bool programErrorLogged_ = false;  // used by Read only
    std::atomic<bool> on_{false};
    // The place in the list of the voice that the user has just selected, or kNoVoice. Set by the UI thread,
    // and taken by Read.
    std::atomic<int> selected_;
    SpeechClient speech_;
};
