# End-to-end tests

These tests run the **real, unmodified mirror app** (`simoptix_vr_mirror.exe`, `src\vr_mirror\mirror_app\`,
which uses the same core and frame sources as the OBS plugin). They run it against a simulated Pimax
headset and game, or against a simulated game with the OpenXR layer in it. They record its window the
way OBS does and check what a viewer would see. The tests use no headset, LMU or OBS, and they test the
core and the mirror app, not the OBS plugins.

Two tests are separate. Each runs the real OBS plugins in a private copy of OBS (`src\shared\e2e\`):
- `local_files_e2e.exe` also runs the real OpenXR layer in a fake game. It checks the files that they
  write under `%LOCALAPPDATA%\simoptix` ("The local files test", below).
- `auto_sync_e2e.exe` runs a fake game that plays a real recording of LMU's menus. It checks how VR Mirror
  puts the game's sound in step with its view by itself (below).

The Overlays plugin's tests are in `src\overlays\e2e\` (`src\overlays\e2e\README.md`).

Each test is a GoogleTest test. CTest runs them, and selects them by their program's label: `e2e`,
`local_files`, `auto_sync` and `pipeline_output`. `.agents\skills\dev\reference\e2e.md` describes how
to run and write them.

## Terms

| Term | Meaning |
|---|---|
| slot check | A way to find the drawn pose: it judges from thumbnails which display slot a frame was really drawn for |
| cockpit correction | A refinement of the drawn pose. It measures how the fixed cockpit moved between two frames and corrects the pose by what the head poses don't explain |
| mirror app | `simoptix_vr_mirror.exe`, VR Mirror in a desktop window (`src\vr_mirror\mirror_app\`). The e2e tests run it |
| replay | A real session played back through the fake runtime: its head poses, the runtime's predictions, and every game frame at its real arrival time and with the slot it was really drawn for |
| thumbnail | A 64×32 colour image of the middle of an eye image. The slot check compares them |
| look-ahead | The method behind the Look-ahead smoothing. The view runs half a second behind the game, and the smoothing plans a calm path from the head's movement in that time |
| lag | How many display slots earlier than its arrival slot the game drew a frame. 0 is on time. A lag appears while the game is behind |
| PVR | Pimax's own name for its client interface: the client library `libPVRClient64.dll` that Pimax Play installs, and the table of functions it hands out. The project's code that wraps it is named after it |
| display slot | One of the regular moments at which the headset shows a new image, one per refresh (90 per second at 90 Hz). The game draws each frame for one slot, with the head pose the runtime predicted for that slot |
| client mirror | A feature of the Pimax runtime. It shares a half-size copy of the left eye image the game draws, and a signal for each new frame, with other programs |
| zone | The part of the track around one corner: from halfway between the previous corner and this corner, to halfway between this corner and the next corner |
| zone pass | One pass of the car through a zone, from the zone's start to its end |
| best pass | The fastest zone pass through a zone. A pass with 2 or more wheels off the road at any point does not count |
| corner reference | The zones of one car on one track, and the best pass through each zone. The telemetry reader keeps them in one file for each car and track |
| patch | A small square (32×32 texels) cut from an eye image. The cockpit correction measures how patches move, and the e2e runner reads them from the captured window |
| slot lead | The runtime's next display slot minus the moment a frame arrived. It shifts when the game queues frames |
| observer | The debugging code beside the pipeline. It numbers the stamp and writes the frame trace |
| full telemetry | Every field that the game publishes for the player's car, written to a CSV file with one row each time the game publishes new data for the car, while a VR Mirror source is shown with Debug on |
| frame trace | The CSV file that the Debug setting (or the mirror app's `SIMOPTIX_VR_MIRROR_TRACE`) writes, with one row per drawn frame: its poses and timing. With the Pimax source, Debug also writes a second file of head poses, predictions and arrivals. With the OpenXR source, the second file holds the frames the layer published and how the game handed their images over |
| output delay | How far VR Mirror's view runs behind the game: about 0.5 s with Look-ahead, none with Instant, and 0 while the source is hidden. The G-meter, the Coach Overlay, race auto-record and OBS's audio follow it |
| fake runtime | The stand-in for Pimax's client library (`src\vr_mirror\e2e\fake_pvr\`) that the e2e tests use in place of a headset and a game |
| drawn pose | The head pose a game frame was drawn with. Stage 2 of the pipeline answers it for each frame, and the code is named after it |
| edge stop | The smoothing's last resort. It holds the view at 95% of its image room when the smoothing's own planning wasn't enough |
| game behind | The game's GPU has fallen behind and queues up to two frames. Each arrives one or two display slots after the slot it was drawn for |
| timing gate | The part of the slot check that lets a slot be judged only while the frames' timing shows a queue |
| pipeline replay | `pipeline_replay.exe`. It runs the pipeline's stages offline, without the mirror app, the fake runtime or the GPU |
| host | A program that runs VR Mirror's pipeline and shows its result: the OBS plugin or the mirror app |
| golden file | The file `pipeline_replay --golden` writes: every output of the pipeline over a fixed set of inputs, to compare byte for byte |
| auto sync | How a VR Mirror source puts the game's sound in step with its view by itself. It times the ticks of LMU's menus against the items that light up under the pointer |
| user sync offset | The Sync Offset that the user set for an audio source in OBS, without the shift that VR Mirror adds to it |
| OpenXR test | A test that runs a fake OpenXR game, the OpenXR check program, or OBS with an OpenXR Mirror source. The OpenXR test lock, a Windows mutex, lets only one run on the PC at a time |
| data folder | The folder that `SIMOPTIX_DATA` is set to, outside the repo, where analyses of recordings are kept |

## The tests

Nine synthetic tests check what synthetic motion tests best:
- the smoothing, and a view without smoothing (`smoothing_strength=0`)
- dropped frames
- a still head
- black borders (also at zoom 1.2)
- the cockpit correction on a game that falls behind, and the slot check alone on the same game for
  comparison
- what the mirror app does while no game runs

Eight more tests run on the OpenXR layer's frames (below). Every other edge case is a **replay of real
footage** (five of them). A replay holds the real head poses and frame timing of a session, and the
game's real thumbnails as the slot check saw them. `.agents\skills\dev\reference\e2e_results.md`
("Proven to fail") lists the tests that have been shown to fail when what they check is broken.

**Every test runs at both smoothings.** Each scenario is one GoogleTest test, whose name states what the
viewer must see ("Scenarios"). It has two runs: `<scenario>` at Instant and `<scenario>_lookahead` at
Look-ahead. Each run is graded on its own limits. Then the test sets Look-ahead beside Instant and
fails what the look-ahead made worse ("Smoothing compared with Instant"). The test's JUnit XML holds
each measure of both runs.

**Two replays have limits above their target:**
- `replay_queued_late_frames` at every smoothing (target 4%)
- `replay_false_retiming_featureless_cockpit` at Instant (target 1%)

The 64×32 thumbnails that the slot check judges by can't tell the lags apart there. Each limit sits just
above its worst measured run, so a regression still fails. The dust replay's worst frame is still
0.69–0.74° at Instant (about 16 px in a 1080p recording) and 0.38° with Look-ahead.

## How it works

1. **Fake PVR runtime** (`fake_pvr\`). A stand-in `libPVRClient64.dll` is copied next to a private copy
   of the mirror app (`out\<scenario>\simoptix_vr_mirror_e2e.exe`). Windows loads DLLs from the exe's
   folder first, so the real app uses the fake without any code changes. The fake mimics what was
   measured on a Pimax headset (a Dream Air) with LMU:
   - a 90 Hz display, with the predicted display slot two vsyncs ahead
   - LMU's left eye as the client mirror holds it: 2508×2084, in LMU's field of view on the Dream Air
     through the Pimax runtime (44.5° out and in, 50.1° up, 49.6° down), with each eye turned 2° out.
     It is sRGB-encoded twice, like the real client mirror.
   - the frame handoff: a legacy shared D3D texture plus a manual-reset event, with frames arriving
     about one frame after they start (±0.5 ms noise)
   - head poses from a motion spec, with constant-velocity prediction for future times
2. **Fake game.** Each frame is drawn with the head pose predicted for its display slot, taken when the
   slot is announced.
   - The runtime predicts each slot once, from that moment. The mirror app asks a fraction of a
     millisecond later and gets the same pose.
   - Instead of a scene, every pixel's colour encodes the world direction it shows
     (`0.5 + 0.5 * direction`), so the image looks like a shifting colour gradient.
   - The code is stored in 8-bit sRGB (about 0.7° of direction per step), with up to ±1 step of
     per-pixel noise (dither). Without the dither, the runner's 32×32 patch averages spanned only 3–4
     steps and were off by up to about 0.2° for some view directions.
3. **Capture like OBS.** The runner records the window with Windows Graphics Capture, the API behind
   OBS's Window Capture "Windows 10 (1903 and up)". It reads eleven 32×32 patches of the window:
   - the centre and a quarter width left and right (where the view points and how level it is)
   - the middle of each edge and each corner, starting a pixel inside the edge

   An edge or corner patch shows a black border when 3 or more pixels of its outermost line hold no
   direction code. The outermost line is the column or row next to the window's edge, or both at a
   corner. A border of about 1.6 px is caught at 320×180.
4. **Mirror app trace.** The mirror app writes a line per presented frame to the file set in
   `SIMOPTIX_VR_MIRROR_TRACE`. It holds times, the head pose it corrected with, the view it meant to
   show, the slot the frame arrived for, and the slot lead. The pipeline's observer writes it
   (`src\vr_mirror\core\pipeline\observer\README.md`).
   - The runner reads its columns by name. The pose the frame was warped from is `img` (`raw` in older
     builds). The runner skips the `#stats,` lines.
   - The mirror app draws once per game frame, so a line is a game frame. The runner matches each
     captured image to the frame it shows.
5. **The OpenXR layer's frames** (`fake_openxr\`, scenarios `openxr_*`). With `frame_source=openxr`, the
   mirror app reads the frames the way it reads the layer in the game. The runner starts
   `fake_openxr.exe` beside it. This fake game makes a game's OpenXR calls into the layer's own frame
   code (`src\vr_mirror\frame_sources\openxr\openxr_layer_frames.*` and `openxr_publisher.*`). It has a
   swapchain of three images. For each frame it acquires an image, draws into it, releases it and ends
   the frame. The layer picks the image each frame shows, and hands it over as in the game: the shared
   memory, the frame records, the three textures, the copy and its "done" marker, the clock reading.
   - It draws the left eye at 5084×4168, in LMU's field of view on the Dream Air through Pimax's OpenXR
     runtime (52.6° out, 47.6° in, 44.6° up and down), with each eye turned 1° out. It draws the shared
     image, sRGB-encoded once as a game draws it.
   - Its XrTime is 123.456789 s ahead of the performance counter, so the mirror app must use the clock
     reading.
   - Its timing is fake_pvr's, and `drop_rate`, `queue_lag` and `game_start_s` work the same. When it is
     behind, a frame still reports the slot it was drawn for.
   - With `render_thread=1`, one thread draws each frame and releases its image as soon as the frame
     begins. Another thread ends the frames, and the fake runtime holds each xrEndFrame until the
     frame's vsync. So the next frame's image is released while the frame before is still in
     xrEndFrame. Both threads use the one device context, protected for that as a game must protect it.
   - With the render thread, `stall_every_s` and `stall_ms` make a frame that much slower to draw that
     often. It ends late for the slot it was drawn for, and the frames due meanwhile never come. The
     next frame follows it at once.
   - Its log has fake_pvr's format. The runner matches its frames with the mirror app's by the slot
     they were drawn for (the trace's `drawn_slot`), because the mirror app sees them a frame or two
     after the game ended them.
6. **Replays of real sessions** (`src\vr_mirror\e2e\replay\<issue>.csv`). The fake plays back a real
   session taken from the OBS plugin's frame trace:
   - the head poses
   - the runtime's own pose predictions and display slots
   - every game frame at its real arrival time

   Each frame is drawn with the prediction for the slot the game really rendered it for. The slot was
   found by matching the recording to the trace frame by frame.
7. **Real images in replays** (`src\vr_mirror\e2e\replay\<issue>.thumbs.png`). The slot check looks only at
   64×32 thumbnails of each frame. Each replay has the real ones, rebuilt from the session's
   recording with `src\vr_mirror\recording_analysis\export_thumbs.py`.
   - There is one tile per game frame, with the plugin's warp undone using the trace's poses and sampled
     like the mirror app does.
   - The fake draws that frame's tile as flat blocks exactly where the mirror app makes its thumbnail
     (the middle of the eye image). So the real slot check sees the real image.
   - The recording covers about 80% of that area. It shows the crop at zoom 1.3, not the bottom rows.
     The rest is a smooth extension of the covered colours.
   - Since the middle of the image shows thumbnails, replays are judged by poses, which are exact there,
     and not by reading the view on screen.

## What is checked

Bold means graded in at least one scenario.

| Group | Measure | Meaning |
|---|---|---|
| frames | **mirror app frames/s**, **game frames the mirror app missed** | The mirror app shows every game frame |
| | mirror app frames repeating one, skipping one | The share of the mirror app's frames that show the game frame before again, and that move past a game frame without showing it. Both are 0 except for the missed frames, because the mirror app draws once per game frame (info) |
| | arrival to present, its spread | How long after its arrival each game frame is shown (median), and the spread of that (1st to 99th percentile). With Look-ahead it is the output delay, which the OBS plugin's audio sync adds to the sound, so it should hold steady (info) |
| | captured frames/s, 60 fps OBS repeats | What window capture delivers (info) |
| | **decodable captures** | The share of the captured frames whose direction code can be read. Limit 95%: with fewer, the measures on the screen would be of too few frames |
| smoothing | **smoothed view jitter**, **jitter ratio smoothed/head** | Jitter is what's left after fitting a smooth curve (local quadratic, ±50 ms). Deliberate turns count as zero, and tremor, vibration and shake (above about 5 Hz) count fully. There is an absolute limit where the head itself barely jitters |
| | **stalls mid-turn** | The view slows to a near stop, then catches up the same way. Slowing to turn around with the head doesn't count |
| | **recorded view jitter** | The view's jitter as a 60 fps recording shows it, from the mirror app's trace (exact, no colour decoding). At each tick it takes the newest frame presented. A frame held over because the game dropped one, or presented late, counts as it looks. So does the judder of showing 90 fps at 60, which is most of it while the head moves. It is averaged over six tick phases, because where the ticks fall is chance, and alone it moved one run with drops by 15% |
| | max lag behind head | How far the view trails during fast turns (info) |
| | **max view from its image** | The largest angle between the view and the image that it shows. At strength 0 the view looks where its image does, so `no_smoothing` grades it (limit 0.001°) |
| before the game started (`game_starts_late`) | **runtime calls/s while no game ran**, **first game frames missed** | The calls the mirror app made into the fake runtime from 2.5 s after switching the mirror on until the game's first frame, which is the load on Pimax's compositor while idle. And the game's first frames the mirror app didn't show |
| poses | **frames from the wrong pose**, pose error (rms), worst frame's pose | For every game frame, the head pose the mirror app warped it from against the pose it was really rendered with. This is exact, because the fake predicts each slot once. The measures of this group are for the replays, the synthetic scenarios whose game falls behind, and all `openxr_` scenarios |
| | **visible pose jumps**, largest jump | Graded in `queued_cockpit` and `openxr_game_behind`. The share of game frames whose pose error changed by more than 0.1° from the frame before (1.8 px of a 1080p recording at zoom 1.3), and the largest change. A steady error moves the whole image with the head and isn't seen. A change shows as the image jumping for a frame, which is what the shake study of real recordings counted (info) |
| | **pose drift**, slow pose error | The pose error's mean over the run, in degrees. A drawn pose that corrects poses from the image (the cockpit correction) follows the image from frame to frame and the head poses in the long run, so its error averages out unless it drifts. Slow pose error is the largest 1 s mean of the pose error (info) |
| on screen (synthetic) | **view width**, off its zoom | The angle between the two patches a quarter of the window either side of the centre, which is the view's width (median), against the width the zoom asks for. The zoom shows 1/zoom of the image's half-angle on each side of the image's middle. The runner works that out from the image's edges (`runner\fake_log.h`), apart from the mirror app's own maths. Limit 0.2°, and the capture reads about 0.08° narrow |
| | **image/pose mismatch** | On screen against intended, where the view's middle looks at the middle of the image (rms, with a loose 1.5° limit against gross breakage). Each capture is paired with the closest of the last five frames' views. On the look-ahead's smooth path this hides part of the image-pose error (0.06° with the dropped one-second look-ahead against Instant's 0.55°, with the same pose error). A capture is never paired with a frame twice, so held-over frames don't show here, and recorded view jitter covers them |
| | view jitter (on screen), jitter ratio view/head | What a viewer finally sees (info) |
| | **max horizon tilt**, **looking up or down** | The view's worst tilt, and its worst tilt on the frames that look more than 15° up or down. The screen looks along the head turned by the eye's cant and towards the image's middle, and such a camera tilts as the head pitches unless it is levelled itself. Graded in `head_still` and `no_smoothing`, and while pitched in `black_borders` and `openxr_black_borders` (limit 0.5°) |
| | **frames with black borders** | An edge or corner of the window shows no game image. The count must be 0. It is not measured in replays: their real image covers nearly all of the window (u 0.2–0.8, v 0.25–0.85 of the eye, against about u 0.17–0.83, v 0.28–0.72 shown), and its dark pixels hold no direction code (the corners read 85–100% "black" on a good image) |
| | **edge limit acted**, zoom | How often the smoothing's last resort stopped the view at the edge of the shown image (graded in `black_borders_low_zoom`), and whether the zoom kept its setting (info) |
| | edge correction planned | The frames whose look-ahead path was pulled in from an edge coming in its window (info) |
| compared with Instant | **the measures above, Look-ahead beside Instant** | See "Smoothing compared with Instant" |

The look-ahead runs compare each frame's view with the head at the frame's own moment. The mirror app
presents the frame its look-ahead delay later
(`src\vr_mirror\core\pipeline\4_smoothing\lookahead_smoothing.h`, `LookaheadOutputDelayS`: 534 and 1034 ms
from arrival). So the runner takes the head at the presented time minus that delay (0 for Instant).

## Scenarios

Each scenario runs at both smoothings with the same limits unless the table says otherwise. Replays
at Look-ahead also check that each held frame still gets the slot check's decision, though the frame
is shown about half a second after the slot check's short memory moved on.

The files of a scenario's runs are in `out\<scenario>\` (Instant) and `out\<scenario>_lookahead\`
(Look-ahead). The tests are in three fixtures:
- `OpenXrScenarioTest` has the tests of the `openxr_` scenarios.
- `ReplayTest` has one test, which runs on each replay. CTest lists it once for each replay, with the
  replay's name at the end.
- `PimaxScenarioTest` has the other tests.

| Scenario | Test | What | Checks |
|---|---|---|---|
| `stabilization` | `ShouldSmoothRacingShake_AndNotStall` | Racing glances (±25° sway, 35° glances) with a fast shake (23 and 31 Hz) | No stall. Shake at most 50% of the head's (Look-ahead: 10%) |
| `dropped_frames` | `ShouldNotStall_WhenFramesAreDropped` | `stabilization`'s motion with the game missing 5% of its frames at random (`drop_rate=0.05`: one now and then, sometimes two in a row) | No stall. Shake at most 70% of the head's (Instant gets shakier with drops: 0.49–0.59, and Look-ahead: 10%). Mirror app at least 80 fps. Compared with Instant: recorded view jitter |
| `head_still` | `ShouldHidePulseAndTremor_WhenHeadIsStill` | Headset worn and head held still: pulse, breathing, head tremor (6–12 Hz) with a fine shake (13–19 Hz), slow sway, and a slow ±0.6° lean towards a shoulder. The jitter measure sees 0.012° of it, within the 0.007–0.017° of the real heads in the replays | Smoothed jitter at most 0.005°, horizon level (at most 0.2°), no stall |
| `no_smoothing` | `ShouldFollowHead_AndKeepHorizonLevel_AtStrengthZero` | `stabilization`'s motion at strength 0 (`smoothing_strength=0`): nothing is smoothed, and the horizon is still levelled. The motion rolls the head ±2° | The view looks where its image does, to 0.001°, horizon level (at most 0.2°) |
| `black_borders` | `ShouldShowNoBlackBorders_InFastTurns` | One 12 s cycle of everything that pushes the view to an edge: 70° turns at about 315°/s, 35° flicks up and down, diagonal flicks, a 25° tilt, a fast shake, and a held turn with tilt | No black at any edge or corner, no stall (Look-ahead: jitter at most the head's) |
| `black_borders_low_zoom` | `ShouldShowNoBlackBorders_InFastTurns_AtLowZoom` | `black_borders`' motion at zoom 1.2, where the view meets the edge | No black, no stall. Look-ahead: the edge stop acts on at most 0.5% of frames (the path is pulled in ahead of time instead), and jitter at most 1.2 of the head's |
| `game_starts_late` | `ShouldShowFirstFrames_WhenGameStartsLate` | The mirror is on 5 s before the game's first frame (`game_start_s=5`). The texture and frame signal exist and the signal stays low, as on Pimax with no game | Runtime calls at most 50/s while no game runs (full rate is about 2,800/s), at most 1 of the game's first frames missed, and at most 1% of its later frames missed. Compared with Instant: its frame measures only |
| `queued_cockpit` | `ShouldKeepLateFramesFromJumping_WithCockpitCorrection` | The game behind, as at 82 fps in a real race (`queue_lag=2`, `drop_rate=0.09`). It misses 9% of its slots and draws frames for up to two slots before the one they arrive for, and the lag changes at drops and catch-ups. The image is a detailed cockpit (`cockpit=1`). The head glances about as in racing without road vibration (`glances+head_tremor+heartbeat`). The cockpit correction is on (`drawn_pose=2`). Judged by poses | Visible pose jumps at most 2%, pose drift at most 0.5°, no stall, mirror app at least 75 fps |
| `queued_cockpit_slot_check` | `ShouldNotStall_WithSlotCheckOnly_WhenFramesAreLate` | The same with the slot check alone (the default), for comparison | No stall, mirror app at least 75 fps, at most 1% of the game's frames missed. The pose jumps and the drift are only reported |
| `replay_queued_late_frames` | `ShouldKeepDrawnPoses` | The game falls behind and queues frames: a real race, into a dust cloud, with LMU two frames behind for a second | Frames from the wrong pose at most 12% at Instant and 7% at Look-ahead (target 4%) |
| `replay_false_retiming_head_turns` | `ShouldKeepDrawnPoses` | On-time frames re-timed while the head turns, misled by moving content: a real race, cornering at a steady 90 fps, every frame on time | Frames from the wrong pose at most 1% |
| `replay_false_retiming_short_hiccup` | `ShouldKeepDrawnPoses` | A short timing hiccup opens the timing gate and on-time frames are re-timed: a real session, three arrivals about 7 ms late at 1:57, no queue | Frames from the wrong pose at most 1% |
| `replay_false_retiming_featureless_cockpit` | `ShouldKeepDrawnPoses` | A featureless cockpit leaves the slot check only noise: a real race (at 18:31 of its recording), a slow corner with one late arrival, every frame on time | Frames from the wrong pose at most 2.5% at Instant (target 1%), and 1% with Look-ahead |
| `replay_late_frame_same_slot` | `ShouldKeepDrawnPoses` | One frame 7.4 ms late that the arrival timing rounded onto the next frame's slot. Two frames shared a slot and the first was lined up from the next slot's head pose, a one-frame jolt of 3.5 px. A real race (at 7:39 of its recording) | No frame from the wrong pose |
| `openxr_stabilization` | `ShouldSmoothRacingShake_AndNotStall` | `stabilization`'s motion from the OpenXR layer's frames | As `stabilization`, and no frame from the wrong pose |
| `openxr_dropped_frames` | `ShouldNotStall_WhenFramesAreDropped` | `dropped_frames`' game, from the layer | As `dropped_frames`, and no frame from the wrong pose |
| `openxr_game_behind` | `ShouldKeepDrawnPoses_WhenFramesAreLate` | `queued_cockpit`'s game (`queue_lag=2`, `drop_rate=0.09`) with the direction codes, from the layer. Frames come up to two slots late for the slot they were drawn for, and they report it | No frame from the wrong pose, no visible pose jump, no stall, mirror app at least 75 fps |
| `openxr_black_borders` | `ShouldShowNoBlackBorders_InFastTurns` | `black_borders`' motion in the layer's field of view | As `black_borders`, and no frame from the wrong pose |
| `openxr_game_starts_late` | `ShouldShowFirstFrames_WhenGameStartsLate` | The layer's memory appears 5 s after the mirror app starts (`game_start_s=5`) | At most 1 of the game's first frames missed (the first, because the layer learns the image's size from it), at most 1% of its later frames missed, and no frame from the wrong pose. Compared with Instant: its frame measures only |
| `openxr_stall` | `ShouldShowEachFramesOwnImage_WhenGameStalls` | `stabilization`'s motion from a game with a render thread (`render_thread=1`), and a 64 ms stall every 3 s. Each frame's image is released before the frame it follows has left xrEndFrame | Each frame shows its own image: image/pose mismatch at most 0.2° rms and 0.5° in the worst frame, mirror app at least 80 fps |
| `openxr_many_swapchains` | `ShouldShowFrames_WhenGameMakesManySwapchains` | A game that makes ten swapchains (the scene's and nine others, `other_swapchains=9`) in its session, after four earlier sessions with nine each (`earlier_sessions=4`): 46 in all, and the layer tracks at most 32 at a time | At most 1% of the game's frames missed, and no frame from the wrong pose |
| `openxr_two_games` | `ShouldShowOnlyNewerGame_WhenTwoGamesRun` | `stabilization`'s motion from a game that starts while an older game with the layer runs. The older game's head is still, its image is a quarter as wide and as high, and it closes halfway through the run | Only the newer game's frames are shown, also after the older game closes: no frame from the wrong pose, image/pose mismatch at most 0.2° rms and 0.5° in the worst frame, mirror app at least 85 fps, at most 1% of the game's frames missed |

## Smoothing compared with Instant

After the runs, each scenario's Look-ahead result is set beside its Instant result. A
measure the look-ahead made worse fails, beyond the spread of repeated runs of one build:

| Measure | May exceed Instant's by |
|---|---|
| game frames the mirror app missed | 0.5 points |
| first game frames missed, stalls mid-turn, frames with black borders | Nothing |
| smoothed view jitter | 0.005° (`head_still`'s limit, a tenth of a pixel) |
| jitter ratio smoothed/head | 0.005, and never while the smoothed jitter is at most 0.005° |
| recorded view jitter | 10% + 0.005° (repeated runs: within 0.003°) |
| frames from the wrong pose | 40% + 0.3 points (Instant alone: 6.9–9.5% in `queued_late_frames`) |
| max horizon tilt | 2% + 0.05° (`black_borders`, whose head tilts 1.1° by design: up to 0.059° apart over repeated runs) |

The rest is shown beside them: frame rates, delay and its spread, frame gaps, OBS repeats, lag,
mismatch, on-screen jitter, pose error and edge limit. These differ by design (the delay, the lag) or
are informational.

- The mirror app's frame rate follows the game's, which varies between runs. A fake game that stalled
  for 144 ms took one run to 87.2 fps. The frames the mirror app missed say whether it kept up.
- `game_starts_late` compares only its frame measures, because its view is a still head over the few
  seconds after a start.
- Instant's deadzone holds a slow view completely still. So its smoothed jitter in replays reads 0.000°
  where the look-ahead leaves 0.001–0.002° (0.02 px). Its recorded judder is lower where the head moves
  slowly (`short_hiccup`: 0.016° against 0.021°). The allowances above cover that and nothing visible.

## Pipeline replay

`pipeline_replay` runs core's frame pipeline offline, without the mirror app, the fake runtime or the GPU.
It runs on the replays, with each frame drawn with its true slot's pose. It also runs on synthetic
motion (`edge_test+heartbeat`, `racing+heartbeat`, with exact pose predictions, about 3% dropped frames
and a few unsynced ones). It feeds poses and predictions to core's pose history in time order, up to the
moment a host draws, as the mirror app does live. It is deterministic and takes seconds. It can do
four things:

- **Replay one stage alone on real inputs.** It replays the drawn pose on a replay's real
  thumbnails, slots and pose predictions, and scores it against the poses the frames were really drawn
  with, for each way a host asks for them. It also replays the arrival timing and the frame picker over
  the OBS plugin's frame traces.
- **Run the whole pipeline with any mix of stages.** It draws as the mirror app's window or as the OBS
  plugin's ticks, and scores from the pipeline's numbers alone (`scores.*`): black corners, lag, jitter
  while still and in small moves, edge stops and planning, and frames from the wrong pose.
- **Run a stretch of a real session.** It runs the pipeline over a replay exported from a recording,
  with the game's field of view, and writes the poses of every output frame to a CSV file. Runs with
  different settings can then be compared with what the session showed.
- **Write every output of the pipeline** as a golden file, each float exactly, over a fixed matrix of
  inputs and settings. A change that must not change behaviour can be checked byte for byte against
  the build before it.

## The auto sync test

`bin\auto_sync_e2e.exe` checks auto sync (`src\vr_mirror\obs_plugin\README.md`, "Auto sync") end to end, on
a real recording of LMU's menus. It runs the plugins as built in a private copy of OBS, as the local files
test does (below), with the OpenXR source and Desktop Audio in its scene. The fake OpenXR game plays a cut
of the recording, made by `src\vr_mirror\recording_analysis\export_menu_cut.py`: each frame drawn from the
camera it was recorded from, so the menu stays fixed in the headset's tracking space for the plugin as in
the game, and the recording's sound through Windows' default output device, a chosen lag late. Auto sync
measures the game's sound at the hovers. The menus start playing when the OBS log says auto sync is
measuring, so no hover goes by before it, and each run lasts until the log says it is done.

| Test | Run | Put in | Checks |
|---|---|---|---|
| `AutoSyncTest.ShouldCorrectSoundLag` | `sound_0` | The menus' sound as recorded. Desktop Audio's user sync offset is −120 ms | Auto sync is done, and the game's sound is found. The Sync Offset that OBS saves for Desktop Audio is the view's delay plus auto sync's correction. The user sync offset is kept: the saved Sync Offset minus the plugin's shift is still −120 ms |
| `AutoSyncTest.ShouldCorrectSoundLag` | `sound_60` | The menus' sound 60 ms later. The user sync offset is 0 ms | The checks of `sound_0`, with the user sync offset still 0 ms. The game's sound has moved by 60 ms from `sound_0`, within 10 ms |
| `AutoSyncTest.ShouldCorrectSoundLagAgain_AfterGameRestart` | `sound_60_again` | As `sound_60`. Once auto sync is done, the game's frames stop for 3 s, as when LMU restarts, and the menus play again | The checks of `sound_60`, without the move from `sound_0`. Auto sync measures again because the game's frames started again, and its second value is within 10 ms of its first |

The sound in a real recording has a lag of its own after its image, which isn't known exactly. So the
sound is checked by how much it moves between `sound_0` and `sound_60`.

The cut shows LMU's menus, with cars and tracks, so it stays in the data folder: in the folder set in
`AUTO_SYNC_MENU_CUT`, else `auto_sync_menu_cut` in `SIMOPTIX_DATA`. Without it, both tests show as not
run, and their output says why. They need OBS installed and a sound output device. First close OBS, LMU,
and the other VR games and apps that use OpenXR. Play no other sound: Desktop Audio captures every sound
on the PC, and other sound drowns the menus' ticks. You hear the menus' sound during the tests. Each run
takes about 10 s, plus the start of OBS. Each run's files, OBS's log among them, are in
`out\auto_sync\<test>\<run>\`, where `<test>` is the test's name without `AutoSyncTest.`.

## The local files test

`bin\local_files_e2e.exe` checks the frame traces, full telemetry files, crash dumps, corner references
and OpenXR layer logs that SimOptix keeps in `%LOCALAPPDATA%\simoptix`. It also checks the settings and
the game's eye in the OBS log and the frame trace, the lines that the OBS log has with Debug on and with
Debug off, and the file beside a recording. It runs the plugins and the layer as built, with
`%LOCALAPPDATA%` pointed at a test folder. Where a test checks which older files stay, the folder
already holds older files of that kind.
- **The plugins** run in OBS 32.2.2, in a copy of the installed OBS in `src\shared\e2e\out\obs_portable\`,
  which the first test that runs OBS makes (`src\shared\e2e\private_obs.*`). The copy runs in
  OBS's portable mode, with settings of its own made fresh for each run. It loads the plugins from
  this build and no installed plugin, so the user's own OBS stays as it was. The Pimax source reads
  the fake runtime, which sits beside the copy's `obs64.exe`.
- **The layer** runs in `bin\fake_layer_game.exe`. The fake game loads the layer's DLL and, except in
  one test, makes the OpenXR loader's first call to it (the handshake), without a runtime or a headset.
  Nothing reads the layer's frames, so no reader with Debug on connects to the layer.
- **The layer's log with readers** runs in `fake_openxr.exe`, which runs the layer's frame code and
  starts the layer's own log as the layer does in a game (`layer_log=1`). The fake game's own log shows
  that VR Mirror copied the frames and that the layer timed them for the performance overlay, so the
  test knows that both sources read the layer even when neither of them logged anything.
- **The game's telemetry** comes from the fake LMU (`src\shared\telemetry\games\lmu\fake\lmu_fake.exe`).
  In the tests whose names start with `FullTelemetryTest.`, it plays a race. Only
  `ShouldWriteNoFullTelemetry_InMenus` uses `--menus` in place of the race. In the test whose name starts
  with `CornerReferenceTest.`, it plays the laps of `--corners`. The build makes the fake LMU only when it
  finds LMU's headers. Without the fake LMU, these tests show as not run, and their
  output says why.

| Test | What runs | Checks |
|---|---|---|
| `LocalFilesTest.ShouldLogSettings_AndNoGameEye_WithoutGame` | OBS with both sources and Debug on. The fake runtime runs with no game | No frame trace is written. The OBS log has each source's settings and no eye |
| `LocalFilesTest.ShouldKeepOnlyNewestCrashDumps` | OBS with both sources and Debug on, with no game | Of 12 older crash dumps, the newest 8 are left once the plugins have loaded |
| `LocalFilesTest.ShouldWriteLogTraceAndNotes_WithPimaxGame_WhenDebugIsOn` | The Pimax source with the fake runtime's game, and a G-meter, recorded by OBS from its start | The OBS log has the settings and the eye. One new trace is written, and both of its files have rows. Its `_ticks` file starts with the column header, followed by the settings and the eye. Of the new trace and 12 older traces, the newest 10 are left, and each older trace is deleted with all its files. Beside the recording, a file has the version, the settings, the eye and the trace. The OBS log has the G-meter's lines, and the telemetry reader's lines from its first pass. The 10 s stats and the footprint are in the trace, and not in the OBS log |
| `LocalFilesTest.ShouldLogOnlyVersions_WithPimaxGame_WhenDebugIsOff` | The Pimax source with the fake runtime's game, and a G-meter, with Debug off, recorded by OBS from its start | No file is written beside the recording, and no frame trace is written. The OBS log has no line of either plugin except its version, and no telemetry line |
| `FullTelemetryTest.ShouldWriteFullTelemetry_WhenDebugIsOn` | The Pimax source and a G-meter, both with Debug on, with the fake runtime's game and the fake LMU | One new full telemetry file is written. The OBS log has a line with the file's path, and a line that says that the file was closed (`full telemetry closed: `). The OBS log doesn't say that LMU has fields that the file leaves out. The file starts with the column header. Each row has one value for each column, and has the player's scoring. LMU's time (`telemetry.mElapsedTime`) never goes back from one row to the next |
| `FullTelemetryTest.ShouldKeepOnlyNewestFullTelemetry` | The Pimax source with Debug on, with the fake runtime's game and the fake LMU | Of the new full telemetry file and 12 older files, the newest 10 are left |
| `FullTelemetryTest.ShouldWriteNoFullTelemetry_InMenus` | The Pimax source with Debug on, with the fake runtime's game. The fake LMU publishes one update and then nothing (`--menus`). The run ends when the telemetry reader has disconnected from it 2 times | No full telemetry is written, and all 10 older files are left |
| `FullTelemetryTest.ShouldWriteAndLogNoTelemetry_WhenDebugIsOff` | As in `ShouldWriteFullTelemetry_WhenDebugIsOn`, with Debug off in the Pimax source and the G-meter | No full telemetry is written, and the OBS log has no telemetry line |
| `FullTelemetryTest.ShouldWriteNoFullTelemetry_WhenOnlyGMeterDebugIsOn` | As in `ShouldWriteFullTelemetry_WhenDebugIsOn`, with only the G-meter's Debug on | The telemetry reader connects to the fake LMU, and no full telemetry is written |
| `CornerReferenceTest.ShouldSaveReference_AfterFirstLap` | The Coach Overlay with Debug on, and the fake LMU, which starts 14 s before its first lap. The run ends when the overlay logs 3 zone passes | The OBS log says that the corner reference of the fake LMU's car and track is new (`telemetry: corner reference for lmu_fake car at lmu_fake: new`). At the start of lap 2, its file is written in the test `%LOCALAPPDATA%\simoptix\references`. An older file, with the corner reference of another car and track, stays |
| `LocalFilesTest.ShouldWriteLogsAndTrace_WithOpenXrGame_WhenDebugIsOn` | The OpenXR source set to the right eye and a performance overlay with `fake_openxr.exe`, both with Debug on | The OBS log has the settings, the eye and the performance overlay's lines. It also has `OpenXR: the layer runs in the game (process <n>); reading its right eye`. One new trace is written as with the Pimax source. Of the new trace and 10 older traces, the newest 10 are left. One layer log is written, which starts with the load line and has both readers' lines. The layer log has `frame source: VR Mirror reads the right eye`. It says that the GPU times are known, because the fake game draws a scene in each frame. It also has all 48 lines that four threads of the fake game log at the same moment, and no line that says that lines were skipped |
| `LocalFilesTest.ShouldLogOnlyVersions_WithOpenXrGame_WhenDebugIsOff` | The OpenXR source set to the left eye and a performance overlay with `fake_openxr.exe`, both with Debug off | No frame trace and no layer log are written. The OBS log has no line of either plugin except its version |
| `LocalFilesTest.ShouldLogOnlyOverlay_WhenOnlyOverlayDebugIsOn` | The same, with only the performance overlay's Debug on | No frame trace is written, and the OBS log has no VR Mirror line except its version. The OBS log has the performance overlay's lines. One layer log is written, with the overlay's line. The log says that the GPU times are unknown |
| `LocalFilesTest.ShouldLogOnlyVrMirror_WhenOnlyVrMirrorDebugIsOn` | The same, with only VR Mirror's Debug on | VR Mirror logs and writes its trace as in `ShouldWriteLogsAndTrace_WithOpenXrGame_WhenDebugIsOn`, but the OBS log and the layer log say that it reads the left eye. The OBS log has no Overlays line except its version. One layer log is written, with VR Mirror's line and the 48 lines of the fake game's four threads |
| `LayerLogTest.ShouldWriteNoLog_AfterHandshake_WhenDebugIsOff` | The fake layer game, with the handshake | No log is written, and the 12 older logs stay |
| `LayerLogTest.ShouldWriteNoLog_WithoutHandshake_WhenDebugIsOff` | The fake layer game, without the handshake | No log is written, and the 12 older logs stay |
| `LayerLogTest.ShouldLogRefusedHandshake_WhenDebugIsOff` | The fake layer game, with a handshake that asks for another layer. The OpenXR layer refuses it | The refusal is a failure, so a log is written. It starts with the failure, and does not have the lines that the layer buffers while no reader has Debug on. Of 12 older logs and the new one, the newest 10 are left |
| `LayerLogTest.ShouldNumberNewLog_WhenOlderLogHasSameSecond` | The fake layer game, with the refused handshake. The folder already has a log for the current second and for each of the next 7 seconds | The new log has the same second in its name as one of the older logs, followed by the number 2 (`openxr_frame_source_<date>_<time>-2.log`). It starts with the failure. The older logs stay as they were |
| `LayerLogTest.ShouldWriteOneLogForEachProgram_WhenTwoStartAtOnce` | Two fake layer games at the same moment, each with the refused handshake | Each game has a log of its own, with its failure |

In the tests that run `fake_openxr.exe`, the fake game draws one triangle in each frame, except in
`ShouldWriteLogsAndTrace_WithOpenXrGame_WhenDebugIsOn`, where it draws a scene. One triangle is not a
scene, so in the other tests the layer's GPU times are unknown.

Each test that checks which older files stay also checks that the plugins and the layer don't delete files
whose names have another pattern. An example is `openxr_frame_source.log`, the name that the log of older
layers always had.

OBS, LMU, and the other VR games and apps that use OpenXR must be closed. All the tests together take about
3 minutes. The first time that a test runs OBS, the test takes longer, because it copies OBS (466 MB). Later
tests and runs use the same copy. Each test's files, OBS's log among them, are in
`out\local_files\<test>\`, where `<test>` is the test's name without `LocalFilesTest.`,
`FullTelemetryTest.`, `CornerReferenceTest.` or `LayerLogTest.`.

## Files

| Folder or file | What |
|---|---|
| `CMakeLists.txt` | Builds the fake runtime, the fake OpenXR game, the runner, the local files test with its fake game, the auto sync test, `pipeline_replay` and the Pipeline output test into `bin\`, and adds each test to CTest, with its label |
| `fake_game\` | What `fake_pvr\` and `fake_openxr\` share: the head motion (`fake_game_motion.h`) and the game's image (`fake_game_image.*`: the direction codes or the cockpit, stored as the faked source stores it) |
| `fake_layer_game\` | `fake_layer_game.exe`: the fake game that loads the real OpenXR layer's DLL, for the local files test |
| `fake_openxr\` | `fake_openxr.exe`: the fake game with the OpenXR layer's frames, through the layer's own frame code (`fake_openxr_layer.*` makes the game's calls into it). What it does for the tests that run OBS is below the table |
| `local_files\` | `local_files_e2e.exe`: the local files test (the table below) |
| `fake_pvr\` | `libPVRClient64.dll`: the fake PVR runtime and game, with replays of real sessions (`fake_pvr_replay.h`) and their real thumbnails (`fake_pvr_thumbs.h`). `fake_pvr_scenario.*` writes its settings for the tests that run OBS |
| `runner\` | `e2e_runner.exe`: the scenarios' tests, and the code that runs, measures and grades the scenarios (the table below) |
| `auto_sync_e2e\` | `auto_sync_e2e.exe`: the auto sync test (`auto_sync_test.cpp`). It reads the cut (`auto_sync_menu_cut.*`), writes the fake game's plan and runs OBS with the fake game (`auto_sync_fixture.*`), reads what auto sync logged (`auto_sync_log.*`), and grades what auto sync settled at (`auto_sync_expect.*`) |
| `pipeline_replay\` | `pipeline_replay.exe`: one run per stage (`runs_*.cpp`), the whole pipeline (`runs_pipeline.cpp`), its scores (`scores.*`), the golden file (`golden.*`), `golden_compare.py`, which compares two golden files run by run, and `golden_expected.txt`, the SHA-256 of each run of the expected golden file. `pipeline_output.exe` (`pipeline_output_test.cpp`, `pipeline_output_fixture.*`, `pipeline_output_expect.*`) is the Pipeline output test, which compares the golden file with `golden_expected.txt` |
| `replay\` | The replays of real sessions (`<name>.csv`, each a scenario `replay_<name>`) and their real thumbnails (`<name>.thumbs.png`) |

What `fake_openxr.exe` does for the tests that run OBS:
- When the fake game has no render thread, the layer also times the game's frames while the performance
  overlay reads. With `scene=1`, the fake game also draws a scene in each frame, so that the layer knows the
  GPU time. `cpu_ms` sets the CPU time of a frame.
- For the local files test, the fake game starts the layer's own log. Four of the game's threads log 12 lines
  each at the same moment when VR Mirror connects with Debug on (`log_burst`).
- For the auto sync test, the fake game plays a cut of a real recording (`fake_openxr_recording.*`) and its sound
  (`fake_openxr_sound.*`).

The files in `local_files\`:

| File | What |
|---|---|
| `local_files_test.cpp` | The tests |
| `local_files_fixture.*` | Runs OBS, or the fake game with the layer, for a test |
| `local_files_run.h` | What a run leaves, which older files it started with, and the names and numbers that the fixtures and the `Expect` functions share |
| `local_files_expect.*` | The `Expect` functions that check a run, except those for the full telemetry and the corner reference |
| `full_telemetry_expect.*` | The `Expect` functions that check a run's full telemetry |
| `corner_reference_expect.*` | The `Expect` functions that check a run's corner reference |
| `local_files_folder.*` | Makes the older files, and reads the files that a run left |

The code that the tests of both plugins use is in `src\shared\e2e\`:

| File | What |
|---|---|
| `private_obs.*` | Makes and runs the copy of OBS, with its settings |
| `obs_names.h` | The sources' ids in OBS, and the log texts that the tests of both plugins use |
| `log_lines.h` | Splits a log into its lines |
| `fake_lmu_process.*` | Starts and ends the fake LMU |
| `obs_test_setup.*` | Prepares the auto sync test, the performance overlay test and the tests of the Coach Overlay in OBS: the test's folder and its OBS |
| `test_files.*` | Finds the repo's folder, and makes a test's folder and files |
| `test_environment.*` | Makes the environment of a program that a test starts, and sets the test's own `%LOCALAPPDATA%` |
| `test_requirements.*` | Checks, before a test, that the programs that would disturb it are closed |
| `openxr_test_lock.*` | The OpenXR test lock, which lets only one OpenXR test run on the PC at a time |
| `fake_game_process.*` | Starts and ends the fake OpenXR game |
| `background_step.*` | Runs a step of a test beside the rest of the test |
| `obs_test_main.cpp` | `main` of the tests that run OBS |
| `child_processes.*` | Ends the programs that a test started, when the test itself ends |

The files in `runner\`:

| File | What |
|---|---|
| `pimax_scenarios_test.cpp`, `openxr_scenarios_test.cpp`, `replay_test.cpp` | The tests, each with its scenario's settings and limits |
| `scenario.*`, `replays.*` | What a scenario consists of, and the scenarios made from the replays |
| `scenario_fixture.*`, `replay_fixture.*` | Runs a scenario, or a replay, at both smoothings |
| `scenario_expect.*` | Checks the runs: the `Expect` functions |
| `compare.*` | Compares Look-ahead with Instant |
| `tool_process.*` | Starts and ends the mirror app |
| `capture.h`, `patches.h` | Captures the mirror app's window, and reads the image's patches |
| `measures.*`, `analysis.*`, `fake_log.h` | Measures a run, from the captures and the files that it left |
| `runner.cpp` | `main` |
| `runner_options.*` | Reads the runner's own options |
| `common.h` | The maths that the files share |
