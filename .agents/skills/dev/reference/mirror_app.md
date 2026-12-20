# The mirror app: building it, and its use in the tests

Terms: `reference\terms.md`. What the app is, its settings and its files:
`src\vr_mirror\mirror_app\README.md`.

## Build

Build the `mirror_app` target (`tools\build\build.ps1 -Target mirror_app`, the dev skill's
step 3).
- It builds the window host together with the Pimax and OpenXR frame sources' readers and the core,
  and embeds `src\vr_mirror\core\pipeline\5_warp\warp.hlsli` into the exe.
- The `mirror_app_dev` target builds a second copy, `simoptix_vr_mirror_dev.exe`. Use that while
  `simoptix_vr_mirror.exe` runs, because Windows holds an exe while it runs. A build of all parts
  does not build it.

## In the tests

For each scenario, the e2e runner:
1. copies the built exe next to the fake runtime
2. writes its ini: the scenario's `smoothing`, `zoom`, `drawn_pose` and window size
3. sets `SIMOPTIX_VR_MIRROR_TRACE` (the frame trace the runner grades) and
   `SIMOPTIX_VR_MIRROR_SERVER_EXE` (the fake's process name)

The pipeline's observer writes the trace in the OBS plugin's columns
(`src\vr_mirror\core\pipeline\observer\README.md`), and the runner reads them by name. In older builds the
mirror app had columns of its own, with the frame's lag (`warped_slot`, `decided_lag`) and the cockpit
correction (`corr_*`).

The app draws once per game frame. Drawing on its own clock, like the OBS plugin, was tried and
dropped (`findings\e2e.md`, "Drawing on ticks").
