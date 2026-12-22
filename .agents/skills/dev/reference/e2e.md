# Running and extending the e2e suite

Terms: `reference\terms.md`. What the suite is, its scenarios and what it checks:
`src\vr_mirror\e2e\README.md`. The numbers to compare a run with: `reference\e2e_results.md`. What was
found with the suite: `findings\e2e.md`. The Overlays plugin's tests: `src\overlays\e2e\README.md`.

## The tests in CTest

Each C++ test is a GoogleTest test (`third_party\googletest\`), and CTest runs them. CTest comes with
CMake (`reference\build.md`, "What you need"). The hooks' tests are pytest tests
(`reference\hooks.md`).

After the build links a test program, it runs the program with `--gtest_list_tests`, and adds each
test that the program lists to CTest's files in `build\` (`gtest_discover_tests`). When the program no
longer has a test that CTest still lists, that test fails. Each test has its program's label:

| Label | Program | Tests | What the tests need |
|---|---|---|---|
| `e2e` | `e2e_runner` | One for each scenario | An idle PC for about 11 minutes ("Running the suite", below) |
| `local_files` | `local_files_e2e` | Nineteen | OBS, LMU, and the VR games and apps that use OpenXR closed ("The local files test", below). The five full telemetry tests and the corner reference test also need LMU's headers on the PC that builds the fake LMU |
| `performance` | `performance_e2e` | Two | OBS, LMU, and the VR games and apps that use OpenXR closed ("The performance overlay test", below) |
| `auto_sync` | `auto_sync_e2e` | Two | The menu cut and the speakers (`src\vr_mirror\e2e\README.md`, "The auto sync test") |
| `coach_obs` | `coach_e2e` | Two | The speakers, and the voice model, which the speech test downloads. OBS, LMU, and the VR games and apps that use OpenXR must be closed ("The coach test", below). The coach test also needs LMU's headers on the PC that builds the fake LMU |
| `coach_scripts` | `coach_scripts` | Twenty-six | The voice words test needs the voice model that the speech test downloads. The others need nothing ("The coach test", below) |
| `speech` | `speech_e2e` | Twenty-three | The speakers, and OBS closed. The first run needs an internet connection ("The speech test", below) |
| `openxr_check` | `openxr_check` | One | A headset and its OpenXR runtime (`reference\openxr.md`) |
| `pipeline_output` | `pipeline_output` | One | Nothing. The Pipeline output check on GitHub runs it ("Every output: `--golden` and the refactor guard", below) |
| `layout_check` | `pvr_layout_check` | One | Pimax's SDK on the PC that builds the program (`reference\build.md`, "What to build, and the tests at the end") |

Run these commands from the repo's root. To list the tests that have a label:

```
ctest --test-dir build -N -L e2e
```

To run the tests that have a label, and see each failed test's output:

```
ctest --test-dir build -L local_files --output-on-failure
```

- `-R` with a part of a name, in place of `-L`, selects the tests whose names contain it. `-V` shows
  each test's output.
- `ctest` without `-L` or `-R` runs every test, also the e2e suite's tests and the OpenXR check
  program's test.
- These tests show as not run ("Skipped") when the PC does not have what they need, and their output
  states what is missing:
  - the OpenXR check program's test, without an OpenXR loader, a runtime or a headset
  - the auto sync tests, without the menu cut
  - the full telemetry tests, the corner reference test and the coach test, without the fake LMU (the
    build needs LMU's headers to make the fake LMU)
  - the layout check, without Pimax's SDK
- The other tests fail when the PC does not have what they need, for example OBS or the built mirror
  app.
- Each test writes its result as JUnit XML into `build\test_results\<label>\`: a file for each test,
  with each failure and its message. The e2e suite's tests also write each measure into it
  ("Running the suite", below).
- These tests run alone: the e2e suite's tests, the auto sync tests, the performance overlay tests, the
  speech tests and the OpenXR check program's test. CTest starts no other test while one of them runs,
  because they measure timing, play sound or use the headset.
- Of the OpenXR tests and the tests that run OBS, CTest starts only one at a time (below).

**One OpenXR test at a time on the PC.** An OpenXR test is a test that runs a fake OpenXR game, the
OpenXR check program, or OBS with an OpenXR Mirror source. All of these use the OpenXR layer's shared
memory, which belongs to the game whose session started last. So if two OpenXR tests ran at the same
time, for example in two worktrees, one of them would get the other one's frames. One test can run two
fake games, as `openxr_two_games` and one of the performance overlay tests do.

CTest knows only the tests of its own build. So each OpenXR test first takes the OpenXR test lock, a
named Windows mutex (`src\shared\e2e\openxr_test_lock.*`). It takes the lock before it starts
a program (the mirror app, OBS or a fake OpenXR game) and before its first OpenXR call. A fake OpenXR
game that the test starts does not take the lock again: it finds that its test holds the lock. The
coach test and the voice sample test take the lock too, because only one test may run OBS at a time. The
lock is in the Windows session's `Local` namespace, so all of the user's worktrees in that session share
it.

When a second test that takes the lock starts while another test holds it, the second test starts no
program, writes this line and fails:

```
another OpenXR test (with a fake OpenXR game, the OpenXR check program or an OpenXR Mirror source) runs on this PC: only one at a time
```

Five tests first check that OBS and LMU are closed: the local files test, the auto sync test, the
performance overlay test, the coach test and the voice sample test. When the test that holds the lock runs
OBS, these five fail with `close OBS and LMU first` instead.

**A test program without CTest.** You can also run a test program without CTest, for example
`src\vr_mirror\e2e\bin\local_files_e2e.exe`. GoogleTest's options select the tests: `--gtest_list_tests`
lists them, `--gtest_filter=<pattern>` runs only those that match, and `--gtest_output=xml:<file>`
writes the JUnit XML. A program's own options, for example the e2e runner's (below), work only
this way. CTest starts the programs without them.

### Writing a test

The tests are end-to-end tests, each in the `e2e\` folder of the plugin that it tests (`SKILL.md`,
"Tests"). The code-style skill ("Tests") describes how a test looks: its name, its body, the files and
the `Expect` functions.

- A new test is a `TEST`, `TEST_F` or `TEST_P` of GoogleTest, in a `_test.cpp` file of its part's
  program.
- A new scenario of the e2e suite is a test in `pimax_scenarios_test.cpp` or
  `openxr_scenarios_test.cpp` (`src\vr_mirror\e2e\runner\`). Its body has the scenario's settings and all
  of its limits. A measure without a limit cannot fail a run by itself: the test only reports it, or
  compares its value at Look-ahead with its value at Instant. The runs' files go into
  `out\<name>\` and `out\<name>_lookahead\`, where `<name>` is the scenario's `name`. Add the scenario to
  the table in `src\vr_mirror\e2e\README.md` ("Scenarios").
- The `CMakeLists.txt` of a new test program calls
  `simoptix_gtest(<target> LABEL <label> TIMEOUT <seconds>)` (`tools\build\simoptix.cmake`). Add
  `PROPERTIES RUN_SERIAL TRUE` to the call when the test measures timing, and
  `RESOURCE_LOCK simoptix_openxr_test_lock` when it is an OpenXR test or runs OBS.
- The program's `main` calls `testing::InitGoogleTest`, reads the program's own options, and
  returns `RUN_ALL_TESTS()`. While GoogleTest lists the tests, `main` starts nothing else. A program
  without options of its own compiles GoogleTest's `main` instead
  (`third_party\googletest\googletest\src\gtest_main.cc`).
- Check with GoogleTest's assertions: `EXPECT_*` when the test can go on after a failure, `ASSERT_*`
  when it cannot. Each message states what failed, with the values. A test has no failure counter, no
  PASS or FAIL lines and no exit code of its own.
- Record each measured value with `RecordProperty`, so that the JUnit XML keeps it.
- A test that needs a headset, a recording or an SDK that most contributors don't have calls
  `GTEST_SKIP()` with the reason when it is missing. When something else is missing, for example the
  built mirror app or OBS, the test fails. Make this check in the test or in `SetUp`, not in
  `SetUpTestSuite`. GoogleTest marks the tests as skipped after a failure in `SetUpTestSuite`, so
  CTest shows a real failure as not run.
- An OpenXR test, or a test that runs OBS, calls `TakeOpenXrTestLock()` before it starts its first
  program (the mirror app, OBS or a fake OpenXR game) or makes its first OpenXR call ("One OpenXR test at
  a time on the PC", above). When the function returns `false`, the test fails with the reason that the
  function writes into its `error` parameter. A test that runs OBS with the layer's frames calls
  `ClaimOpenXrLayer()` instead (`src\shared\e2e\test_requirements.h`), which also fails while a game in VR
  publishes frames.
- A fake OpenXR game calls `TakeOpenXrTestLock()` at its start. When a test started the game, the
  function finds that the test already holds the lock. When you start the game by hand, the function
  takes the lock.

## Running the suite

The runner tests whatever `src\vr_mirror\mirror_app\simoptix_vr_mirror.exe` currently is. A build of
all parts (`tools\build\build.ps1`, `reference\build.md`) builds the mirror app and the e2e
targets. To build only the runner, the programs that it runs and `pipeline_replay`:

```
powershell -NoProfile -ExecutionPolicy Bypass -File tools\build\build.ps1 -Target e2e_runner,pipeline_replay
```

The `e2e_runner` target also builds the mirror app, the fake runtime (`libPVRClient64.dll`) and the
fake OpenXR game (`fake_openxr.exe`). They go to `src\vr_mirror\e2e\bin\`, with `e2e_runner.exe` and
`pipeline_replay.exe`. The mirror app stays in `src\vr_mirror\mirror_app\`.

To run the suite, from the repo's root:

```
ctest --test-dir build -L e2e --output-on-failure
```

Each scenario is one test. The table in `src\vr_mirror\e2e\README.md` ("Scenarios") lists the scenarios
and their tests. The test runs the scenario at Instant, then at Look-ahead, and then compares
Look-ahead with Instant. It fails in these cases:
- A run could not start or measure.
- A measure is outside the scenario's limits.
- Look-ahead makes a measure worse than Instant by more than the comparison allows
  (`src\vr_mirror\e2e\README.md`, "Smoothing compared with Instant").

The test's JUnit XML holds each measure of each run, as `<smoothing>: <measure>`, and the allowed value of
each compared measure, as `Look-ahead compared with Instant: <measure>: allowed`.

- Each scenario opens a small window (320×180) on top of everything, for about 15 s.
- With every scenario at both smoothings, that is 44 runs, which take about 11 minutes.
- Before the runs, close LMU, the other VR games and apps that use OpenXR, and the mirror app. For
  consistent timing, also close Pimax Play and other heavy apps. Don't use the PC meanwhile.
- A run stopped midway (Ctrl+C, or its window closed) ends the mirror app and the fake game it started
  too. When a test that runs OBS is stopped midway, OBS and its fake games end too.
- Never leave a shell's working directory in `src\vr_mirror\e2e\out\<scenario>\`. The runner deletes
  this folder before the scenario runs. Windows cannot delete a shell's working directory, so the
  scenario's test fails.
- Run one OpenXR test at a time on the PC ("One OpenXR test at a time on the PC", above).
- The runner warns, at the start, about programs that disturb the OpenXR scenarios. Close them before
  you run these scenarios.
  - OBS or the mirror app: the OpenXR source of each would read the fake frames too and miss some
    (`reference\e2e_results.md`, run 10).
  - A game in VR with the layer: it uses the same shared memory as the fake game.

Without CTest, the runner runs all the scenarios in one program:

```
src\vr_mirror\e2e\bin\e2e_runner.exe
```

To run some scenarios only, use `--gtest_filter` with patterns of their tests' names. A `:` separates two
patterns. For example, `--gtest_filter=*HeadIsStill:*BlackBorders*` runs `head_still` and the three black
borders scenarios. The options in this table also work only without CTest:

| Option | What it does |
|---|---|
| `--tool <exe>` | Tests another build, for example `simoptix_vr_mirror_dev.exe` (the `mirror_app_dev` target) while `simoptix_vr_mirror.exe` runs |
| `--set key=value` | Sets a mirror app setting for every scenario (`--set zoom=1.3`), with the keys of its ini (`src\vr_mirror\mirror_app\README.md`, "Settings"). A scenario's own settings take precedence |
| `--fake key=value` | Sets a fake runtime setting for every scenario (`--fake drawn_fov=0.96`, "Tuning the fake", below). It takes precedence over the scenario's own |
| `--output WxH` | Sets the window size for every scenario. The default is 320x180: small, and it reads the same as larger windows (`reference\e2e_results.md`, "Window size") |
| `--background` | Stops keeping the window on top |
| `--gtest_list_tests` | Lists the scenarios' tests |

For each scenario, `out\<scenario>\` keeps:
- `track.csv` (synthetic scenarios: the seen, intended and eye direction per frame)
- `tool_frames.csv`, `captures.csv`, `tool.log`, `fake.log` and `scenario.cfg`

The mirror app logs every stage's numbers every 10 s while it runs, like the OBS plugin, in
`out\<scenario>\tool.log`. An example is the slot check's "game behind: X frames rendered for an
earlier slot ..., Y frames judged by image".

## The local files test

What it runs and checks: `src\vr_mirror\e2e\README.md`, "The local files test".

1. Build all parts (`tools\build\build.ps1`), or only the `local_files_e2e` target, which also
   builds the programs that the test runs: both plugins, the OpenXR layer, the e2e fakes and, when
   the build finds LMU's headers, the fake LMU. The test runs the DLLs that the build wrote into
   their `bin\` folders.
2. Close OBS, LMU, and the other VR games and apps that use OpenXR. Each test fails while OBS or LMU
   runs, because it would share the plugins' memory with the OBS that the test starts. Each test with
   an OpenXR source also fails while the layer publishes the frames of a game in VR, because the source
   would read them. The full telemetry tests also fail while another fake LMU runs.
3. Run the tests:

   ```
   ctest --test-dir build -L local_files --output-on-failure
   ```

   The first time that a test runs OBS, the test takes longer, because it copies the installed OBS
   (466 MB) into `src\shared\e2e\out\obs_portable\`. Later tests and runs use the same copy. To use
   another OBS folder, delete the copy, and set `OBS_DIR` to that folder.
4. Each test's files are in `src\vr_mirror\e2e\out\local_files\<test>\`: the test `%LOCALAPPDATA%` (the
   folder `appdata`), OBS's log (`obs.log`) and the fakes' logs.

A change to a kind of file, or a new kind, gets a test (`local_files_test.cpp`) or an expectation
(`local_files_expect.*`, `full_telemetry_expect.*` for the full telemetry, or
`corner_reference_expect.*` for the corner reference) that fails on the build before the change.

## The coach test

What it runs and checks: `src\overlays\e2e\README.md`, "The coach test".

1. Build all parts (`tools\build\build.ps1`), or only `coach_e2e`. Its target also builds both
   plugins, the speech program and, when the build finds LMU's headers, the fake LMU.
2. Close OBS, LMU, and the other VR games and apps that use OpenXR, as for the local files test.
3. If `src\overlays\e2e\out\kokoro_v1_0\model.onnx` is not there, run the speech test (below) first. It
   downloads the voice model, which the coach test and the voice sample test need.
4. Run the coach test. The same command runs the voice sample test (`src\overlays\e2e\README.md`, "The voice
   sample test"). Together they take about 5 minutes, and the speakers play one voice line and 6 voice
   samples:

   ```
   ctest --test-dir build -L coach_obs --output-on-failure
   ```

5. The coach test's files are in `src\overlays\e2e\out\coach\`: the test `%LOCALAPPDATA%` (the folder
   `appdata`, with the corner reference's file) and OBS's log (`obs.log`). The voice sample test's
   files are in `src\overlays\e2e\out\voice_sample\`.

Run the coach scripts test while you write a corner script, and at the end of a change to the corner
analysis, the lap distance, the corner reference, the Coach Overlay or the fake LMU. It needs no OBS and
no fake LMU, and it takes less than a second (`src\overlays\e2e\README.md`, "The coach scripts test"). Its
label also has the voice words test, which needs the voice model:

```
ctest --test-dir build -L coach_scripts --output-on-failure
```

## The performance overlay test

What it runs and checks: `src\overlays\e2e\README.md`, "The performance overlay test".

1. Build all parts (`tools\build\build.ps1`), or only the `performance_e2e` target, which also builds
   both plugins and the fake OpenXR game.
2. Close OBS, LMU, and the other VR games and apps that use OpenXR. Each test fails while OBS or
   LMU runs, or while the layer publishes the frames of a game in VR.
3. Run the tests. `-V` shows each change of the overlay's numbers, with the time in the recording:

   ```
   ctest --test-dir build -L performance -V
   ```

4. Each test's files are in `src\overlays\e2e\out\performance\<test>\`: OBS's recording of the overlay (the
   folder `recording`), OBS's log (`obs.log`) and the fake games' logs (the folders
   `older` and `newer`, or `game` in the test with one game).

A `?` in a printed number is a digit that the test could not read. Open the recording to see it.

## The speech test

What it runs and checks: `src\overlays\e2e\README.md`, "The speech test".

1. Build all parts (`tools\build\build.ps1`), or only the `speech_e2e` target, which also builds the
   speech program.
2. Close OBS. Its Coach Overlay can run the speech program, and each test fails while a speech program
   already runs.
3. Run the tests. They take about 2 minutes, and the speakers play their lines:

   ```
   ctest --test-dir build -L speech --output-on-failure
   ```

   The first test that runs downloads the voice model (366 MB) into `src\overlays\e2e\out\kokoro_v1_0\`.
   The model stays there for later runs.

The time to the first sound depends on the PC and on the programs that run. The JUnit XML of the test
`ShouldStartSpeakingQuickly_OnAverage` has it. Compare it with `findings\overlays.md`, "The Coach
Overlay's voice".

## The pipeline replay

`pipeline_replay` runs core's frame pipeline offline. `src\vr_mirror\core\pipeline\pipeline_builder.cpp`
builds the pipeline for each run's settings, and the run needs no mirror app, fake runtime or GPU. It is
deterministic.

**Its inputs.** Four of the five replays (all but `late_frame_same_slot`), and synthetic motion.
- In the replays, each frame is drawn with its true slot's pose, as the slot check would find it at
  best (`replay_drawn_pose.h`).
- The synthetic motions are `edge_test+heartbeat` and `racing+heartbeat`, with exact pose predictions,
  about 3% dropped frames and a few unsynced ones.
- Poses and predictions are fed to core's pose history in time order, up to the moment a host draws, as
  the mirror app does live.
- `--replays DIR` reads the replays from another folder.

### One stage on real inputs: `--stage drawn_pose`

```
src\vr_mirror\e2e\bin\pipeline_replay.exe --stage drawn_pose replay\<name>.csv [--show FIRST-LAST] [--dump FILE] [--delays A,B,...] [--drawn_pose K]
```

It replays only the drawn pose stage, on a replay's real thumbnails, slots and pose predictions. The
stage is the slot check (`src\vr_mirror\core\pipeline\2_drawn_pose`), or another one with
`--drawn_pose K`.
- It scores the stage's poses against the true ones. A pose is wrong when it is more than 0.01° off.
- It scores the poses separately for each way a host asks for them:
  - the mirror app at Instant (the previous frame's decision)
  - the OBS plugin at Instant (the frame's own decision)
  - in hindsight, half a second later (Look-ahead) and a second later. `--delays` sets other
    delays.
- `--show` prints the evidence per frame. `--dump` writes it all, for trying decision rules offline.
- It takes about a second. Use it to find out why a replay fails, and to try changes to the slot check.
  The e2e suite still decides.

In older builds this was a program of its own, `lag_sim`, then `--stage frame_matching`, then
`--stage picture_pose`. `findings\e2e.md` calls it `lag_sim`. In its first form it scored lags, with
the same numbers.

### The whole pipeline: `--pipeline`

```
src\vr_mirror\e2e\bin\pipeline_replay.exe --pipeline [--smoothing instant --drawn_pose cockpit ...] [--zoom 1.2] [--strength 1.5] [--ticks 60] [--input NAME ...] [--replay FILE ...] [--eye L,R,U,D] [--dump FILE]
```

It runs the whole pipeline with any mix of stages. The settings' configuration (Look-ahead, the slot
check) applies, with any stage replaced by its flag, named after the config's field and value:

| Flag | Values |
|---|---|
| `--arrival_timing` | `grid`, `reported` |
| `--drawn_pose` | `slot_check`, `arrival_slot`, `cockpit`, `reported` |
| `--frame_picker` | `fixed_delay`, `newest_frame`, `held_frame` |
| `--smoothing` | `instant`, `lookahead` |
| `--warp` | `rotation` |
| `--observer` | `none`, `stamp_trace` |

- `--zoom Z` sets the zoom, and `--strength S` the smoothing's strength (1 by default).
- The run draws as the mirror app's window, or with `--ticks HZ` as the OBS plugin's ticks, with the
  frames picked by the frame picker.
- It runs over the replays and motions. `--input NAME` picks some.
- `--replay FILE` runs the pipeline over the replay in FILE instead of the fixed inputs, and names the
  input after the file. Use it more than once for more replays. Run a replay exported from an OpenXR
  session with `--arrival_timing reported --drawn_pose reported`, because the OpenXR source uses
  those two stages (`reference\recording_analysis.md`, "A real moment through the pipeline").
- `--eye L,R,U,D` sets the game's field of view, in degrees from straight ahead. The OpenXR layer's
  log writes these four angles after `fov` in its `view 0` line, and their signs are ignored. The eye
  that this sets isn't turned against the head. Without `--eye`, the run uses the eye that the e2e
  fake runtime reports.
- `--dump FILE` writes a CSV file with one line for each output frame of the pipeline. The comment on
  `DumpOutput` in `runs_pipeline.cpp` lists its columns.
- The slot check and the cockpit correction receive the poses of the replays' true slots
  (`arrival_slot`: the slot each frame arrived for). To replay them on the real thumbnails, use
  `--stage drawn_pose`.

It scores each input from the pipeline's numbers alone (`scores.*`). Lower is better in every measure:

| Measure | What it counts |
|---|---|
| black | Outputs where a corner of the window, warped as `warp.hlsli` does, falls outside the shown image |
| lag | How far the view's look direction trails the image's, p99 and max |
| jitter still, jitter small | What is left of the view's direction after a local quadratic fit over ±50 ms (as e2e measures it), rms, while the image turns under 5°/s and at 5–30°/s |
| edge limit | Outputs where the smoothing's last resort stopped the view at an edge of the shown image. In older builds it was the clamp after the smoothing, against the followed image only |
| planned | Outputs where the planning pulled the path in |
| wrong pose | Outputs warped from a pose more than 0.01° off the one the frame was really drawn with (the replays' true lags, and the motions' exact predictions) |

The baseline of these scores is in `reference\e2e_results.md`, "Stage replay baseline". The whole run
takes about 10 seconds.

### Every output: `--golden` and the refactor guard

```
src\vr_mirror\e2e\bin\pipeline_replay.exe --golden out\pipeline_replay\golden_new.txt
```

It writes every output of the pipeline, each float exactly in hex: the 28 numbers of the warp, the head
pose, the view and image pose, and the edge counters. It runs over a fixed matrix:
- the six inputs, at Instant and Look-ahead, and at zoom 1.2 and 1.5
- drawn as the mirror app's window (at arrival, or held for the look-ahead delay), and as the OBS
  plugin's 60 Hz ticks (each tick's own moment, with an older frame standing in as the image, which e2e
  never sees)
- then single runs with stabilization switched off and on
- then strength 0, nothing smoothed, at zoom 1.2: on `queued_late_frames`, whose ticks show an older
  image standing in, and on `edge_test+heartbeat`, whose fast turns reach the image's edges, at both
  smoothings and as both hosts

That is 60 runs and about 29 MB.

**Refactor guard.** A change that must not change behaviour (moving code, splitting the pipeline into
stages) must reproduce the build before it byte for byte. Write `golden_main.txt` with that build, then
compare the two golden files:

```
python -I src\vr_mirror\e2e\pipeline_replay\golden_compare.py out\pipeline_replay\golden_main.txt out\pipeline_replay\golden_new.txt
```

It lists each run that changed, is new or is gone, and exits with 1 when the files differ. A difference
is a behaviour change until shown otherwise. The e2e suite still decides at the end.

**The expected output.** `src\vr_mirror\e2e\pipeline_replay\golden_expected.txt` holds the SHA-256 of each
run of the golden file, as GitHub's runners build `pipeline_replay`. The Pipeline output test (label
`pipeline_output`, "The tests in CTest", above) compares the build's golden file with it. The
Pipeline output check on GitHub runs this test:

```
ctest --test-dir build -L pipeline_output --output-on-failure
```

- The test writes the golden file into `src\vr_mirror\e2e\out\pipeline_output\golden.txt`, the same
  file that `pipeline_replay --golden` writes.
- It fails on each run whose SHA-256 differs from `golden_expected.txt`, and on each run that is new
  or gone.
- When it fails, it also writes the `golden_expected.txt` of this output into the same folder.

A golden file that a different compiler builds can differ from `golden_expected.txt` in the last
bits of some values, with no change in the code. Visual Studio 2019's build was different in 18 of
52 runs at `75fa29e`, and the largest difference was 8.6e-7. At `14b5bcd`, it was different in 22
of 60 runs. So the test can fail on a local
build. Locally, compare with the build before instead, as above. When to change the file:
`SKILL.md`, "Tests", "The pipeline's expected output".

When the Pipeline output check fails on GitHub, its run uploads
`src\vr_mirror\e2e\out\pipeline_output\`: the golden file, and the `golden_expected.txt` of that output.
When the change is meant, commit that `golden_expected.txt` with it. To read what changed, compare a
local build's golden file with the golden file of the build before it, as above. The uploaded
golden file comes from another compiler than a local one, so a comparison of the two also shows the
rounding.

### Stage 1 and stage 3 over OBS traces

```
src\vr_mirror\e2e\bin\pipeline_replay.exe --stage arrival_timing [--arrival_timing K] [--trace TICKS PIMAX ...]
```

It runs the arrival timing alone over the traces' frame arrivals. It reports the noise it removes, how
far the de-jittered arrivals' spacing stays off the display grid, and how often its slot agrees with the
one the plugin recorded.
- The grid on the shorter of the two traces in the data folder's late frames after drops (its trace folder):
  0.487 ms rms removed, 0.031 ms off the grid against the plugin's 0.026, 100% agreement.
- On the longer one: 0.708 ms, 0.065 against 0.062, 99.99%.
- The small differences come from the plugin's session restarts, which the run doesn't see.

```
src\vr_mirror\e2e\bin\pipeline_replay.exe --stage frame_picker [--frame_picker K] [--trace TICKS FRAMES ...]
```

It runs the frame picker as the OBS plugin does: the fixed delay, unless `--frame_picker` selects another.
- **Its inputs:** OBS frame traces, each an `_ticks.csv` with its `_pimax.csv` or `_openxr.csv` (the
  ticks and the frame arrivals), synthetic frames from a 90 Hz headset with OBS at 50, 59.94, 60, 90 and 144 fps, and
  from a 144 Hz headset with OBS at 60 fps. So OBS ticks slower than the headset in four runs, at its
  rate in one and faster in one. Each set runs twice: with the ticks moved by up to 0.25 ms either
  way, a stress test, and on the exact grid, as OBS schedules them. The two runs of a pair have the
  same frames. The traces are in the data folder's late frames after drops (its trace folder).
- **An OpenXR trace** holds no de-jittered arrivals, so the source's arrival timing runs again over
  its frames, restarting where the layer's frame numbers start again (a new game session). A first
  line per trace says how far that lands from the plugin's own, over the frames its ticks showed.
  The traces hold no copy times: copies take the synthetic runs' times.
- **In the synthetic runs** the smoothing changes mid-run, copies finish after a seeded random 1–3 ms
  (5% of them after 5–30 ms), and the store is resized as the picker asks, as the plugin's ring is:
  at the next copy, keeping its frames when it grows.
- **Each input runs three ways:** the frames copied as they arrive (the Pimax source), each held
  until the next one arrives and then copied (a reference for what holding costs), and only the
  frames the forecast says a tick shows copied, while the picker's record asks for that (the OpenXR
  source): the frames it can decide on at arrival are copied at once, and the others are held until
  the next one. A held frame with no next one within two display periods is copied then. For the
  second and third ways, the first line of a run shows the way's name. With an OpenXR trace, a copy
  begun after the layer wrote the frame's image over (its texture's frame three on ended, by the F
  rows) fails, and the second line counts those.
- **It prints** the picks by kind per run and the delay it fixed, how far each tick's moment trails the
  shown image's slot (median), and the largest jump of the moments apart from the ticks' own step
  (without a smoothing change).
- **Of the repeats, it counts those with a newer frame due** by the tick: a late copy, or the picker
  behind. The other repeats are the game's: after a dropped game frame, no new frame is due.
- **A second line per run shows what the store held** (the third way also counts the frames
  arrived and copied, and the share not copied): the frames stored, the share that a tick
  showed, the share still in the store when they were due, and the most entries holding a frame at
  once. These measure how much video memory a picker needs.
- **A third line holds the answers of the picker's forecast,** asked for each frame when the next one
  arrives, with the picker's newest record: how many frames due by the end it said no tick will
  show, how many of those were shown after all, and how many it said yes to that were never shown. A host that skips the copies of
  the frames it says no to would have nothing to show for the second count.
- When the plugin's picking became this stage, it was checked identical tick by tick against a verbatim
  copy of the plugin's earlier code: the entry shown, the kind of pick, the output delay, the moment,
  the tick the delay is fixed, and the entries in use. There were 0 differences on those two traces
  (457,913 ticks) at each smoothing, and on the synthetic ticks.

## Adding a replay of a real session

A replay (`src\vr_mirror\e2e\replay\*.csv`) plays a real session back through the fake runtime. It
contains:
- the real head poses
- the runtime's real pose predictions and display slots
- each game frame at its real arrival time, and the slot that the game really rendered it for

Each CSV file in `src\vr_mirror\e2e\replay` is a scenario `replay_<name>`, and CTest lists a test for it.
Each time that a real recording shows a problem, make a replay of it, see the replay fail on the current
build, and then fix the problem.

The scripts in `src\vr_mirror\recording_analysis\` do most of these steps
(`reference\recording_analysis.md`). `episodes.py` lists the frames that the plugin re-timed in a recording,
from OBS's log and the trace, with video times and frame timing. `window.py` aligns a part of the video with
the trace by the stamp, and shows which lag the cockpit motion supports. `export_replay.py` writes the
replay. Extend these scripts, and do not write new ones.

1. **Record.** The user sets the source's **Debug** setting to on (the stamp and the frame trace), and
   records. Ask the user for the video time of the problem that they saw.
2. **Find the moment.** Look at the 10 s stats (repeats, game fps) and the "game behind" lines in
   the frame trace's `#stats,` lines. The "game behind" lines show the frames that the slot check
   judged and re-timed. Older builds wrote these lines into OBS's log. For those builds, the video
   time is the line's time in OBS's log minus the time of the `==== Recording Start` line.
3. **Align the video and the trace** (`window.py` does this). Decode the stamp from each video frame:
   top-left, 15 squares of 16x16 px, bit 0 first, white = 1. It is the `stamp` column of
   `_ticks.csv`, and it wraps every 32768 ticks (6 min), so select the occurrence by time. Map the
   frames by their own stamp, because OBS sometimes shows a frame two times.
4. **Export the moment.** Cut the trace's P, S and F rows of about 12 s around the moment into a file in
   `src\vr_mirror\e2e\replay\`, with the times relative to the file's start. The format is in the header of
   `queued_late_frames.csv`. From an OpenXR session's trace, `export_replay.py` writes each frame's
   drawn pose as the head pose and the prediction instead, and says so in the file's header. Add a
   header that describes what the replay shows and what occurred. The replay is public, so its header
   and its name contain no recording name, date, clock time, track or car (public-text skill). Put
   these items in the data folder's README.
5. **Set the lag column.** Each frame's `lag` is the slot it was really rendered for, relative to the
   one the mirror app assigned. Frames that look normal have lag 0.
   - Measure the cockpit's motion for each frame, with patches on the roof, the pillars and the fixed
     panels. Do not use the wheel, the screens, the mirrors or the OBS overlays. Select new patches for
     each car. Compare the motion with the motion that each candidate slot's pose predicts (lag 0, −1,
     −2, −3). The video decides, so do not assume (`window.py` does this).
   - The file's `slot` is what the mirror app's arrival timing decided at the time (the F rows' slot),
     not anything the game reported. Lag 0, the export's default, means trusting that decision.
   - So where the bug is in that decision itself (`late_frame_same_slot`: two frames assigned one
     slot), the exported slot *is* the bug's output, and only the lag column puts the truth in.
   - Set the lag with `window.py`, or compare the head pose step between the slots with the measured
     jolt. Never set it from the trace's own slots, or the replay passes on the build it should
     catch.
6. **Make its real thumbnails.** `src\vr_mirror\recording_analysis\export_thumbs.py` writes
   `<name>.thumbs.png` next to the replay. A replay without them fails, with a note saying so.
7. **Name it** after the issue it guards against, not after the race situation, which goes in its
   header.
8. **Show that it fails** on the current build, before calling it a test. Make sure that it fails
   for the correct reason, with an analysis frame by frame of `src\vr_mirror\e2e\out\<scenario>\`. Also
   make sure that the older builds that it must catch also fail (`--tool <exe>`, built in a worktree
   from the commit of each such build). If the fake cannot make the failure, extend the fake. It can
   draw a detailed cockpit for this (`cockpit=1`). Do not add hooks to the mirror app. If the fake
   still cannot make the failure, tell the user.

**How a replay is graded.** A replay's grade is the number of frames from the wrong pose. This
number is exact: the mirror app's pose against the pose that the fake rendered with, for each frame.
Only the poses decide the grade, because the replays' real thumbnails cover almost all of the window
and leave no room for the colour codes. The synthetic scenarios also read the view on the screen.
Because their colour codes are dithered, that reading is accurate only to about 0.05°.

**The sources.** The source data of every replay is too big for the repo, so it stays in the data
folder, as `<investigation>\` with a README. The sources of the current replays are in its
investigation of late frames after drops. Its README says how video and trace line up, per test.
Save a new replay's sources there too:
- the session's frame trace (zipped) and its OBS log
- clips that `ffmpeg -c copy` cut around each analysed moment. They start at the keyframe before the
  moment, so align them by the stamp.
- the analysis scripts and their results, among them the script that fitted the lag column
- for each session: the recording, the start time, the first drawn tick, the car, the patches and the
  finding

## Angles

For the angles between quaternions that are almost equal, use `2 atan2(|v|, |w|)` of the relative
rotation, not `2 acos(dot)`. With 7-digit values, `2 acos(dot)` cannot resolve steps smaller than
about 0.05°. The measurements and fakes in `src\vr_mirror\e2e\` use only `RotationAngleAtan2` and
`DirectionAngle` (`src\vr_mirror\core\common\rot.h`) for each angle. The core's smoothings use
`RotationAngleAcos`, and its image room uses `RotationAngleAxisAcos`. The pipeline's expected output
comes from these two acos functions (`findings\pipeline.md`, "One exact angle").

## Head motion

A scenario's motion spec combines parts with `+`, for example `racing+heartbeat`. The parts are `still`,
`heartbeat`, `head_tremor`, `racing`, `glances` and `edge_test`
(`src\vr_mirror\e2e\fake_game\fake_game_motion.h`). `glances` is racing's sway and glances, easing in and
out, without its road vibration.

## Tuning the fake

`out\<scenario>\scenario.cfg` holds the fake runtime's settings. Scenarios can override these:

| Setting | Default | What it does |
|---|---|---|
| `refresh_hz` | 90 | The display's rate |
| `slot_step_lead_ms` | 1.0 | The predicted slot steps this long before each vsync |
| `arrival_phase_ms` | 0.2 | Frames arrive this long after a vsync, on average |
| `arrival_jitter_ms` | 0.5 | The standard deviation of the arrival time |
| `drop_rate` | 0 | The share of slots the game misses |
| `replay`, `thumbs` | none | Set by replays |
| `game_start_s` | 0 | The game sends no frames for that long after the mirror app switches the mirror on. The texture and frame signal are published, and the signal is low. The calls made meanwhile are logged (`idle_calls` in `fake.log`) |
| `drawn_fov` | 1 | Draws only that fraction of each reported field-of-view tangent, and black beyond it. So the game image is smaller than the mirror app assumes, and shows as black borders. Set it with `--fake` |
| `cockpit` | 0 | Draws a car's interior instead of the direction codes (below the table) |
| `queue_lag` | 0 | Lets the game fall up to that many slots behind, with `drop_rate` (below the table) |

- **`cockpit`:** the interior is fixed in the tracking space (a sim rig). It has detail of 0.5–3° on the
  roof, pillars and dashboard, a plain dark panel, a wheel that turns with the steering, and the world
  outside the windows turning as the car corners (up to 40°/s).
- **`queue_lag`:** after a dropped slot the game often stays a slot further behind, and catches up now
  and then. Its frames arrive 4 ms later while behind, which is the slot lead's shift the timing gate
  looks for. `fake.log` shows each frame's lag.
