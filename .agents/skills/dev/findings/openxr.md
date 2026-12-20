# Findings: the OpenXR layer

Terms: `reference\terms.md`. What the layer does: `src\vr_mirror\frame_sources\openxr\README.md`. How to
build, check and install it, and the Easy Anti-Cheat test plan: `reference\openxr.md`.

This file holds what each start of a game and of the check program showed, and what is known about the
image each frame shows. Each finding uses the file names of its build. In the first builds, the load log
was `openxr_layer_loads.log`, and the DLL was `XR_APILAYER_SIMOPTIX_frame_tap.dll` in
`Program Files\simoptix\openxr_layer\`.

## Another layer in the chain

- **Another API layer already loads into LMU in these tests.** OpenXR Toolkit is installed (registered
  in HKLM, switched on), and its log shows it active in LMU.
  - Its DLL's certificate has expired, and the signature has no timestamp. So Windows reports
    the signature as not valid.
  - Whether that game was online is not known.
- **The game's image buffers**, from that OpenXR Toolkit log: two, one per eye, 5084×4168 each, format
  29 (`R8G8B8A8_UNORM_SRGB`), drawn with Direct3D 11 on Pimax OpenXR 0.1.0.

## The stored image's size

- **A 4K recording from the OpenXR source looked soft at 1:1** (Look-ahead, zoom 1.25, Render Quality
  1.0, AV1 CQP 16). Its finest detail fell to about 1/40 of its coarse detail at the pixel limit,
  against 1/20 in a 1440p recording from the Pimax source and 1/10 in a 1440p recording from an Oculus
  mirror. Detail is measured as the radially averaged power spectrum times f², on 6 frames each.
- **The game's image is sharp.** Six eye images read from the layer's textures (5084×4168, as the game
  hands them to the headset) keep 0.38–0.44 of their coarse detail's power up to their pixel limit.
- **The cause was resampling twice.** The reader shrank each image to the width the canvas needs (4823
  px, 95%) with 2×2 bilinear taps per stored pixel, and the view then resampled it again
  (Catmull-Rom). Simulated on the six images, at 0.45 cycles per game pixel:

  | Path | Power kept (of the game image's 0.38) |
  |---|---|
  | Shrunk copy (2×2 taps), then the view | 0.014 |
  | Sharp copy (one Catmull-Rom tap), then the view | 0.046 |
  | Full size, the view alone | 0.199 |

  The encoder only deepens it. At the same CQP the 4K file got 0.082 bits per pixel, against 0.147
  (Pimax) and 0.187 (Oculus): the image was already soft when it reached the encoder.
- **Full size is kept up to a 1.2× shrink** (`kFullSizeMaxShrink`). For larger shrinks the copy's
  averaging is still needed, because the view's filter is made for about 1:1 and lets finer game
  detail through as false detail. Error over a natural spectrum (power 1/f², 1D, 8 sub-pixel offsets),
  as detail lost and false detail:

  | Shrink | Full size | Shrunk copy |
  |---|---|---|
  | 1.054 (4K at zoom 1.25) | 0.0014, 0.0004 | 0.0120, 0.0001 |
  | 1.2 | 0.0007, 0.0023 | 0.0114, 0.0003 |
  | 1.58 (1440p at zoom 1.25) | 0.0002, 0.0101 | 0.0121, 0.0013 |
  | 2.0 | 0.0001, 0.0268 | 0.0100, 0.0047 |

- **The memory cap went from 4 GB to 4.7 GB**, so that Look-ahead's 55 images (52 once the copy delay
  is fixed) fit at 5084×4168 (84.8 MB each, 4.66 GB). Under 4 GB they were capped at 4843 px wide.
- **Checked in a recording** with the same setup. The OBS log showed "frame ring: 5084x4168, 55 slots,
  4662 MB", then 52 slots, and the copy delay fell from 11.4 ms to 5.0 ms. The finest detail kept
  0.14–0.16 of the coarse detail at the pixel limit, against 0.017–0.033 in recordings with the shrunk
  copy: about 5× more, 2.6× at 0.35 cycles per pixel. The file took 0.094 bits per pixel at CQP 16,
  against 0.082.

## The check program

- **No headset.** The layer loaded through SteamVR's OpenXR loader (1.1.62), joined the
  chain and reached the Pimax runtime.
  - OpenXR Toolkit sat before it in the chain and added four extensions to the instance.
  - Switched on for one program, the layer counts as "explicit". In the game both layers are
    "implicit", and their order there may differ.
  - Under another program name, a build that started only in LMU passed everything through and
    wrote nothing.
  - Sessions and frames couldn't be checked: the runtime reported no headset (error −35).
- **With the headset.** The check passed with the layer in the chain: a D3D11 session on
  the Pimax Dream Air, two 5084×4168 buffers in format 29, 1,100 frames, and a clean shutdown.
  - The layer logged the frame layout once, and "900 frames in 10.0 s, 89.97 per second", with nothing
    skipped.
  - OpenXR Toolkit added a third buffer of its own, 2048×2048.
- **The copy** (Pimax OpenXR 0.1.0, Dream Air, 1,100 frames). Copying the left eye
  after `xrEndFrame` has gone on to the runtime works on Pimax's runtime.
  - Every record held what was submitted.
  - The reader appeared, and the textures were made 0.3 s after the session began, in 0.5 ms. From
    then all 1,073 frames were copied. All 1,072 read back by a second device showed their own frame's
    image. The last one's marker was never checked.
  - The layer's clock reading equals the runtime's own conversion to the nanosecond.
  - 89.97 frames per second, as without the copy.
  - The check's instance asked only for D3D11, so the layer added the time conversion itself. OpenXR
    Toolkit, before it in the chain, adds it too.
  - The copy took 0.046 ms on the GPU (p50, p99 0.047, max 0.59). That is far less than 85 MB should
    take, because the check clears each image to one colour, which the card stores compressed. The
    copy's time in the game is still to be measured.
  - The shared textures were made as `R8G8B8A8_TYPELESS` (format 27).

## LMU started through Steam, with Easy Anti-Cheat

- **The first start with the unsigned layer installed.** The game started normally.
  Easy Anti-Cheat's log says only "successfully loaded in-game", with no mention of any DLL. OpenXR
  Toolkit loaded into LMU (its log).
  - The layer wrote no log. So either the DLL was never loaded, or the handshake failed before the log
    started, because that version logged nothing then.
  - The load note and the handshake log were added, to tell the two apart at the next start.
- **The second start, minutes later, with the load note.** No line from LMU in the load log, so Windows never
  loaded the DLL into the game. OpenXR Toolkit loaded again.
  - The same installed copy, found through the registry as the game finds it (`--installed`), loads
    and runs in the check program with three OpenXR loaders: 1.0.6 (OpenXR Toolkit's), 1.0.25
    (Pimax's) and 1.1.62 (SteamVR's).
  - So the manifest and the registration are fine, and Easy Anti-Cheat is the likely reason. It keeps
    the unsigned DLL out, and lets OpenXR Toolkit's signed one in (its certificate expired).
  - The game itself runs normally either way.
- **Easy Anti-Cheat refuses the unsigned DLL and shows its path.** Windows' system log (event 26)
  holds an Easy Anti-Cheat popup "Untrusted system file
  (…\Program Files\simoptix\openxr_layer\XR_APILAYER_SIMOPTIX_frame_tap.dll)" at three of the starts
  through Steam, the second start's among them.
  - Each time, Easy Anti-Cheat's driver unloaded a second later.
  - In the game that ran right after the third popup, online play was disabled, and the layer wasn't
    loaded either. Why not is not known.
  - So the next step was a signed DLL.
- **Then, signed with a self-signed test certificate.** The certificate was in the personal store
  only, and not trusted by Windows ("terminated in a root certificate which is not trusted").
  - LMU started normally through Steam with Easy Anti-Cheat. The game ran and OpenXR Toolkit loaded,
    but **the DLL was still not loaded** (no line in the load log).
  - Unlike with the unsigned DLL, there was no "Untrusted system file" popup, also not when the game
    closed and the driver unloaded.
  - So a signature alone, without a certificate Windows trusts, does not get the layer into the game.
  - Whether a trusted certificate does was tested next (next finding).
- **Signed with Certum's open-source code signing certificate.** Windows trusts it.
  - The key is RSA 3072 and stays in Certum's cloud (SimplySign). The DLL was signed with SHA-256 and
    a Certum timestamp. Windows reports the signature as valid, with the chain up to Certum Trusted
    Network CA.
  - It was installed with `install.ps1` directly, because `install.bat` builds first and would
    install an unsigned DLL.
  - LMU started twice through Steam with Easy Anti-Cheat. Its launcher logged "Easy Anti-Cheat
    successfully loaded in-game", and Windows logged no "Untrusted system file" popup.
  - **The layer loaded and worked in the game both times.** VR Mirror's OBS log showed "the layer
    runs in the game", the layer's textures at 5084×4168, and 899–901 frames per 10 s with their
    image.
  - Online play stayed enabled.
  - The layer wrote no log in either start: neither `openxr_frame_source.log` nor
    `openxr_frame_source_loads.log` in `%LOCALAPPDATA%\simoptix\` changed. Why not is not known.
    Later builds wrote their log with Easy Anti-Cheat (next section).
  - **The signed layer also worked in online sessions** (step 2 of the test in
    `reference\openxr.md`), and recordings made there were successful.

## Later signed builds in LMU with Easy Anti-Cheat

Two starts on a Pimax Dream Air at 90 Hz, 5084×4168 per eye, with Easy Anti-Cheat's driver loaded, and an
OpenXR Mirror source with Debug on.

- **The layer wrote its log both times,** unlike in the two starts of the first signed build.
- **In LMU's own OpenXR mode** (`399aeed`, the app name `LeMansUltimate`), in the menus: after the first
  10 s, 90 fps and each frame copied. The median copy time on the GPU in each 10 s was 0.046 to 0.047 ms.
- **In OpenVR mode, through OpenComposite** (`d4488a8`), the layer also worked ("LMU through
  OpenComposite", below).

## The image a frame shows

- **The half-drawn frame in a 4K recording** (issue 12) is one game frame, after a 64 ms
  stall, with the sun strip, the driver's arms and the wheel rim missing. Whether LMU drew it so or the
  layer copied it unfinished is not known. Read in the code:
  - The two frames "0.005 ms apart" after the stall are two copies VR Mirror saw finished at once. VR
    Mirror counts a frame as arrived when it sees its copy finished, and the layer checks its copies
    only when the game ends its next frame. They say nothing about how the game ended those frames.
  - The copy goes on the game's device context after everything the game drew before releasing the
    image. So a released image is copied whole, unless the game holds all three of its images at once.
  - The copy goes on the game's immediate context, on the thread that ends the frame. D3D11's immediate
    context is not safe for two threads at once unless it is protected. Whether LMU ends its frames on
    another thread than it draws on, and whether its context is protected, is not known.
- **Fixed: the layer looked up the image after xrEndFrame came back.** OpenXR shows the image the game
  released last when it called xrEndFrame. A game thread that released the next image during the call
  made the layer copy the next frame's image with this frame's pose: a whole image, not a half-drawn
  one. The layer now notes the image before it passes the call on.
  - Measured in e2e `openxr_stall` (a render thread, the runtime holding xrEndFrame until vsync, a
    64 ms stall every 3 s): with the old order 0.73–0.75° rms image/pose mismatch on screen, 2.8–4.5°
    in the worst frame. With the fix 0.053° rms, at most 0.153°, as `openxr_stabilization` (0.05°).
- **To tell the game from the layer at the next flicker** (#17), each frame's record now says
  which swapchain image it showed, how many images the game held, how many it released while the
  frame was in xrEndFrame, and the threads that released the image and ended the frame. The OpenXR
  source writes them to `trace_<time>_openxr.csv` with Debug on, and logs once a session whether the
  game's device context is protected, and when the release and the frame end first come on different
  threads or overlap. The layer's own log can't carry this: it stayed empty in the signed layer's two
  starts in LMU (above), and in two earlier game starts where VR Mirror's log shows the layer running.
  Neither of the layer's log files changed after the check program's last start before those.
  - In e2e `openxr_stall` the log shows the render thread and the protected context, and an image
    released during xrEndFrame. In `openxr_stabilization` (one thread): the context unprotected and
    nothing else.
  - What to read at a flicker: the half-drawn frame's `game_image` against its neighbours', and whether
    `end_thread` and `release_thread` differ while the context is unprotected. A copy that races the
    game's drawing would need both.
  - Also catch the flicker with Pimax Mirror and OpenXR Mirror in one scene. Pimax Mirror shows what
    Pimax's compositor got from the game.

## LMU started without Easy Anti-Cheat

- **Steam's launch options for LMU** (Steam's app info) are plain, `+VR` and `+XR`. All go through
  `start_protected_game.exe`, which starts Easy Anti-Cheat. None starts the game without it.
- **Starting LMU without Easy Anti-Cheat:** run `Le Mans Ultimate.exe +XR` from the game folder. This
  is how the LMU quad-view mod does its offline mode, in its `mod/launch.ps1`.
  - Started that way from PowerShell, with Steam open, the game ran without Easy Anti-Cheat,
    and **the layer loaded and worked in the real game**.
  - It saw two 5084×4168 buffers in format 29 (usage 0x11: the game copies its image in), one
    projection layer and no depth.
  - The field of view per eye was 52.6° outward, 47.6° inward, and 44.6° up and down.
- **With Steam closed,** the game instead starts Steam and asks it to launch it
  (`steam://run/2399420//+XR`). That shows Steam's launch-option window and goes through Easy
  Anti-Cheat. Once that also happened from a desktop shortcut with Steam open. Why is not known.
