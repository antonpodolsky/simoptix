# Demo frame source

This frame source plays the newest recorded lap in a loop, in place of the game, for a VR Mirror source's
demo (`src\vr_mirror\obs_plugin\README.md`, "The demo"). The hosts take its frames as
they take the game's. The pipeline stabilizes them with the source's settings, so a change of a setting
shows at once.

## Terms

| Term | Meaning |
|---|---|
| frame source | The code that delivers game frames, head poses and timing to VR Mirror: the Pimax source (`src\vr_mirror\frame_sources\pimax\`), the OpenXR source (`src\vr_mirror\frame_sources\openxr\`) or the demo source (`src\vr_mirror\frame_sources\demo\`) |
| recorded lap | One full lap of the game that a VR Mirror source recorded for its demo. It contains the raw image of the source's eye in each frame, and the head pose that the game drew it with. The demo source plays it in place of the game |
| host | A program that runs VR Mirror's pipeline and shows its result: the OBS plugin or the mirror app |
| drawn pose | The head pose a game frame was drawn with. Stage 2 of the pipeline answers it for each frame, and the code is named after it |
| drawn slot | The display slot a frame source reports a frame was drawn for. The OpenXR source reports it. The Pimax source can't |
| display slot | One of the regular moments at which the headset shows a new image, one per refresh (90 per second at 90 Hz). The game draws each frame for one slot, with the head pose the runtime predicted for that slot |
| performance counter | The Windows high-resolution clock (`QueryPerformanceCounter`). All times in the code are seconds on it |

## The recorded lap

The OBS plugin's lap recorder (`src\vr_mirror\obs_plugin\lap_recorder\`) saves each recorded lap as two
files of one name in `%LOCALAPPDATA%\simoptix\recorded_laps`, `recorded_lap_<date>_<time>`:

| File | What |
|---|---|
| `.mp4` | The images of the source's eye, one video frame for each frame of the lap that the source copied. The video is in HEVC, with the dimensions of the images that the source keeps. The bytes are the frame source's own encoding, so an image Pimax encodes twice is stored encoded twice |
| `.csv` | The eye's field of view and its turn in the head, the images' size, the headset's refresh period and the lap's length (line to line), then one row per frame: its moment in the lap and the head pose it was drawn with |

`recorded_lap.h` reads and writes the `.csv`. Its first lines say what each row holds.

## How it plays

- **A thread of its own** plays the lap on the performance counter. It hands each frame over 17 ms before
  the frame's moment in the lap, as a game hands a frame to the headset ahead of the display slot it was
  drawn for, so the head pose at an output's own moment is already known. Each frame carries its drawn
  slot (the moment), its drawn pose, as the OpenXR source does, and its frame number in the lap's video.
  The head path between frames is interpolated between their poses.
- **The images** are decoded on the graphics card by Windows' Media Foundation, on the host's own device,
  when the host copies a frame into its store. No texture passes from one device to another.
  - Each decoded image's time in the video picks its frame: the video starts at the lap's first frame, so
    an image's time is its frame's moment less the first frame's.
  - Frames the host skips are decoded and dropped. Each image is copied only once two later frames have
    been decoded after it.
  - A frame before the last one decoded (the lap started again), or more than 90 frames after it (the
    host fell behind), seeks the video to the key frame before it, and decoding goes on from there.
- **The decoder keeps each frame's own time.** The converter to BGRA in Windows' source reader evens the
  frame rate out by default. Where the game dropped a frame, it repeats an image, and every later image
  then belongs to an earlier pose. The demo turns that off in the converter (`MF_XVP_DISABLE_FRC`), and
  fails to start where it can't.
- **The loop.** The lap ends on the start/finish line it started from. After its last frame, the next lap starts its
  first frame one lap length after the lap before, and the clock runs on. So frames stay one refresh
  apart across the join, and the smoothing carries on across it.
- **Falling behind.** A frame due more than 0.25 s ago (the PC stalled) moves the lap on to now, and
  play goes on from there.
- Decoding needs Windows' HEVC Video Extension. Without it, starting fails and the OBS log says why.

## Files

| File | What |
|---|---|
| `demo_source.h/.cpp` | `DemoSource`: the frame source, its thread and the hosts' side |
| `demo_video.h/.cpp` | `DemoVideo`: the lap's video, decoded on the host's device |
| `recorded_lap.h/.cpp` | `RecordedLap`: the lap's `.csv`, and where the newest lap is |
| `CMakeLists.txt` | Its `.cpp` files, for the hosts' builds |
