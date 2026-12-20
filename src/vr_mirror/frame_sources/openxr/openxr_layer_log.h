// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The layer's log: %LOCALAPPDATA%\simoptix\openxr_frame_source_<date>_<time>.log, one per program that
// loads the layer. LocalFiles (src\shared\local_files.h) makes its path, and keeps the newest logs. The time
// in its name is the one when the DLL was loaded. If a log of that second exists by then, a number follows
// the time (-2). If another program makes a log with the same name after that and before this log is made,
// the time is the one when this log is made, also with a number if that name is taken. Like all of SimOptix's
// logs, it is written only while Debug is on. Here that is the Debug setting of the sources that read the
// layer: VR Mirror's OpenXR source, which reads the frames, and the performance overlay, which reads the
// frame times.
//
// Until a reader connects, the lines are buffered in memory. While at least one connected reader has Debug
// on, the buffered lines and every new line are written to the file. While every connected reader has Debug
// off, they are discarded. When the last reader disconnects, the log keeps the mode it had until a reader
// connects again. If no reader ever connects, nothing is written. Failures (CoreLogError) are always written.
// The file is created when the first line is written, and the oldest logs are deleted at that point.
//
// The first line says that Windows loaded the DLL into the program, before any OpenXR call. After
// StartLayerLog, CoreLog and CoreLogError (src\shared\log.h) add the other lines, with the time of day to the
// millisecond, from any thread. The program's threads never wait for the disk. A line is copied into a
// buffer, and the writer thread writes it to disk. A program thread waits at most 0.2 ms for the buffer's
// lock. If the lock is still held then, or the buffer is full, the line is skipped and counted. The writer
// thread starts with the program's first D3D11 session (StartLogWriter), or at a failure before it. From then
// it keeps the layer's DLL loaded until the program exits, so it can't run after the DLL is unloaded. Until
// then, nothing of the log holds the DLL. This file doesn't know what the layer logs or why.
#pragma once

// Buffers the log's first line: the date, the process id and the program's path. The log's file name gets
// the same time. Safe to call from DllMain: it calls only Windows functions, and starts no thread and loads
// no DLL.
void NoteDllLoaded();

// Routes CoreLog and CoreLogError to the log's buffer. The writer thread starts later.
void StartLayerLog();

// Starts the writer thread, once for the program. Nothing without StartLayerLog. Call it as the program makes
// a session that sources can read, so that the thread that ends the frames doesn't have to start it when a
// source connects. If it can't start, CoreLog and CoreLogError discard every line from then on.
void StartLogWriter();

// Identifies the two readers of the layer, whose state SetLogReader keeps separately.
enum LayerLogReader : int {
    kFramesReader,  // VR Mirror's OpenXR source (OpenXrPublisher::ReaderCallback)
    kTimingReader,  // the performance overlay (OpenXrFrameTiming::ReaderCallback)
};

// Records whether `reader` is connected and has Debug on, which decides whether the layer writes or discards
// its lines, the buffered ones included. Safe to call from any thread, and never blocks.
void SetLogReader(LayerLogReader reader, bool connected, bool debug);