- **The 13 fps seen in these tests came from Pimax, not from the game or the layer.** Pimax's server
  logged `standby mode enter.` a minute before the start from PowerShell, with no game running. From
  then on it held its compositor at 12.857 frames per second for every app (78 of 90 refreshes
  missed, GPU 1–8% busy), until Pimax Play was restarted. The layer's 12.86 per second in that start
  was that rate.
- **Again, with Pimax running normally.** Steam started first and logged in. Then
  `Le Mans Ultimate.exe +XR` started from the game folder, as the quad-view mod's launcher does. Easy
  Anti-Cheat's service stayed stopped, and there was no popup.
  - The layer loaded and counted 900, 899 and 901 frames in the 10 s periods after loading, 89.9–90.0
    per second.
  - Pimax's log for the same game says 89.97–90.07 per second, with nothing missed or stale.
  - Measured in the game's menu, not on track.

## LMU on a Meta Quest 3

One recording, on Meta Horizon Link over USB 3, with the Oculus Debug Tool's Pixels Per Display Pixel
Override at 1.5, OpenXR Mirror on Look-ahead and a 4K canvas at 90 fps. The layer was the signed build
`e9776fe`.
- **The layer loaded, joined the chain and worked** on Meta's runtime ("Oculus 1.210.0"). The loader
  offered OpenXR 1.0.0 to 1.1023.4095, and LMU made its instance for 1.0.34. The layer added the time
  conversion extension, which LMU didn't ask for.
