# SimOptix

[SimOptix](https://simoptix.com/) is a suite of sim racing tools for capturing stabilized VR footage (plus some overlays).
The tools are available as OBS Studio plugins: `VR Mirror` and `Overlays`.

## What's included

- OBS VR Mirror plugin which adds two sources that provide a stabilized view:
  - **SimOptix: Pimax Mirror** reads left eye frames from Pimax.
    - Works with any VR game, on any Pimax headset.
    - Frames are half the size.
    - No OpenXR layer is required.
  - **SimOptix: OpenXR Mirror** reads left eye or right eye frames from the SimOptix OpenXR layer.
    - Works with any DX11 OpenXR game, on any OpenXR headset.
    - Frames are full resolution.
    - The layer works with Easy Anti-Cheat (EAC) only when it is signed (below).
- Two stabilization methods:
  - **Instant:** prioritizes low latency (no delay, low VRAM usage), best for live streams.
  - **Look-ahead:** prioritizes smoothness (0.5s delay, higher VRAM usage), best for
    recording.
- Race auto-record:
  - Currently works only with `Le Mans Ultimate`.
  - Race is recorded from the starting lights to 5s after the car stops past the finish line.
- OBS Overlays plugin which adds three sources:
  - **SimOptix: G-Meter Overlay** shows the car's G-forces, brake and throttle.
    - Currently works only with `Le Mans Ultimate`.
    - No OpenXR layer is required.
  - **SimOptix: Performance Overlay** shows FPS and GPU/CPU headroom.
    - Works with any DX11 OpenXR game, on any OpenXR headset.
    - The SimOptix OpenXR layer is required to measure the performance.
  - **SimOptix: Coach Overlay** analyzes grip usage during cornering and suggests what to improve.
    - Currently works only with `Le Mans Ultimate`.
    - No OpenXR layer is required.
    - It can also speak. Select a voice in its **Voice** setting, and you hear a sample of that voice.
      After each corner that was slower than your fastest time through it, the overlay then speaks the
      time lost, the main cause and what to change.
    - The speech plays on Windows' default audio device. A recording has the speech only when OBS
      captures that device.
    - When you select a voice for the first time, the overlay downloads a voice model (366 MB).
    - Tuned for one GT3 car.

## Installation

1. Download the [latest release](https://github.com/antonpodolsky/simoptix/releases/latest) (this includes the signed OpenXR layer).
2. Close OBS and the VR games and apps that use OpenXR, and run the installer.
3. Click **Install all** or install individual parts. Note that the OpenXR layer is required for 
   OpenXR Mirror and the Performance Overlay to work.

To uninstall SimOptix, run the installer and click **Uninstall all**.

## Supported VR headsets and games

### Games
| Game | What works |
|---|---|
| Any VR game, on a Pimax headset | Pimax Mirror |
| Any DX11 OpenXR game | OpenXR Mirror and the Performance Overlay |
| Le Mans Ultimate | Also the G-Meter Overlay, the Coach Overlay and race auto-record |

- Pimax Mirror is tested only in Le Mans Ultimate. OpenXR Mirror and the Performance Overlay are tested in
  two games.
- In some games, OpenXR Mirror shows the car and the track, but not the game's menus.
- In some games, the Performance Overlay can't read the GPU headroom, so its GPU HR cell shows `--`.
- OpenXR Mirror and the Performance Overlay don't work with DX12 or Vulkan games.

### Headsets
| Headset | Sources | Status |
|---|---|---|
| Pimax Dream Air | Pimax Mirror, OpenXR Mirror | Supported |
| Meta Quest 3 | OpenXR Mirror | Supported |
| Other Pimax headsets | Pimax Mirror, OpenXR Mirror | Should work, not tested |
| Other OpenXR headsets | OpenXR Mirror | Should work, not tested |

## Recording in OBS
To record at the source's native resolution, set OBS's canvas and output to the suggested size
(Settings → Video). "Max zoom for native" is the
highest Zoom setting at which the recording stays native. Above it, the image is enlarged, and the
video gets softer.

| Headset | Source | Resolution setting | Left eye image | Suggested canvas | Max zoom for native |
|---|---|---|---|---|---|
| Pimax Dream Air | Pimax Mirror | Render Quality 1.0 | 2508×2084 | 1920×1080 | 1.31 |
| Pimax Dream Air | Pimax Mirror | Render Quality 1.25 | 3134×2604 | 2560×1440 | 1.22 |
| Pimax Dream Air | OpenXR Mirror | Render Quality 1.0 | 5084×4168 | 3840×2160 | 1.32 |
| Meta Quest 3 | OpenXR Mirror | Pixels Per Display Pixel Override 0 (the default) | 2720×2976 | 1920×1080 | 1.37 |
| Meta Quest 3 | OpenXR Mirror | Pixels Per Display Pixel Override 1.5 | 4080×4448 | 2560×1440 | 1.54 |

`vr_mirror\obs_plugin\README.md` ("Recording at the source's
native resolution") has more canvases and zooms.

## SimOptix and EAC

- **Pimax Mirror, the G-Meter Overlay, the Coach Overlay and race auto-record** run in OBS, outside the
  game, and are unaffected by EAC. Pimax Mirror asks Pimax Play for its copy of the game's left eye, a
  signal for each new frame, and the head poses. The G-Meter Overlay, the Coach Overlay, race auto-record
  and, with Debug on, VR Mirror itself read the telemetry that the game publishes for outside tools.
- **OpenXR Mirror and the Performance Overlay** need an API layer that OpenXR loads into each OpenXR game as
  it starts. The layer copies the image of the eye that each OpenXR Mirror source shows. The source's
  Headset Eye setting selects the left eye or the right eye. The layer makes the copy after each frame goes
  to the headset, and only while OBS shows the source. While a Performance Overlay source is shown, the
  layer also times the game's frames on the CPU and the GPU. It passes every OpenXR call on unchanged,
  except that it asks the runtime for one time-conversion extension. The layer's README
  (`vr_mirror\frame_sources\openxr\README.md`) has more details.

**The unsigned OpenXR layer is blocked by EAC.**
- **Unsigned,** the layer is refused by EAC, and online play is disabled as a result.
- **Signed with a code signing certificate Windows trusts,** the layer loads and online is enabled.

## How SimOptix is built

SimOptix's development is AI-assisted, using a strict workflow to ensure code and product quality (read more in `HOW_SIMOPTIX_IS_BUILT.md`).  
Author is a software engineer with over 15 years of experience.

## Contributing

`CONTRIBUTING.md` explains how to build, test and send a change. `.agents\skills\dev\` holds the
rules for the whole repo and the full workflow, written for AI coding agents and people alike, with
what was measured and tried so far. `.agents\skills\code-practices\` and
`.agents\skills\code-style\` hold the rules for the code. `.agents\skills\docs\` holds the rules for
writing the docs. `AGENTS.md` points every coding agent at these skills.

## Licence

```
SimOptix is a set of sim racing tools for capturing stabilized VR footage and overlays.
Copyright (C) 2026 Anton Podolsky

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License along
with this program; if not, see <https://www.gnu.org/licenses/>.
```

Each source file carries the copyright line and `SPDX-License-Identifier: GPL-2.0-or-later`, which
points to this notice. The licence is GPL-2.0-or-later (`LICENSE`), and the OBS plugins build on OBS's
own GPL code. The program that speaks for the Coach Overlay contains Apache-2.0 code. Therefore, that
program as built is under the GPL, version 3 or later (`overlays\speech\LICENSE.txt`).
`THIRD_PARTY_NOTICES.md` lists the third-party code included.
