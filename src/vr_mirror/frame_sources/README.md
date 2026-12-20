# Frame sources

A frame source delivers the game's frames and head poses to VR Mirror. VR Mirror has three:
- `pimax\` reads them through Pimax's software.
- `openxr\` reads them from an OpenXR API layer that OpenXR loads into the game.
- `demo\` plays a recorded lap in their place, for a VR Mirror source's demo.

## Terms

| Term | Meaning |
|---|---|
| mirror app | `simoptix_vr_mirror.exe`, VR Mirror in a desktop window (`src\vr_mirror\mirror_app\`). The e2e tests run it |
| display slot | One of the regular moments at which the headset shows a new image, one per refresh (90 per second at 90 Hz). The game draws each frame for one slot, with the head pose the runtime predicted for that slot |
| PVR | Pimax's own name for its client interface: the client library `libPVRClient64.dll` that Pimax Play installs, and the table of functions it hands out. The project's code that wraps it is named after it |
| client mirror | A feature of the Pimax runtime. It shares a half-size copy of the left eye image the game draws, and a signal for each new frame, with other programs |
| recorded lap | One full lap of the game that a VR Mirror source recorded for its demo. It contains the raw image of the source's eye in each frame, and the head pose that the game drew it with. The demo source plays it in place of the game |

## The sources

| Folder | What |
|---|---|
| `pimax\` | Pimax's client mirror: a half-size copy of the game's left eye, with a signal for every new frame. A PVR session of its own reads it, together with the head poses and the pose Pimax predicted for each display slot. The OBS plugin (SimOptix: Pimax Mirror) and the mirror app run it. Its README says what it does |
| `openxr\` | An API layer that loads into every OpenXR game. It copies the full-size image of each eye that VR Mirror reads. Each copy has the pose that the game drew the frame with, and the moment that the game drew it for. The layer makes the copy after the frame goes to the headset. While the performance overlay reads, the layer also times the game's frames on the CPU and the GPU. Also the reader that hands those frames to the OBS plugin (SimOptix: OpenXR Mirror) and the mirror app. Unsigned, the layer works in LMU only when the game is started without Easy Anti-Cheat. Its README says what it does |
| `demo\` | The newest recorded lap, played in a loop as if a game were drawing it: each frame at its moment in the lap, with the head pose it was drawn with. The OBS plugin runs it for a VR Mirror source's demo. Its README says what it does |

Only the API layer goes into the game. OpenXR's own mechanism for API layers loads it.
