# Overlays: end-to-end tests

The tests in this folder check what the Performance Overlay shows, what the Coach Overlay logs and speaks
after each corner and each zone pass, and the program that speaks for it. They do not check what the Coach
Overlay draws.

## Terms

| Term | Meaning |
|---|---|
| headroom | The part of a frame's time budget left on the CPU or the GPU: 100 × (budget − time) / budget, in percent, where the budget is one frame's time at the target rate. Negative when a frame takes longer than its budget |
| CPU HR, GPU HR | The CPU headroom and the GPU headroom, as the overlay labels them |
| corner script | One made-up corner, or a lift that does not count as a corner, that the fake LMU plays with `--corners` (`src\shared\telemetry\games\lmu\fake\corner_scripts.cpp`) |
| zone | The part of the track around one corner: from halfway between the previous corner and this corner, to halfway between this corner and the next corner |
| zone pass | One pass of the car through a zone, from the zone's start to its end |
| best pass | The fastest zone pass through a zone. A pass with 2 or more wheels off the road at any point does not count |
| incident | A zone pass that lost more than 1 s against the zone's best pass, for example because of a spin, a stop or a drive through the pit lane. If the next zone pass is also slower than the best pass of its zone, that pass is an incident too, because the car was still slow from the first one when the pass started |
| lap distance | The car's distance along the lap from the start line, in metres, at each sample of the car |
| corner reference | The zones of one car on one track, and the best pass through each zone. The telemetry reader keeps them in one file for each car and track |
| under, over | Under: a moment of a corner in which the car uses less than 85 % of its grip, with no pedal fully pressed, no ABS or TC acting, and no quick change of the G. Over: a moment in which a tyre slides more than the analysis allows, or a wheel is off the road (`src\overlays\README.md`, "What it shows") |
| verdict | What the Coach Overlay shows after a corner: the finding (what happened, for example "Spare grip on entry") and the action (what to do, for example "Turn in earlier, carry more speed") |
| voice line | What the Coach Overlay speaks, when a voice is selected, after a zone pass that was 0.05 to 1 s slower than the zone's best pass, for example "Three tenths on entry. Braked eight metres early. Brake harder and shorter." |
| voice sample | The line that the Coach Overlay speaks when the user selects a voice, so that they hear how the voice sounds: "Three tenths on entry. Braked twelve metres early. Brake harder and shorter." |
| speech program | `simoptix_speech.exe`, which speaks the voice lines and the voice sample with Kokoro v1.0, a voice model that runs on the PC's CPU. The Coach Overlay starts it and ends it (`src\overlays\speech\README.md`) |
| lexicon | A text file with the words that the voice model can speak, one on each line, and the sounds of each word (`src\overlays\speech\README.md`, "The words") |

## The tests

- **The performance overlay test** runs the real, built Overlays plugin in a private copy of OBS, with
  fake OpenXR games, and checks the numbers that the Performance Overlay shows.
- **The coach test** runs the real, built plugins in a private copy of OBS, with the fake LMU in place
  of LMU. It checks the Coach Overlay's lines in OBS's log, among them the voice line. It also checks
  the corner reference's file.
- **The voice sample test** runs the same plugins in OBS, without a game. It checks what the Coach
  Overlay speaks when the user selects a voice.
- **The coach scripts test** runs the coach test's corners and laps through the telemetry's analyses,
  without OBS, in less than a second.
- **The voice words test** checks that the lexicons have each word that a voice line can have.
- **The speech test** runs the real, built speech program without OBS. It checks the program, its download
  of the voice model, and the plugin's client, which starts the program and sends it the lines.

Each test is a GoogleTest test. CTest runs them, and selects them by their program's label:
`performance`, `coach_obs` (the coach test and the voice sample test), `coach_scripts` (the coach
scripts test and the voice words test) and `speech`. `.agents\skills\dev\reference\e2e.md` describes
how to run and write them.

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

## The coach test

