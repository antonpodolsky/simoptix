# Terms

The terms of this repo, in one place, for the dev skill's files and as the source for every README's
terms table. `.agents\skills\docs\check_docs.py` reads the first column of the first two tables:
- **Terms coined in this repo.** A README that uses one has a row for it in its own terms table,
  before the first use. The script fails otherwise.
- **Outside terms.** Terms from Pimax, OpenXR or Windows that a reader may not know. A README defines
  one when its reader may not know it (the docs skill, "The readers of each doc"). The script lists the uses
  without a row, for review.

A new term goes here, and into the table of every README that uses it.

The third table, "Words with a narrow meaning", holds everyday words that this repo uses in one
narrow sense. They need no row in a README, but they always mean what the table says.

The last table, "Older names", lists the names that older builds used, with the current name of
each.

## Terms coined in this repo

| Term | Meaning |
|---|---|
| game eye | The eye image a frame source delivers. The Pimax source's is a half-size copy of the left eye. The OpenXR source's is the full-size image of the eye that its host selects |
| frame source | The code that delivers game frames, head poses and timing to VR Mirror: the Pimax source (`src\vr_mirror\frame_sources\pimax\`), the OpenXR source (`src\vr_mirror\frame_sources\openxr\`) or the demo source (`src\vr_mirror\frame_sources\demo\`) |
| recorded lap | One full lap of the game that a VR Mirror source recorded for its demo. It contains the raw image of the source's eye in each frame, and the head pose that the game drew it with. The demo source plays it in place of the game |
| frame ring | The OBS plugin's store of copied game frames (`src\vr_mirror\obs_plugin\frame_ring.*`, `FrameRing`), as many slots as the frame picker needs. Shrinking it keeps the frames copied most recently, wherever they physically were, and frees the rest |
| host | A program that runs VR Mirror's pipeline and shows its result: the OBS plugin or the mirror app |
| mirror app | `simoptix_vr_mirror.exe`, VR Mirror in a desktop window (`src\vr_mirror\mirror_app\`). The e2e tests run it |
| display slot | One of the regular moments at which the headset shows a new image, one per refresh (90 per second at 90 Hz). The game draws each frame for one slot, with the head pose the runtime predicted for that slot |
| display grid | The regular schedule the display slots lie on: one every 11.1 ms at 90 Hz |
| arrival slot | The display slot a game frame is assigned from when it arrived, once the timing noise is removed. While the game keeps up, it is the slot the frame was drawn for |
| drawn slot | The display slot a frame source reports a frame was drawn for. The OpenXR source reports it. The Pimax source can't |
| slot lead | The runtime's next display slot minus the moment a frame arrived. It shifts when the game queues frames |
| game behind | The game's GPU has fallen behind and queues up to two frames. Each arrives one or two display slots after the slot it was drawn for |
| drawn pose | The head pose a game frame was drawn with. Stage 2 of the pipeline answers it for each frame, and the code is named after it |
| slot check | A way to find the drawn pose: it judges from thumbnails which display slot a frame was really drawn for |
| timing gate | The part of the slot check that lets a slot be judged only while the frames' timing shows a queue |
| re-time | What the slot check does when it assigns a frame a display slot other than its arrival slot |
| cockpit correction | A refinement of the drawn pose. It measures how the fixed cockpit moved between two frames and corrects the pose by what the head poses don't explain |
| look-ahead | The method behind the Look-ahead smoothing. The view runs half a second behind the game, and the smoothing plans a calm path from the head's movement in that time |
| image room | How far a view can turn away from the pose of an eye image before the output would look past the image's edge and show black |
| edge stop | The smoothing's last resort. It holds the view at 95% of its image room when the smoothing's own planning wasn't enough |
| output delay | How far VR Mirror's view runs behind the game: about 0.5 s with Look-ahead, none with Instant, and 0 while the source is hidden. The G-meter, the Coach Overlay, race auto-record and OBS's audio follow it |
| auto sync | How a VR Mirror source puts the game's sound in step with its view by itself. It times the ticks of LMU's menus against the items that light up under the pointer |
| user sync offset | The Sync Offset the user set for an audio source in OBS, without the shift that VR Mirror adds for the output delay. Every audio source gets its user sync offset plus the delay, except the game's sound, which gets the delay plus auto sync's correction |
| observer | The debugging code beside the pipeline. It numbers the stamp and writes the frame trace |
| stamp | The frame number that VR Mirror draws as 15 small squares in the top-left corner of the view, when its Debug setting is on |
| frame trace | The CSV file that the Debug setting (or the mirror app's `SIMOPTIX_VR_MIRROR_TRACE`) writes, with one row per drawn frame: its poses and timing. With the Pimax source, Debug also writes a second file of head poses, predictions and arrivals. With the OpenXR source, the second file holds the frames the layer published and how the game handed their images over |
| full telemetry | Every field that the game publishes for the player's car, written to a CSV file with one row each time the game publishes new data for the car, while a VR Mirror source is shown with Debug on (`src\shared\telemetry\README.md`, "The full telemetry") |
| computed data | Data that the telemetry reader computes from the car's samples, one time for all the users that read it, for example the G-force (`src\shared\telemetry\README.md`, "The data that each user reads") |
| grip use | The car's G as a share of its grip limit at its speed. The limit is an ellipse of the car's lateral and braking limits, which increase with the square of the speed. 100 % is the limit (`src\shared\telemetry\analyses\corner_analysis.h`) |
| under, over | Under: a moment of a corner in which the car uses less than 85 % of its grip, with no pedal fully pressed, no ABS or TC acting, and no quick change of the G. Over: a moment in which a tyre slides more than the analysis allows, or a wheel is off the road (`src\overlays\README.md`, "What it shows") |
| verdict | What the Coach Overlay shows after a corner: the finding (what happened, for example "Spare grip on entry") and the action (what to do, for example "Turn in earlier, carry more speed") |
| lap distance | The car's distance along the lap from the start line, in metres, at each sample of the car |
| zone | The part of the track around one corner: from halfway between the previous corner and this corner, to halfway between this corner and the next corner |
| zone pass | One pass of the car through a zone, from the zone's start to its end |
| best pass | The fastest zone pass through a zone. A pass with 2 or more wheels off the road at any point does not count |
| incident | A zone pass that lost more than 1 s against the zone's best pass, for example because of a spin, a stop or a drive through the pit lane. If the next zone pass is also slower than the best pass of its zone, that pass is an incident too, because the car was still slow from the first one when the pass started |
| corner reference | The zones of one car on one track, and the best pass through each zone. The telemetry reader keeps them in one file for each car and track |
| voice line | What the Coach Overlay speaks, when a voice is selected, after a zone pass that was 0.05 to 1 s slower than the zone's best pass, for example "Three tenths on entry. Braked eight metres early. Brake harder and shorter." (`src\overlays\coach\coach_voice.h`) |
| voice sample | The line that the Coach Overlay speaks when the user selects a voice, so that they hear how the voice sounds: "Three tenths on entry. Braked twelve metres early. Brake harder and shorter." (`src\overlays\coach\coach_voice.h`) |
| speech program | `simoptix_speech.exe`, which speaks the voice lines and the voice sample with Kokoro v1.0, a voice model that runs on the PC's CPU. The Coach Overlay starts it and ends it (`src\overlays\speech\README.md`) |
| lexicon | A text file with the words that the voice model can speak, one on each line, and the sounds of each word (`src\overlays\speech\README.md`, "The words") |
| corner script | One made-up corner, or a lift that does not count as a corner, that the fake LMU plays with `--corners` (`src\shared\telemetry\games\lmu\fake\corner_scripts.cpp`) |
| fake runtime | The stand-in for Pimax's client library (`src\vr_mirror\e2e\fake_pvr\`) that the e2e tests use in place of a headset and a game |
| replay | A real session played back through the fake runtime: its head poses, the runtime's predictions, and every game frame at its real arrival time and with the slot it was really drawn for |
| pipeline replay | `pipeline_replay.exe`. It runs the pipeline's stages offline, without the mirror app, the fake runtime or the GPU |
| golden file | The file `pipeline_replay --golden` writes: every output of the pipeline over a fixed set of inputs, to compare byte for byte |
| OpenXR test | A test that runs a fake OpenXR game, the OpenXR check program, or OBS with an OpenXR Mirror source. The OpenXR test lock, a Windows mutex, lets only one run on the PC at a time |
| data folder | The folder that `SIMOPTIX_DATA` is set to, outside the repo, where analyses of recordings are kept |

## Outside terms

| Term | Meaning |
|---|---|
| PVR | Pimax's own name for its client interface: the client library `libPVRClient64.dll` that Pimax Play installs, and the table of functions it hands out. The project's code that wraps it is named after it |
| client mirror | A feature of the Pimax runtime. It shares a half-size copy of the left eye image the game draws, and a signal for each new frame, with other programs |
| pi_server | The Pimax runtime's compositor process (`pi_server.exe`). Every call through PVR goes to it |
| API layer | A DLL that the OpenXR loader puts between a game and the runtime. It sees every OpenXR call the game makes |
| projection layer | A layer of an OpenXR frame, not an API layer, that holds the scene's image for each eye |
| quad layer | A layer of an OpenXR frame, not an API layer, that is a flat panel. Some games use it for their menus |
| OpenComposite | A replacement for SteamVR's client library. It passes a game's OpenVR calls to OpenXR |
| performance counter | The Windows high-resolution clock (`QueryPerformanceCounter`). All times in the code are seconds on it |
| headroom | The part of a frame's time budget left on the CPU or the GPU: 100 × (budget − time) / budget, in percent, where the budget is one frame's time at the target rate. Negative when a frame takes longer than its budget |
| sRGB encoding | The usual way images store brightness, with a curve that uses more of the values for dark tones. Maths on encoded values without undoing the curve produces wrong results. Pimax's client mirror encodes the eye image twice |

## Words with a narrow meaning

| Word | Meaning here |
|---|---|
| frame, game frame | One frame the game draws for the headset, and its record. It arrives at VR Mirror at some moment, and it was drawn for one display slot with one head pose |
| image, eye image | The image in a frame. An eye image is the image of one eye. VR Mirror uses one eye: the left eye, or the right eye when an OpenXR Mirror source's Headset Eye setting is Right |
| view | What VR Mirror shows. In the pipeline, the direction its output camera looks in, as a rotation, which the smoothing chooses |
| head pose | Where the headset points at a moment, as a rotation. VR Mirror stabilizes rotation only. Leaning stays in the view as the game drew it |
| tick | One time OBS draws a frame of its output |
| lag | How many display slots earlier than its arrival slot the game drew a frame. 0 is on time. A lag appears while the game is behind |
| thumbnail | A 64×32 colour image of the middle of an eye image. The slot check compares them |
| patch | A small square (32×32 texels) cut from an eye image. The cockpit correction measures how patches move, and the e2e runner reads them from the captured window |
| core | The logic every VR Mirror host shares (`src\vr_mirror\core\`) |
| pipeline, stage | The five stages in `src\vr_mirror\core\pipeline\` that turn a game frame into the stabilized view: arrival timing, drawn pose, frame picker, smoothing and warp. Each stage answers one question through a small interface, and its implementations can be swapped |
| arrival timing | Stage 1. It removes the timing noise from a frame's arrival and returns its arrival slot |
| frame picker | Stage 3. It picks which stored frame the host shows next, and when |
| smoothing | Stage 4, which decides how the view follows the head. The Stabilization Method setting selects its method, Instant or Look-ahead, and Off skips the stage |
| warp | Stage 5. It re-projects the eye image to the view, on the GPU |
| e2e, scenario | The end-to-end tests, in `src\vr_mirror\e2e\` and `src\overlays\e2e\`. A scenario is one of the e2e suite's tests: a motion or a replay, with the limits it is graded on |
| telemetry | The readings a game publishes about the car (G-forces, speed, pedals, ABS, TC) and the session (practice or race, the start lights, the finish) |
| source time | The frame source's clock, which the pipeline runs on |

## Older names

Older builds used these names. The findings, traces, logs and e2e results from those builds keep the
older names. New text uses the current names (dev skill, "Words").

| Older name | Current name | Notes |
|---|---|---|
| picture (the folder `picture_room`, `FakeGamePicture`, the log's "frames judged by picture") | image (the folder `image_room\`, `FakeGameImage`, the log's "frames judged by image") | Renamed in #25 |
| picture pose, the setting `picture_matching`, the trace columns `picture_pose` and `picture_notes`, the option `--stage picture_pose` | drawn pose, the setting `drawn_pose`, the trace columns `drawn_pose` and `pose_notes`, the option `--stage drawn_pose` | Renamed before the repo's first public commit (`a49d295`) |
| the OBS settings Smoothing (`smoothing`) and Strength (`smoothing_strength`) | Stabilization Method (`stabilization_method`) and Stabilization Strength (`stabilization_strength`) | Renamed in #52. VR Mirror reads only the new keys from a scene (code-practices skill, "Settings"), so a scene saved before the rename keeps the default Stabilization Method and Stabilization Strength |
| Strength (`smoothing_strength`), and Stabilization Strength before #54: the core's strength itself, from 0.25 to 2, 1 by default. The findings from those builds quote it ("Strength 2") | Stabilization Strength, a level from 0 to 10, 3 by default | A level since #54, under the same key `stabilization_strength`. `src\vr_mirror\obs_plugin\source_settings.cpp` converts level 0 to 0 (no smoothing), level 1 to 0.25, level 5 to 1 and level 10 to 2 |
| Smooth, value 2 of the OBS setting Smoothing, then a slider from 0 to 3 (`_smooth` in the e2e runs) | Look-ahead (`_lookahead`) | Renamed in #22 |
| stage replay (`stage_replay`) | pipeline replay (`pipeline_replay`) | Renamed in #47 |
