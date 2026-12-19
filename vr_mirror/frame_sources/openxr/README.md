# OpenXR frame source

This frame source delivers the game's full-size left eye or right eye to VR Mirror, with the exact
head pose each frame was drawn with. It has two halves: an OpenXR API layer in the game, and the reader
in VR Mirror that opens what the layer shares.

**The unsigned layer is blocked by Easy Anti-Cheat,** which LMU runs. With the unsigned layer
installed, LMU started the usual way showed an "Untrusted system file" warning, and online play was
disabled. Signed with a code signing certificate Windows trusts, the
layer loaded in LMU with Easy Anti-Cheat, and online play stayed enabled. It also worked in online
sessions, and recordings made there were successful. `uninstall.bat` removes the layer.

## Terms

| Term | Meaning |
|---|---|
| frame source | The code that delivers game frames, head poses and timing to VR Mirror: the Pimax source (`vr_mirror\frame_sources\pimax\`), the OpenXR source (`vr_mirror\frame_sources\openxr\`) or the demo source (`vr_mirror\frame_sources\demo\`) |
| mirror app | `simoptix_vr_mirror.exe`, VR Mirror in a desktop window (`vr_mirror\mirror_app\`). The e2e tests run it |
| drawn pose | The head pose a game frame was drawn with. Stage 2 of the pipeline answers it for each frame, and the code is named after it |
| host | A program that runs VR Mirror's pipeline and shows its result: the OBS plugin or the mirror app |
| projection layer | A layer of an OpenXR frame, not an API layer, that holds the scene's image for each eye |
| quad layer | A layer of an OpenXR frame, not an API layer, that is a flat panel. Some games use it for their menus |
| frame trace | The CSV file that the Debug setting (or the mirror app's `SIMOPTIX_VR_MIRROR_TRACE`) writes, with one row per drawn frame: its poses and timing. With the Pimax source, Debug also writes a second file of head poses, predictions and arrivals. With the OpenXR source, the second file holds the frames the layer published and how the game handed their images over |

## The two halves

- **The layer** is an OpenXR API layer that the OpenXR loader puts into each OpenXR game when the game
  starts. It shares the game's full-size frames with VR Mirror, together with the exact pose each frame
  was drawn with and the moment it was drawn for. The Pimax source gets only a half-size copy.
- **The reader** (`OpenXrSource`) runs in VR Mirror, outside the game. It opens what the layer shares
  and hands the frames to the OBS plugin and the mirror app, like the Pimax source does.

## Easy Anti-Cheat

Unsigned, the layer works in LMU started without Easy Anti-Cheat, which means offline and with online
play disabled. There, the version that only watched the game loaded and worked. It saw the game's two
image buffers, one per eye, and every frame the game drew, and the game kept its frame rate.

In LMU started the usual way, Easy Anti-Cheat decides by the DLL's signature:
- Unsigned, the DLL is refused as an "untrusted system file".
- Signed with a certificate Windows doesn't trust, the DLL still isn't loaded.
- Signed with a code signing certificate Windows trusts, the layer loads and hands VR Mirror every
  frame the game draws, and online play stays enabled. It also works in online sessions, and
  recordings made there were successful.

The build (the `openxr_layer` target) makes the layer unsigned. A signed layer is the DLL in `bin\`
signed with your own certificate, with SHA-256 and a timestamp, and installed with `install.ps1`.

## What the layer does

- **It works in every game whose OpenXR session uses Direct3D 11.** The root README lists the tested
  games. Such a game can draw its scene with another graphics API, as long as it hands its images to
  OpenXR with Direct3D 11. OpenXR loads every registered layer into every OpenXR program (the games,
  Pimax Play's home, SteamVR tools), and the layer runs in each of them. In a program whose session uses
  another graphics API, the layer only passes the calls on. It shares no frames and times none, so no
  source can read it there. It writes a log there only if something fails.
- **It passes every call on unchanged, with one exception.** When a program makes its OpenXR instance,
  the layer also asks for the runtime's time conversion
  (`XR_KHR_win32_convert_performance_counter_time`), if the program didn't and the runtime offers it.
  VR Mirror needs it to put the moment each frame was drawn for on its own clock. Without it, the layer
  still loads but shares no frames with VR Mirror.
- **It hands each frame to VR Mirror** (the SimOptix: OpenXR Mirror source in OBS,
  `vr_mirror\obs_plugin\README.md`). After the frame has gone on to the headset, the layer provides:
  - A record of the frame in a small piece of shared memory. It holds the moment the game drew the
    frame for, and the pose and field of view of each eye. It also holds how the game handed over the
    image of each eye: which swapchain image, how many images the game held, how many it released while
    the frame was in xrEndFrame, and which threads released the image and ended the frame.
  - For each eye that VR Mirror reads, a copy of the eye's image. The copy goes into one of three
    textures for that eye, and VR Mirror can open them. The copy runs on the game's graphics card
    after the frame's own work, and the layer's log has the time it takes. The frame has already gone
    to the headset, so the headset gets it no later.

  The layer knows a copy is finished by a marker it checks at the next frame without waiting, and
  then publishes the frame to VR Mirror. If VR Mirror is still reading the texture that is next in
  turn, the layer skips that frame's copy, so the game is not held up.
- **It copies only the images of the 3D scene.** The API layer copies only the first projection layer of
  each frame, so OpenXR Mirror doesn't show what a game draws in a quad layer.
- **It copies only the eyes that VR Mirror reads.** Each eye has three textures of its own. Each
  texture has the size of the eye's image, at 4 bytes per pixel. The layer makes the textures when
  VR Mirror starts to read that eye. It releases them 10 s after VR Mirror's last read of that eye.
  When two sources show different eyes, the layer copies two images for each frame. When no source
  reads, the layer only writes each frame's record.
- **With two games at the same time, the sources read the one whose session started last.** Two games also
  run at the same time for a moment when one closes while the next one starts. The layer in the older game
  stops copying and timing, and writes nothing to the shared memory. OpenXR Mirror shows the older game
  again only after that game makes a new session.
- **It times the game's frames, only while the performance overlay reads them.** The SimOptix:
  Performance Overlay source in OBS (`overlays\README.md`) signs in a second piece of shared memory
  (`shared\performance\performance_share.h`). While it signs, the layer writes each frame's times
  there:
  - The CPU time runs from the moment xrWaitFrame returns to the game to the game's next call of
    xrWaitFrame.
  - The GPU time is the time between two timestamps the layer puts in the game's immediate context. One
    goes in when xrBeginFrame returns, the other before xrEndFrame goes on to the runtime. The layer
    reads them a few frames later, at the end of a frame, without waiting.
  - The layer also writes the display period that xrWaitFrame returned for the frame, and whether the
    game called xrWaitFrame for its next frame before it ended this one. The CPU time is then cut short.
  - The timestamps go in on the thread that ends the frames, where the copy goes. When the game begins
    its frames on another thread and its context isn't protected for several threads, the GPU time is
    unknown.
  - Some games only hand their images over with Direct3D 11, and draw them with another graphics API or
    on another device. The timestamps then time only the hand-over. So the layer counts the primitives
    that each frame draws in the game's immediate context, with a pipeline statistics query, and the GPU
    time is unknown until one frame draws at least 1000. Then the layer stops counting, and the GPU time
    stays known until the game makes a new OpenXR session.
  - With nobody reading, the layer only checks at the end of each frame whether the overlay signed.
- **It writes one log per program start,**
  `%LOCALAPPDATA%\simoptix\openxr_frame_source_<date>_<time>.log`, while a source that reads the layer
  has **Debug** on: an OpenXR Mirror source, which reads its frames, or a performance overlay, which
  reads its frame times. Until a source reads, the layer buffers its lines in memory. It writes them
  while at least one reading source has Debug on, and discards them while every reading source has
  Debug off. When the last source stops reading, the layer keeps writing or discarding as before, until
  a source reads again. If no source reads the layer while the program runs, the layer writes no log,
  unless something fails.
- **Failures are always written,** even with Debug off: a refused handshake, a session or swapchain
  the runtime didn't make, or shared memory the layer couldn't make.
- **Two programs that start in the same second have separate logs.** The time in a log's name is
  the moment at which Windows loaded the layer into the program. If a log with that time already exists
  then, a number follows the time (`openxr_frame_source_<date>_<time>-2.log`). If another program creates
  that log later, but before the layer creates its own, the layer's log gets the time at which the layer
  creates it, also with a number if necessary.
- **The newest 10 logs are kept.** When the layer creates a log, it deletes the oldest logs beyond 10,
  and writes in the new log how many it deleted. A log's time is when the program loaded the layer.
  When an earlier log already has that second, the new log has a number after the time, starting at 2
  (`openxr_frame_source_<date>_<time>-2.log`).
- **The log's first line says that Windows loaded the DLL into the program,** before any OpenXR step.
  VR Mirror's OBS log, with Debug on, also shows that the layer runs in the game.
- **After that line, the log holds:**
  - the layer's version, when OpenXR first calls it
    (`XR_APILAYER_SIMOPTIX_frame_source 0.2.0 loaded into Le Mans Ultimate.exe, ...`)
  - what the game's OpenXR loader offered in the first handshake, and why the layer refused it if it did
  - that the layer loaded, which runtime and headset the game uses, and whether it asked for the time
    conversion
  - the swapchains the game makes: the image buffers it draws into, with their size and format
  - the layout of the frames it hands the headset: which buffer, which part of it, and the field of
    view. This is logged once, and again only if it changes.
  - when VR Mirror starts and stops reading each eye, and when the textures of each eye are made and
    let go
  - every 10 seconds: the game's frame rate, how many frames of each eye were copied and why others
    were not, and the copy's time on the graphics card (median, 99th percentile, longest)
  - when the performance overlay starts and stops reading the frame times, and every 10 seconds while
    it reads, how many frames were timed and their average CPU and GPU times
  - whether the GPU times are known. While they are unknown, the log says so, and the 10 s lines also
    show the most primitives that one frame drew. When a frame makes them known, the log shows how many
    primitives it drew.
- **Its footprint in the game is small.** Each call goes on to the runtime first, unchanged. The layer
  then reads what the game passed and the runtime returned.
  - At the end of a frame it first notes which image the frame shows. OpenXR shows the image the game
    released last when it ends the frame, and a thread of the game may release the next one while the
    call is in the runtime.
  - Per frame, it does a few comparisons, writes the record, and copies the image of each eye
    that VR Mirror reads. While the performance overlay reads, it also reads the clock at three
    calls and puts in two GPU timestamps. Until the GPU time is known, it also puts in one pipeline
    statistics query.
  - It uses no locks, no waits on the graphics card, no flushes and no allocations per frame.
  - It makes the textures on a thread of its own. It makes them on the game's thread only if the
    game's graphics device can't be used from another one.
  - A log line is copied into memory, and a thread of the layer's own writes it to the file. The
    game's threads never wait for the disk. That thread sleeps until there is a line. A game thread
    waits at most 0.2 ms for the memory's lock, which is otherwise held for microseconds. If the lock
    is still held then, or the memory is full, the line is skipped and the log says how many were.
  - The layer starts its log thread when the program creates a Direct3D 11 session, or at a failure
    before that. From then on, the thread runs and the layer's DLL stays loaded until the program
    exits. In a program that has no such session and no failure, the OpenXR loader can unload the DLL.
- **It is one file.** The DLL has the C runtime built in and depends on nothing but Windows. It is the
  only file the install copies, besides its manifest.

## The reader

- **It reads one eye.** The host selects the eye. In OBS, the source's Headset Eye setting selects
  it. The mirror app always reads the left eye. The reader signs for that eye only, so the layer
  copies only that eye's image for this reader. When the Headset Eye setting changes, the OBS plugin
  stops the reader and starts it again with the new eye.
- **It waits for the layer.** With no game running, the reader looks for the layer's memory once a
  second. With the game running, it sleeps until the layer says a copy is finished, and it signs twice a
  second so the layer keeps copying.
- **Each frame's pose is the one it was drawn with,** exactly.
  - The pose is the head halfway between the two eyes the game drew (OpenXR's head), at the moment
    the game drew the frame for, put on the PC's performance counter with the layer's clock
    reading.
  - Between frames, the head's path is interpolated between their poses.
  - Each frame says the moment it was drawn for. Stage 1 shows the frame at the rhythm the frames
    arrive in, which is that moment when the frame is on time. The frame's drawn pose is that
    moment's pose (stage 2's reported methods).
- **It keeps each frame's image at its own size, or as large as the output needs.**
  - A host says how wide (`SetImageNeed`: 1:1 in the middle of its output, within 4.7 GB for all its
    stored images).
  - The reader copies the image as it is when that width is at least 83% of the image's own (1 / 1.2,
    `kFullSizeMaxShrink`) and the memory holds it. The host's view then resamples it once.
  - Otherwise it copies the image at that width, never above its own. It averages in linear light when
    the copy is smaller, and keeps the image sRGB-encoded once, as the game drew it.
  - While its graphics card reads one of the layer's textures, the reader holds the layer off it,
    and lets go as soon as the read is done.
- **It reads only the memory layout of its own build.** A layer from another build is logged as "the
  layer's memory has another layout: install the layer from this build", and the reader gets no
  frames from it.
- **Log lines** start with "OpenXR:". They report the layer found, the eye that the reader reads,
  and the clock read. They also report frames coming, going idle after 2 s without a frame, and the
  game's session ending. Every 10 s they report the frames read and the images that were gone before
  they were copied, and every 12 s the timing noise that stage 1 removed.
  - Once a session, they say whether the game's device context is protected for use from several
    threads. The layer copies on that context from the thread that ends the frame.
  - The first time it happens in a session, they say that the game releases its images on another
    thread than it ends its frames on, and that it released an image while a frame was in xrEndFrame.
- **Its trace** (the source's Debug setting in OBS) is `trace_<time>_openxr.csv`, beside the frame
  trace. It has a row for every frame the layer published: when the game ended it, the moment it was
  drawn for, and how the game handed over the image of the eye that the reader reads (as in the
  record above). A second row says when its copy was seen finished, and which game frame of the frame
  trace it became.

## Files

| File | What |
|---|---|
| `openxr_layer_entry.cpp` | What the OpenXR loader calls: joins the chain of layers and asks for the time conversion |
| `openxr_layer_calls.*` | The calls the layer looks at, what it logs from each, and what it hands on to the frame source |
| `openxr_layer_frames.*` | The game's swapchain images and the frame each end of frame shows, handed to the publisher |
| `openxr_publisher.*` | The frame records, the copies of each eye's image and the layer's own thread. It is plain D3D11 with no OpenXR calls. The e2e tests' fake game publishes with it too |
| `openxr_layer_timing.*` | The frame calls handed to the frame timing, for a D3D11 session |
| `openxr_frame_timing.*` | `OpenXrFrameTiming`: the game's CPU and GPU time per frame, written into `shared\performance\performance_share.h` while the performance overlay reads. It is plain D3D11 with no OpenXR calls. The e2e tests' fake game times its frames with it too |
| `openxr_scene_check.*` | `OpenXrSceneCheck`: decides from each frame's primitives whether the game draws its scene in the context that the layer times (plain logic, no OpenXR calls) |
| `openxr_share.h` | The memory the layer shares with VR Mirror: its layout, and the rules for reading it |
| `openxr_d3d11.h` | The few Windows-specific OpenXR declarations that the layer, its check program, the headset test and the test game (`game\`) use |
| `openxr_session_device.*` | The Direct3D 11 device that a program gives its session |
| `openxr_frame_layout.*` | The summary of each frame's layout and the log lines (plain logic, no OpenXR calls) |
| `openxr_layer_log.*` | The log file. `shared\local_files.*` names it and keeps the newest |
| `openxr_program_path.*` | The path of the program that the layer runs in, for the log |
| `XR_APILAYER_SIMOPTIX_frame_source.json` | The manifest: how OpenXR finds the DLL. The build writes it into `bin\` with `implementation_version` filled in: the version as one number, 1000 for 0.1.0 (major × 1000000 + minor × 1000 + patch), because the OpenXR loader reads one decimal number there |
| `frame_source.def` | The DLL's one exported function |
| `openxr_layer_version.rc` | The DLL's version resource, which Windows shows in its Properties, under Details |
| `CMakeLists.txt` | Builds the DLL, unsigned, and the check program into `bin\`, and lists the reader's `.cpp` files for the hosts |
| `install.bat`, `uninstall.bat` | Double-click to install or remove the layer. They ask for administrator rights and run the scripts below |
| `install.ps1`, `uninstall.ps1` | Install or remove the layer for every user (as administrator). `install.ps1` shows the installed DLL's signature |
| `installed_layer.ps1` | What `install.ps1` and `uninstall.ps1` share: where the installed layer is, and the checks for administrator rights and for a program that has the layer loaded |
| `openxr_source.*` | `OpenXrSource`: the reader, a frame source for the hosts (`vr_mirror\core\adapters\d3d\frame_source.h`) |
| `openxr_images.*` | `OpenXrImages`: the layer's textures opened on a host's device, and the copy of an eye image into the host's store at the size it needs |
| `openxr_headset_test.*` | The headset test: with no game in VR, the source is an OpenXR app for about a second, showing "Collecting headset info" on black. For the source's eye, it reads the image size, the field of view and the eye's turn. It also reads the refresh rate that a game gets. The runtime is loaded directly, without the OpenXR loader or any layer. Only the OBS plugin runs it, each time a source's properties window opens with no game in VR |
| `check\` | The check program, `bin\check\openxr_check.exe`, one GoogleTest test (label `openxr_check`). It runs the built layer as LMU will, before the layer goes into a game: with a D3D11 session, one image buffer per eye in LMU's format, and 450 frames, through a real OpenXR loader |

Each of the check program's frames also draws 10,000 triangles that cover no pixel, so that the layer
reports the GPU time. The check program reads the two eyes from the layer in the same way as two VR Mirror
sources, one for each eye. It reads the frame times as the performance overlay would, and then the layer's
log of the run.

Installed, the DLL and its manifest are in `C:\Program Files\simoptix\openxr_frame_source\`. They are
registered in `HKLM\SOFTWARE\Khronos\OpenXR\1\ApiLayers\Implicit` (value 0 = on, 1 = off).