`bin\coach_e2e.exe` (label `coach_obs`) checks the Coach Overlay (`src\overlays\README.md`, "Coach
Overlay") end to end. It runs the plugins as built in a private copy of OBS. The scene has only the
Coach Overlay, with its Debug on and the voice `af_heart` selected.

When the OBS log has `telemetry: waiting for a game`, the test starts the fake LMU with `--corners`.
The fake LMU then plays the corner scripts on LMU's interface, after a straight of 4 s. The overlay
reads them through the real telemetry reader. When the verdict of a corner can no longer change, the
overlay writes the corner to the OBS log:

```
[simoptix_overlays] Coach Overlay: corner 3: 4.15 s, under 0.69 s, over 0.00 s: Spare grip on entry, 17 %: Turn in earlier, carry more speed
```

| Scripts | What the car does | What the test expects |
|---|---|---|
| One for each verdict (12 scripts) | A corner at the limit, or with 0.5 s to 1 s of under or over time in one stage (below) | The corner's line has the next number, and the finding and the action of its row in `kExpected` |
| A short lift | The throttle off for 0.3 s, with the car at 70 % of its grip limit | No line and no number, so the next corner's number follows the previous corner's: the corner analysis counts only a lift of 0.5 s or more |
| Low G | The throttle off for 3 s at 0.55 G | No line and no number, as for the short lift: the corner analysis counts only a lift that gets to 0.8 G |
| Two lifts, one corner | A corner at the limit. In it, the throttle is full for 0.6 s, with the lateral G below the 0.5 G at which a corner ends | One line, at the limit, with a time of 4.5 s or more, so it holds both lifts |
| Rear breaks away on exit | The rear's slip angle at 4.5° for 0.6 s: below 6° (2 times the peak), but 2.5° more than the front's | A rear slide on exit |
| Chicane at full throttle | A corner at the limit, then at full throttle the lateral G goes through 0 G to the other side, and is below 0.5 G for less than 0.5 s | One line, at the limit, with a time of 5.5 s or more, so it holds both parts |
| 3 laps (9 scripts) | 3 laps of a track with 3 corners at the limit. In lap 2, the second corner's slowest speed is 3 m/s (10.8 km/h) lower than in lap 1. In lap 3, it is 3 m/s higher than in lap 1 | A line at the limit for each corner, the zone passes and the voice line (below) |

The 11 verdict scripts with under or over time:
- spare grip under braking, on entry and on exit
- understeer on entry, and on exit with the brake on at the slowest point and with it off
- a front slide on entry and on exit
- a rear slide under braking and on exit
- off road on exit

The share in each line is not checked, because the analysis averages the samples, which changes the
share a little at the start and the end of a stage.

The laps are for the corner reference (`src\shared\telemetry\README.md`, "The corner reference"). In the
scripts before the laps, the fake LMU publishes no track (a lap length of 0), so the corner reference
ignores them. After lap 3, the car crosses the start line into lap 4, and after 1 s the fake LMU
publishes no track again. Thus lap 4 has no zone
passes. With a track, lap 4 would go through the zones on a straight at full speed, and its passes
would become the best passes. For each zone pass, the overlay writes a line:

```
[simoptix_overlays] Coach Overlay: zone 2: 7.08 s, +0.07 s (entry +0.06 s, exit +0.01 s), brakes +0.0 m earlier, slowest speed +10.4 km/h lower, full throttle -2.0 m later
```

The test checks that:
- each lap passes through the 3 zones in their order, 9 lines in all
- no line of a zone pass comes in the 10 s after the 9th line
- lap 1 has no best passes to compare with, and laps 2 and 3 do
- in lap 2, the second zone is 0.05 s or more slower, with a slowest speed 5 km/h or more lower
- in lap 3, the second zone is 0.05 s or more faster, with a higher slowest speed, and becomes the
  best pass
- after the run, the corner reference's file for the car `lmu_fake car` and the track `lmu_fake`, in the
  test `%LOCALAPPDATA%`, has 3 zones, each with a best pass

The overlay writes each voice line after the line of its zone pass (`src\overlays\README.md`, "What it
says"):

```
[simoptix_overlays] Coach Overlay: voice: One tenth on entry. Slowest speed ten kilometres an hour lower.
```

The test checks that:
- only the second zone in lap 2 gets a voice line, 1 line in all, with the lower slowest speed as its
  cause
- the speech program was ready (`Coach Overlay: speech: ready`), and took the line: the line does not
  end with "(not spoken)"
- the speech program spoke the voice line to its end (`Coach Overlay: speech: spoken`)
- the log has no failure of the speech (`Coach Overlay: speech failed`)

No other zone pass gets a voice line: in lap 1, no zone has a best pass, and in laps 2 and 3, the
other passes are faster, or less than 0.05 s slower.

A new verdict, or a new rule of the corner analysis, gets a script in one file and a row in another:
- **What the car does** in each script is in `src\shared\telemetry\games\lmu\fake\corner_scripts.cpp`,
  because the fake LMU plays the scripts.
- **What the overlay must log** for each script is in the table `kExpected` at the top of
  `coach_e2e\coach_expect.cpp`. Each row has the script's name, whether the script counts as a
  corner, the finding, the action and the minimum time of the corner (0 for no minimum). The coach
  scripts test checks that the table has a row for each script, in the scripts' order.

**To run the test,** install OBS, and build all parts with LMU installed: the build makes the fake LMU
only when it finds LMU's headers. Without the fake LMU, the test shows as not run, and its output says
why. The coach test also needs the voice model, and fails without it. The speech test downloads the model,
so run the speech test first. Close OBS, LMU, and the other VR games and apps that use OpenXR. Then run
this command from the repo's root:

```
ctest --test-dir build -L coach_obs --output-on-failure
```

The command runs the voice sample test too. Together the two tests take about 5 minutes, and longer
when they make the copy of OBS ("The performance overlay test"). On Windows' default audio device, the
overlay speaks one voice line in the coach test and 6 voice samples in the voice sample test. The coach
test's files are in `out\coach\`: the test `%LOCALAPPDATA%` (the folder `appdata`, with the corner
reference's file) and OBS's log.

## The voice sample test

This test is also in `bin\coach_e2e.exe`, and the coach test's command runs it. It needs no fake LMU. The
voice `af_heart` is already selected when the scene opens. Then a script in OBS
(`coach_e2e\select_voices.lua`) makes the same calls as OBS when the user opens the properties, changes Theme,
Debug or Voice there, or uses Cancel or Undo. Before each of these steps, it writes the step's name to the OBS
log. From the lines that the overlay logs after each step, the test checks that:
- the overlay speaks no voice sample when the scene opens, when the properties open, or when Theme or
  Debug changes
- when the script selects another voice, that voice speaks one voice sample to its end, even when the
  overlay gets the new setting before OBS calls the Voice list's "modified" callback
- when the script selects a second voice 0.5 s after the first one, only the second voice speaks its
  voice sample
- Cancel and Undo cut off the voice sample, and the voice that they restore speaks no voice sample
- **Off** cuts off the voice sample
- the log has no failure of the speech

The speakers play 6 voice samples. The test's files are in `out\voice_sample\`: the test
`%LOCALAPPDATA%` and OBS's log.

## The coach scripts test

`bin\coach_scripts.exe` (label `coach_scripts`) has the same expectations as the coach test, except
for the corner reference's file and the speech program. It needs no OBS, no LMU and no fake LMU. It
makes the car's samples that the reader would get from the fake LMU, and runs them through the
telemetry's analyses. Then it writes each corner's line, each zone pass's line and each voice line
as the overlay does.

It also checks these cases that the coach test does not cover:

- **A zone pass that ends while the overlay is hidden.** The test simulates an overlay that OBS hides 1 s
  before the end of the second zone's pass in lap 2, the slower one, and shows again 3 s after the end of
  that pass. Another Coach Overlay keeps the telemetry reader on the corner data meanwhile. The test
  expects no log line and no voice line for that pass.
- **A zone pass with no corner.** The car goes through the same zone with no lateral G, after a corner
  whose verdict has an action. The test expects that the voice line has no action.
- **A pass without one of its points** (`src\shared\telemetry\README.md`, "The corner reference"). Each test
  changes the car's pedals or its speed in one zone pass. The test expects that the line of the zone pass:
  - has no difference in the braking point, when the brakes went on before the zone started
  - has no difference in full throttle, when the throttle was never full after the slowest point
  - has a difference of 5 m or less in full throttle, when the best pass also had full throttle for only
    0.2 s just after its slowest point
  - has only the pass's time and the time that it lost, when the best pass was slowest at the zone's start
- **An incident.** In one test, the car stands still for 2 s in the second zone in lap 2. In another test, it
  stands still in the zone pass before that one. Both tests expect that the line of the second zone in lap 2
  has only the pass's time and the time that it lost, and ends with ", an incident". They also expect no
  voice line.
- **Corner data that no corner script makes** (`coach_reports_test.cpp`). The test makes the corner data
  itself, and checks what the overlay takes from it to log, speak and show. It expects that:
  - the overlay logs each corner only once, even when it reads the corner again after the demo lap, or
    after the analysis discards an unfinished corner that came next
  - the overlay logs a corner of a new driving session even when it has the same number as the last corner
    of the session before, because the numbers start again in each session
  - the verdict has the time of the zone pass that its corner ended in, even when the analysis finds the
    corner's end only after the car left the zone
  - the verdict never has the time of a zone pass from an earlier driving session or through an earlier zone
  - when OBS shows a hidden overlay again, the overlay ignores a zone pass that ended before the moment
    that it shows, and takes the next one, with the corner that ended in it

Run the coach scripts test while you write a corner script, and after a change to the corner analysis, the
lap distance, the corner reference, the Coach Overlay or the fake LMU:

```
ctest --test-dir build -L coach_scripts --output-on-failure
```

## The voice words test

This test is also in `bin\coach_scripts.exe`, and the coach scripts test's command runs it. It checks the
words of all the voice lines that the overlay can speak: every value of the time lost, every cause with
every number up to 1000, and every action. The speech program leaves out each word that the lexicons of its
voice do not have. So each word must be in the American lexicons and in the British ones
(`src\overlays\speech\README.md`, "The words"). The test also checks that the longest voice line fits in the
overlay's buffer. It needs the voice model, which the speech test downloads.

## The speech test

The speech test is the set of tests in `bin\speech_e2e.exe` (label `speech`). They run the speech program
as built, without OBS, and check these items:
- **The download.**
  - The program downloads the 5 files into an empty folder whose name has non-ASCII letters, reports the
    progress, and becomes ready.
  - When two of the files in the folder each have one changed byte, the program downloads only those two
    files again.
  - When the server sends a file with changed content, the program refuses the file, and leaves no part of
    it.
  - When files of the model are missing and no server answers, the program ends with an error. When its
    folder has the whole model, it needs no server.
- **The time to the first sound.** Over 10 voice lines, it is 0.3 s or less on average.
- **A new line.** A new line cuts off the line before it within 0.2 s. The program then speaks the new
  line to its end.
- **The end.** The program ends within 2 s when its standard input closes.
- **The voice sample** (the program's `--sample` option).
  - When the program is ready, it speaks the sample one time, and its report states that the line was a
    sample.
  - When a line comes while the sample waits, the program speaks the line in place of the sample. When a
    line comes after the program started the sample, the line cuts off the sample.
- **The plugin's client** (`src\overlays\coach\speech_client.*`).
  - It starts the program, sends it a line, and logs the reports.
  - When the voice changes, the client starts the program again with the new voice.
  - When the test starts the client with 3 more voices, 0.1 s apart, while a voice sample plays, only the
    last voice speaks its voice sample to the end.
  - When the test starts the client again with the same voice and a voice sample, the voice speaks the
    sample.
  - The client's calls that start and stop the program return within 5 ms. In OBS, the graphics thread
    makes these calls, so they must not wait for the program.
  - After the program ended by itself, the client takes no line, and a new start of the client runs the
    program again.
  - When the client stops, the program ends.

**To run the tests,** build all parts, and close OBS: its Coach Overlay can run the speech program too,
and each test fails while a speech program already runs. Then run this command from the repo's root:

```
ctest --test-dir build -L speech --output-on-failure
```

The first run downloads the voice model (366 MB) from its GitHub release into `out\kokoro_v1_0\`. The
model stays there for later runs and for the coach tests. The test's own web server, which only this PC
can reach, then serves this copy to the speech program.

The tests play the lines on Windows' default audio device, and take about 2 minutes. Each test deletes its
other files, in `out\speech\`, when it ends.

## Files

| Folder or file | What |
|---|---|
| `CMakeLists.txt` | Builds the four test programs into `bin\` (the `performance_e2e`, `coach_e2e`, `coach_scripts` and `speech_e2e` targets) |
| `performance_e2e\performance_test.cpp` | The tests, with the games' settings |
| `performance_e2e\performance_fixture.*` | Runs OBS and the games for a test |
| `performance_e2e\performance_run.h` | A game's settings, and what a run leaves |
| `performance_e2e\performance_expect.*` | Checks a run: the `Expect` functions |
| `performance_e2e\performance_readings.*` | Reads the overlay's numbers from the images of the recording |
| `performance_e2e\performance_recording.*` | Decodes the recording |
| `coach_e2e\coach_test.cpp`, `coach_fixture.*` | The coach test, and its run in OBS with the fake LMU |
| `coach_e2e\voice_sample_test.cpp`, `voice_sample_fixture.*`, `voice_sample_expect.*` | The voice sample test, its run in OBS, and its expectations |
| `coach_e2e\voice_sample_log.*`, `select_voices.lua` | Reads what the overlay did in each step from OBS's log, and the script in OBS that takes the steps |
| `coach_e2e\coach_scripts_test.cpp`, `coach_scripts_fixture.*` | The coach scripts test, and its run of the scripts through the telemetry's analyses |
| `coach_e2e\coach_reports_test.cpp` | The coach scripts test's checks of what the overlay reports, with corner data that the corner scripts do not have |
| `coach_e2e\voice_words_test.cpp`, `voice_words_fixture.*` | The voice words test, which makes all the voice lines and reads the lexicons |
| `coach_e2e\coach_expect.*` | The expectations of the coach test and the coach scripts test, with the table of the verdicts that the overlay must log (`kExpected`) |
| `coach_e2e\coach_log.*` | Reads the overlay's lines from OBS's log |
| `speech_e2e\speech_test.cpp`, `speech_fixture.*`, `speech_expect.*` | The tests of the lines, the voice sample and the program's end |
| `speech_e2e\speech_download_test.cpp`, `speech_download_fixture.*`, `speech_file_server.*` | The tests of the download, with their web server |
| `speech_e2e\speech_client_test.cpp`, `speech_client_fixture.*`, `speech_client_expect.*` | The tests of the plugin's client |
| `speech_e2e\speech_process.*`, `speech_reports.*` | Starts the speech program, and keeps the lines that it reports with their times |
| `speech_model.*` | Where the tests keep the voice model, and how a test gets it into its own `%LOCALAPPDATA%` |
| `speech_log.h` | What the overlay logs about the speech program, as the tests look for it |

`src\shared\e2e\` has the `main` of the tests that run OBS, and the code that runs the private copy of OBS,
the fake games and the fake LMU. VR Mirror's tests use them too (`src\vr_mirror\e2e\README.md`, "Files").
