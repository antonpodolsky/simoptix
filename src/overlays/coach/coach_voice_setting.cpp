// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "coach_voice_setting.h"

#include <cstring>
#include <filesystem>
#include <iterator>
#include <memory>
#include <system_error>

#include "coach_voice.h"
#include "shared/guarded.h"
#include "shared/log.h"

namespace {

    constexpr const char* kVoiceKey = "voice";
    constexpr const char* kVoiceOff = "off";

    struct OfferedVoice {
        const char* name;  // the speech program's (src\overlays\speech\kokoro_voices.h)
        const char* label;
    };

    constexpr OfferedVoice kOfferedVoices[] = {
        {"af_heart", "Heart (American, female)"},
        {"af_bella", "Bella (American, female)"},
        {"am_michael", "Michael (American, male)"},
        {"am_fenrir", "Fenrir (American, male)"},
        {"bf_emma", "Emma (British, female)"},
        {"bm_george", "George (British, male)"},
        {"bm_fable", "Fable (British, male)"},
    };

    constexpr int kNoVoice = -1;

    // The voice that one set of properties shows (its param). UI thread.
    struct ShownVoice {
        bool known = false;
        int voice = kNoVoice;
    };

    // The selected voice's place in kOfferedVoices. kNoVoice for Off, and for a value that isn't in the list.
    int VoiceOf(obs_data_t* settings) {
        const char* const name = obs_data_get_string(settings, kVoiceKey);

        for (int i = 0; i < static_cast<int>(std::size(kOfferedVoices)); i++) {
            if (strcmp(name, kOfferedVoices[i].name) == 0) {
                return i;
            }
        }

        return kNoVoice;
    }

}

CoachVoiceSetting::CoachVoiceSetting(obs_source_t* source, const std::atomic<bool>* logGate)
    : source_(source),
      selected_(kNoVoice),
      speech_(logGate) {
    FindProgram();
}

void CoachVoiceSetting::SetDefault(obs_data_t* settings) {
    obs_data_set_default_string(settings, kVoiceKey, kVoiceOff);
}

void CoachVoiceSetting::AddList(obs_properties_t* properties, CoachVoiceSetting* setting) {
    obs_property_t* const list = obs_properties_add_list(
        properties,
        kVoiceKey,
        "Voice",
        OBS_COMBO_TYPE_LIST,
        OBS_COMBO_FORMAT_STRING
    );

    obs_property_list_add_string(list, "Off", kVoiceOff);

    for (const OfferedVoice& offered : kOfferedVoices) {
        obs_property_list_add_string(list, offered.label, offered.name);
    }

    obs_property_set_long_description(
        list,
        "Speaks after each corner. You hear a sample when you select a voice. The first use of a voice "
        "downloads the voice model (366 MB)."
    );

    if (!setting) {
        return;
    }

    // OBS keeps the param as a void* until it destroys the properties, and passes it back then.
    obs_properties_set_param(properties, std::make_unique<ShownVoice>().release(), [](void* shown) {
        const std::unique_ptr<ShownVoice> owned(static_cast<ShownVoice*>(shown));
    });

    obs_property_set_modified_callback2(list, OnListChanged, setting);
}

void CoachVoiceSetting::Read(obs_data_t* settings) {
    const int selected = selected_.exchange(kNoVoice);
    const int voice = VoiceOf(settings);
    on_ = voice != kNoVoice;

    if (voice == kNoVoice) {
        speech_.Stop();
        return;
    }

    if (program_.empty()) {
        if (!programErrorLogged_) {
            programErrorLogged_ = true;
            CoreLogError("Coach Overlay: speech failed: %s", programError_.c_str());
        }

        return;
    }

    char sample[kVoiceLineSize] = "";

    if (selected == voice) {
        SampleVoiceLine(sample, sizeof(sample));
        CoreLog("Coach Overlay: voice sample: %s", sample);
    }

    speech_.Start(program_, kOfferedVoices[voice].name, sample);
}

// UI thread: notes that the user has selected another voice in the properties, so that Read speaks the
// sample. OBS calls this when the list changes. It also calls it when it makes the properties, also after an
// Undo while their window is open: that first call only says which voice they show. When OBS loads a scene,
// and after Cancel, it calls only the source's create or update.
bool CoachVoiceSetting::OnListChanged(
    void* data,
    obs_properties_t* properties,
    obs_property_t*,
    obs_data_t* settings
) {
    return Guarded("voice list", [&]() -> bool {
        CoachVoiceSetting* const setting = static_cast<CoachVoiceSetting*>(data);
        ShownVoice* const shown = static_cast<ShownVoice*>(obs_properties_get_param(properties));
        const int voice = VoiceOf(settings);
        const bool selected = shown->known && voice != shown->voice;
        shown->known = true;
        shown->voice = voice;

        if (selected) {
            setting->selected_ = voice;

            // OBS asked for an update before it called this, and the graphics thread can have run it already.
            obs_source_update(setting->source_, nullptr);
        }

        return false;  // the properties stay as they are
    });
}

// Looks in the plugin's data folder.
void CoachVoiceSetting::FindProgram() {
    const std::unique_ptr<char, decltype(&bfree)> found(
        obs_module_file("speech/simoptix_speech.exe"),
        &bfree
    );

    if (!found) {
        programError_ = "no speech\\simoptix_speech.exe in the plugin's data folder";
        return;
    }

    // OBS's paths are UTF-8, and relative in a portable OBS.
    std::error_code ec;
    program_ = std::filesystem::absolute(std::filesystem::u8path(found.get()), ec).wstring();

    if (ec) {
        program_.clear();
        programError_ = "no full path of speech\\simoptix_speech.exe: " + ec.message();
    }
}
