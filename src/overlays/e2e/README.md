# Overlays: end-to-end tests

The performance overlay test in this folder runs the real, built Overlays plugin in a private copy of
OBS, with fake OpenXR games, and checks the numbers that the Performance Overlay shows.

## Terms

| Term | Meaning |
|---|---|
| headroom | The part of a frame's time budget left on the CPU or the GPU: 100 × (budget − time) / budget, in percent, where the budget is one frame's time at the target rate. Negative when a frame takes longer than its budget |
| CPU HR, GPU HR | The CPU headroom and the GPU headroom, as the overlay labels them |

## The performance overlay test

`bin\performance_e2e.exe` checks the Performance Overlay (`src\overlays\README.md`, "Performance Overlay")
end to end. OBS has only this overlay in its scene, at 4 times its size, and records it. The fake games
are `fake_openxr.exe` (`src\vr_mirror\e2e\README.md`, "How it works" and "Files"). They run the layer's own
frame timing, so the numbers go the same way as in a real game: the layer, the shared memory
(`src\shared\performance\`), the plugin and OBS's image. After the run, the test decodes the recording and
reads the digits in each cell. It compares each digit with the digits 0 to 9 that the overlays' text code
draws (`src\shared\text_raster.*`).

| Test | What runs | Checks |
|---|---|---|
| `PerformanceOverlayTest.ShouldShowOnlyNewerGame_WhenTwoGamesRun` | Two fake games, an older one and a newer one (below) | The overlay shows the numbers of the game that started last, and only those |
| `PerformanceOverlayTest.ShouldShowNoNumbers_AfterGameCloses` | One fake game, which closes 5 s after the overlay first reads its frame times. OBS records for 4 s more | The overlay shows the game's numbers, and `--` in each cell at the end |

**The test with two games.** The older game starts first, and also closes first. The two games differ in these
settings:

| Game | Runs at | CPU time of a frame | Draws | The overlay must show |
|---|---|---|---|---|
| Older | 120 Hz | 3 ms | A scene, so the layer knows the GPU time | 120 FPS, a GPU HR from 0 to 100%, and 64% CPU HR |
| Newer | 45.25 Hz | 13 ms | No scene | 45 FPS, `--` as the GPU HR, and 41% CPU HR |

The FPS may differ by 3, and the CPU HR by 5 percentage points. The run has these steps:

1. The older game starts, and then OBS with the overlay.
2. 5 s after the overlay first reads the older game's frame times, the newer game starts.
3. 6 s later, the older game closes.
4. 6 s later, the newer game closes. OBS records for 4 s more.

The test checks that:
- the overlay shows the older game's numbers, and then the newer game's
- the older game's numbers do not come back after the newer game starts
- the overlay changes to the newer game's numbers in 2.5 s or less
- the overlay then shows only the newer game's numbers, also while the older game closes
- the overlay shows the newer game's numbers for at least that game's run time minus 5 s. The 5 s allow for
  the game's start and its end.

The rates make an error visible. If both games wrote their frame times, the overlay would show the
times of the game that wrote last. At 120 Hz, that is the older game most of the time.

**To run the tests,** install OBS, and build all parts. Close OBS, LMU, and the other VR games and apps
that use OpenXR. Then run this command from the repo's root:

```
ctest --test-dir build -L performance --output-on-failure
```

The tests take about a minute. The first time that a test runs OBS, the test takes longer, because it
copies OBS (466 MB) into `src\shared\e2e\out\obs_portable\`. Later tests and runs use the same copy. Each
test's files are in `out\performance\<test>\`: OBS's recording, OBS's log and the fake games' logs.

## Files

| Folder or file | What |
|---|---|
| `CMakeLists.txt` | Builds the performance overlay test into `bin\` (the `performance_e2e` target) |
| `performance_e2e\performance_test.cpp` | The tests, with the games' settings |
| `performance_e2e\performance_fixture.*` | Runs OBS and the games for a test |
| `performance_e2e\performance_run.h` | A game's settings, and what a run leaves |
| `performance_e2e\performance_expect.*` | Checks a run: the `Expect` functions |
| `performance_e2e\performance_readings.*` | Reads the overlay's numbers from the images of the recording |
| `performance_e2e\performance_recording.*` | Decodes the recording |

The test program's `main`, and the code that runs the private copy of OBS and the fake games, are in
`src\shared\e2e\`, because VR Mirror's tests use them too (`src\vr_mirror\e2e\README.md`, "Files").
