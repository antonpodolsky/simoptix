// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// RecordingNotes: a text file beside an OBS recording, `<recording>.simoptix.txt`, saying what each VR
// Mirror source with Debug on ran with: the plugin's version, and per such source its settings, the
// game's eye and its frame trace. Like the frame trace, it is debugging output: it is written only when
// a source has Debug on as the recording starts, and lists only those sources. A line is added whenever
// one of these changes while it records, with the video time. OBS's recording events come from its frontend
// API (obs-frontend-api.dll), looked up at run time as race auto-record does.
//
// Threads: its state is only accessed on OBS's UI thread, where OBS reports recordings. Note, SetDebug and
// Forget can be called from any thread: each queues the change to the UI thread with obs_queue_task and
// never blocks. They are called only when something changes, never per frame.
#pragma once

namespace RecordingNotes {

    // Called on module load and unload: registers, and removes, the callback for OBS's recording events.
    void Start();
    void Stop();

    // Records what `source` now runs with, under `what` ("settings", "eye", "frame trace"). `source` is the
    // MirrorView, used as a key, and `name` is its frame source's name as the file shows it. Any thread.
    void Note(const void* source, const char* name, const char* what, const char* text);
    // Records whether the source's Debug setting is on. Any thread.
    void SetDebug(const void* source, const char* name, bool on);
    // Removes the source, which is being destroyed. Any thread.
    void Forget(const void* source);

}