- **The game's buffers:** two, one per eye, 4080×4448 in format 29 (usage 0x11), one projection layer and
  no depth. That is 1.5× the 2720 width the runtime recommends at the default setting (the headset
  test's reading). The height is 4448, against 4464 for 1.5× of 2976.
- **The field of view per eye** was 54° outward, 40° inward, 44° up and 55° down.
- **The copy** took 0.039–0.046 ms on the GPU at the median in each 10 s, at most 0.058 ms, with every
  frame copied after the first 10 s. The three shared textures took 218 MB.
- **The game's rate** was 90.0 frames per second once it settled, in step with VR Mirror's 10 s stats.
  Before that, LMU ran at 41–89 per second for about a minute.

## RaceRoom Racing Experience on a Pimax Dream Air

At Render Quality 1.0, 90 Hz, on Pimax OpenXR 0.1.0. The layer was the signed build of `399aeed` in the
first two starts and of `d4488a8` in the third.

- **The layer loaded and worked.** The game made its instance for OpenXR 1.0.61, with a Direct3D 11
  session. The layer added the time conversion extension, which the game didn't ask for.
- **The game's buffers:** one per eye, 5084×4168 in format 91 (usage 0x31), and two of 3440×1440 in the
  same format. Each frame has one projection layer and one quad layer, which shows a 3440×1440 buffer. The
  frames have no depth images. The field of view is the same as LMU's.
- **The menus are missing in OpenXR Mirror,** because the game shows them in the quad layer. The car and
  the track are in the projection layer, and OpenXR Mirror shows them.
- **The copies** (third start, 132 periods of 10 s, right eye): 116,883 of 116,886 frames were copied. Two
  were skipped because VR Mirror was still reading the texture. The third skipped frame was in the first
  period, and the log states no cause for it. The median copy time on the GPU in each period was 0.045 to
  0.66 ms. The median of these values was 0.45 ms.
- **The game draws its scene outside the immediate context** of the Direct3D 11 device that it gave to
  OpenXR. In the third start, no frame in the 132 periods drew a primitive in that context, in the menus
  or on track. So GPU HR was unknown for the whole session.
  - The process has both Direct3D 9 and Direct3D 11 loaded. Whether the scene is drawn with Direct3D 9 was
    not measured.
  - Before the layer counted primitives (`399aeed`), the GPU time read 0.58 ms on track, which the overlay
    shows as 94 % headroom. Windows showed that the game used 64 % of the GPU's 3D engine, at 76 fps. That
    is about 8.4 ms per frame.

## Timing the game's frames

- **The method.** The CPU time runs from xrWaitFrame's return to the next xrWaitFrame call. The GPU time
  runs between two GPU timestamps, at xrBeginFrame and at xrEndFrame, read back a few frames later.
  Both are averaged over 1 s. Headroom is 100 × (budget − time) / budget, cut to a whole percent. The
  CPU headroom is unknown when the game calls xrWaitFrame inside a frame (pipelining). The target counts
  as missed when the frame rate is more than 2 below it, so the colour doesn't flicker, and the CPU then
  counts as holding the game back unless the GPU takes at least 0.5 ms longer.
- **The budget** is the display period that xrWaitFrame returns to the game, so there is no setting.
- **The fake OpenXR game** (`fake_openxr.exe`, 90 Hz, 1024×1024 image, no render thread), read once a
  second as the performance overlay reads:
  - 90 fps of a 90.00 target, CPU 1.53 ms (86 % headroom), GPU 0.005–0.011 ms (99 %).
  - The fake held the frame outside xrWaitFrame at first, so its CPU time read 11.1 ms, the whole
    frame (0 % headroom). It now waits inside xrWaitFrame until it draws, as a runtime holds a game.
  - The first second after the reader appeared read 82 fps, because the layer had timed only part of
    it. A second the layer didn't time in full now reads as unknown.
- **The GPU time counts as the game's after one frame draws at least 1000 primitives.** The layer counts
  the primitives in the game's immediate context until one frame reaches the limit
  (`openxr_scene_check.h`). Measured with the signed build `d4488a8` on a Pimax Dream Air at 90 Hz:
  - RaceRoom drew 0 primitives in that context ("RaceRoom Racing Experience on a Pimax Dream Air", above).
  - LMU, started through OpenComposite, drew 84 in the first frame counted and 7303 in a frame 0.4 s later,
    before it was on track.
  - The limit is above RaceRoom's 0 and below the 7303 primitives of LMU's frame. A game that hands its
    images over with a few triangles would also stay below it, but none was measured. LMU's primitives
    on track were not counted, because the layer had stopped counting.
- **In LMU on track,** started through OpenComposite (signed build `d4488a8`, Pimax Dream Air at 90 Hz,
  5084×4168 per eye, with OpenXR Mirror and the performance overlay reading): 90 fps for 4.5 minutes,
  CPU 3.6 to 5.0 ms and GPU 5.7 to 7.4 ms, averaged over each 10 s.
  - Compared with Windows' figures, over the first 50 s: the layer's GPU time was 6.5 to 7.4 ms, which is
    59 to 67 % of each frame's 11.1 ms. Windows showed 48 to 54 % of the GPU's 3D engine for LMU.
  - The time between the two timestamps also includes the GPU's work for other programs during that time.
    In a sample from the same minute, the other programs used about 13 % of the 3D engine.
- **Not checked:** the frame times in the check program with a headset. Without a headset, the check
  program stopped at `xrGetSystem` (−35), so it ran no frames.

## LMU through OpenComposite

LMU can also start in its OpenVR mode, with OpenComposite, which passes the game's OpenVR calls to OpenXR.

- **The layer worked with Easy Anti-Cheat** (signed build `d4488a8`, Pimax Dream Air, Pimax OpenXR
  0.1.0), and copied each frame after OpenXR Mirror connected. The instance's app name was
  `OpenComposite_Le Mans Ultimate`. The instance had two sessions, the second 7 s after the first, and
  OpenXR Mirror and the performance overlay read the second.
- **One `xrEndFrame` call failed** at the start of the second session, with −25
  (`XR_ERROR_SWAPCHAIN_RECT_INVALID`). The only swapchain then was 1080×1080. 2.5 s later, the
  game made the two swapchains of 5084×4168. The frames after the failed call succeeded. The layer passes
  each frame on unchanged. Whether the call also fails without the layer was not checked.

## The installed DLL in use

- **While a program has a DLL loaded, Windows refuses to open the DLL for writing without sharing.** A
  copy of the layer's DLL, built from the pull request "feat(openxr): run the layer in every OpenXR
  game", was loaded with `LoadLibraryW` by another process. While it was loaded, `CreateFileW` with
  `GENERIC_WRITE` and no sharing failed with error 32 (`ERROR_SHARING_VIOLATION`), and .NET's
  `File.Open` with `ReadWrite` and `FileShare.None` failed too. Before the load and after that process
  exited, both opened the file. Setup, `install.ps1` and `uninstall.ps1` run as administrator and use
  this check to find out whether a program has the installed layer loaded.
- **Without administrator rights, the check can't tell whether the DLL is loaded.** On the installed
  DLL in `C:\Program Files\simoptix\openxr_frame_source\`, the same `CreateFileW` failed with error 5
  (`ERROR_ACCESS_DENIED`) whether the DLL was loaded or not. An open with only `FILE_READ_ATTRIBUTES`
  and no sharing succeeded while another process had the DLL loaded. So the e2e tests, which run
  without administrator rights, instead check whether the layer's shared memory exists.
