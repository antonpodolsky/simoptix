# Overlays: end-to-end tests

The performance overlay test in this folder runs the real, built Overlays plugin in a private copy of
OBS, with two fake OpenXR games, and checks the numbers that the Performance Overlay shows.

## Terms

| Term | Meaning |
|---|---|
| older game | The fake game that starts first. It also closes first |
| newer game | The fake game that starts while the older game runs. Its OpenXR session is then the last one that started, so the layer's shared memory belongs to it |
| CPU HR, GPU HR | The CPU headroom and the GPU headroom (`overlays\README.md`, "Terms"), as the overlay labels them |

## The performance overlay test

`bin\performance_e2e.exe` checks the Performance Overlay (`overlays\README.md`, "Performance Overlay")
end to end, in one GoogleTest test: `PerformanceOverlayTest.ShouldShowOnlyNewerGame_WhenTwoGamesRun`.
OBS has only this overlay in its scene, at 4 times its size, and records it. The fake games
are `fake_openxr.exe` (`vr_mirror\e2e\README.md`, "How it works"). They run the layer's own frame
timing, so the numbers go the same way as in a real game: the layer, the shared memory
(`shared\performance\`), the plugin and OBS's image.

| Game | Runs at | CPU time of a frame | Draws | The overlay must show |
|---|---|---|---|---|
| Older | 120 Hz | 3 ms | A scene, so the layer knows the GPU time | 120 FPS, a GPU HR from 0 to 100%, and 64% CPU HR |
| Newer | 45.25 Hz | 13 ms | No scene | 45 FPS, `--` as the GPU HR, and 41% CPU HR |

The FPS may differ by 3, and the CPU HR by 5%.

1. The older game starts, and then OBS with the overlay.
2. 5 s after the overlay read the older game, the newer game starts.
3. 6 s later, the older game closes.
4. 6 s later, the newer game closes. OBS records for 4 s more.

After the run, the test decodes the recording and reads the digits in each cell. It compares each digit
with the digits 0 to 9 that the overlays' text code draws (`shared\text_raster.*`). It checks that:
- the overlay shows the older game's numbers, and then the newer game's
- the older game's numbers do not come back after the newer game starts
- the overlay changes to the newer game's numbers in 2.5 s or less
- the overlay then shows only the newer game's numbers until that game closes, also while the older
  game closes
- at the end, each cell shows `--`

The rates make an error visible. If both games wrote their frame times, the overlay would show the
times of the game that wrote last. At 120 Hz, that is the older game most of the time.

The test needs OBS installed. Build all parts, and close OBS, LMU, and the other VR games and apps that
use OpenXR. Then run this command from the repo's root:

```
ctest --test-dir build -L performance --output-on-failure
```

A run takes about half a minute. The first run of any test that runs OBS takes longer, because it
copies OBS (466 MB) into `shared\e2e\out\obs_portable\`. The test's files are in
`out\performance\<test>\`: OBS's recording, OBS's log and the fake games' logs.

## Files

| Folder or file | What |
|---|---|
| `CMakeLists.txt` | Builds the performance overlay test into `bin\` (the `performance_e2e` target) |
| `performance_e2e\performance_test.cpp` | The test, with the two games' settings |
| `performance_e2e\performance_fixture.*` | Runs OBS and the two games for the test |
| `performance_e2e\performance_run.h` | A game's settings, and what a run leaves |
| `performance_e2e\performance_expect.*` | Checks a run: the `Expect` functions |
| `performance_e2e\drawn_readings.*` | Reads the overlay's numbers from the recording |

The code that makes and runs the private copy of OBS is in `shared\e2e\` (`private_obs.*`), as is the
test program's `main` (`obs_test_main.cpp`), because VR Mirror's tests that run OBS use it too
(`vr_mirror\e2e\README.md`, "The local files test").
