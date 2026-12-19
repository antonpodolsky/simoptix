# Overlays: end-to-end tests

This folder has two tests:
- The coach test runs the real, built plugins in a private copy of OBS, with the fake LMU in place of
  LMU. It checks what the Coach Overlay shows after each corner and each zone pass, its voice lines and
  its voice sample.
- The speech test runs the real, built speech program, which speaks the Coach Overlay's lines, without
  OBS. It checks the download of the voice model, the time to the first sound, the voice sample and the
  plugin's client. It also checks that a new line cuts off the line before it, and that the program ends
  when its input closes.

## Terms

| Term | Meaning |
|---|---|
| corner script | One made-up corner, or a lift that does not count as a corner, that the fake LMU plays with `--corners` (`shared\telemetry\games\lmu\fake\corner_scripts.cpp`) |
| zone | The part of the track around one corner: from halfway between the last corner and this corner, to halfway between this corner and the next corner |
| zone pass | One pass of the car through a zone, from the zone's start to its end |
| best pass | The fastest zone pass of a zone in which no point had 2 wheels or more off the road |
| corner reference | The zones of one car on one track, and the best pass through each zone. The reader keeps them in one file for each car and track |
| verdict | What the Coach Overlay shows after a corner: the finding (what happened, for example "Spare grip on entry") and the action (what to do, for example "Turn in earlier, carry more speed") |
| voice line | What the Coach Overlay speaks, when a voice is selected, after a zone pass that was 0.05 s or more slower than the zone's best pass, for example "Three tenths on entry. Braked eight metres early. Brake harder and shorter." |
| voice sample | The line that the Coach Overlay speaks when the user selects a voice, so that they hear how the voice sounds: "Three tenths on entry. Braked twelve metres early. Brake harder and shorter." |
| speech program | `simoptix_speech.exe`, which speaks the voice lines and the voice sample. The Coach Overlay starts it and ends it (`overlays\speech\README.md`) |
| lexicon | A text file with the words that the voice model can speak, one on each line, and the sounds of each word (`overlays\speech\README.md`, "The words") |

## The coach test

`bin\coach_e2e.exe` checks the Coach Overlay (`overlays\README.md`, "Coach Overlay") end to end. It runs
the plugins as built in a private copy of OBS, with only the Coach Overlay in its scene, with the
overlay's Debug on and the voice `af_heart` selected. When the OBS log has
`telemetry: waiting for a game`, the test starts the fake LMU with `--corners`. The fake LMU then plays
the corner scripts on LMU's interface, after a straight of 4 s. The overlay reads them through the real
telemetry reader. When the verdict of a corner can no longer change, the overlay writes the corner to
the OBS log:

```
[simoptix_overlays] Coach Overlay: corner 3: 4.15 s, under 0.69 s, over 0.00 s: Spare grip on entry, 17 %: Turn in earlier, carry more speed
```

| Scripts | What the car does | Checks |
|---|---|---|
| One for each verdict (12) | A corner at the limit, or with 0.5 s to 1 s under or over the limit in one stage (below) | The corner's line has the next number, and the finding and the action of its row in `kExpected` |
| A short lift | The throttle off for 0.3 s, at 0.7 of the grip | No line, and the next corner gets the next number: the corner analysis counts a lift of 0.5 s or more |
| Low G | The throttle off for 3 s at 0.55 G | No line, and the next corner gets the next number: the analysis counts a lift that gets to 0.8 G |
| Two lifts, one corner | A corner at the limit with a full-throttle burst of 0.6 s in it, with the lateral G below the exit's 0.5 G | One line, at the limit, with a time of 4.5 s or more, so it holds both lifts |
| Rear breaks away on exit | The rear's slip angle at 4.5° for 0.6 s: below 6° (2 times the peak), but 2.5° more than the front's | A rear slide on exit |
| Chicane at full throttle | A corner at the limit, then at full throttle the lateral G goes through 0 G to the other side, for 0.25 s below the exit's 0.5 G | One line, at the limit, with a time of 5.5 s or more, so it holds both parts |
| 3 laps (9) | 3 laps of a track with 3 corners at the limit. In lap 2, the second corner's slowest speed is 3 m/s (10.8 km/h) less than in lap 1. In lap 3, it is 3 m/s more | A line at the limit for each corner, the zone passes and the voice line (below) |

The 11 verdict scripts with under or over time:
- spare grip under braking, on entry and on exit
- understeer on entry, and on exit with the brake on at the slowest point and with it off
- a front slide on entry and on exit
- a rear slide under braking and on exit
- off road on exit

The share in each line is not checked, because it depends on the analysis's means at the edges of a
stage.

The laps are for the corner reference (`shared\telemetry\README.md`, "The corner reference"). The
corner scripts before them have no track, so the reference ignores them. After lap 3, the car crosses
the start line into lap 4, and after 1 s it has no track again. Thus lap 4 has no zone passes. Zone
passes on a straight at full speed are faster than the passes of the laps, and they become the best
passes. For each zone pass, the overlay writes a line:

```
[simoptix_overlays] Coach Overlay: zone 2: 7.08 s, +0.07 s (entry +0.06 s, exit +0.01 s), brakes +0.0 m earlier, slowest speed +10.4 km/h lower, full throttle -2.0 m later
```

The test checks that:
- each lap passes through the 3 zones in their order, 9 lines in all
- no line of a zone pass comes after lap 3. In OBS, the test waits 10 s after the 9th line
- lap 1 has no best passes to compare with, and laps 2 and 3 do
- in lap 2, the second zone is 0.05 s or more slower, with a slowest speed 5 km/h or more lower
- in lap 3, the second zone is 0.05 s or more faster, with a higher slowest speed, and becomes the
  best pass
- after the run, the reference file of `lmu_fake car` at `lmu_fake` in the test `%LOCALAPPDATA%` has
  3 zones, each with a best pass

The overlay writes each voice line after the line of its zone pass (`overlays\README.md`, "What it
says"):

```
[simoptix_overlays] Coach Overlay: voice: One tenth on entry. Slowest speed ten kilometres an hour lower.
```

The test checks that:
- only the second zone in lap 2 gets a voice line, 1 line in all, with the lower slowest speed as its
  cause
- the speech program was ready (`Coach Overlay: speech: ready`) and took the voice line: its line in the
  log does not end with "(not spoken)"
- the speech program spoke the voice line to its end (`Coach Overlay: speech: spoken`)
- the log has no failure of the speech (`Coach Overlay: speech failed`)

In lap 1, no zone has a best pass. In laps 2 and 3, the other passes are faster, or less than 0.05 s
slower.

Then the test runs OBS a second time, without the fake LMU, to check the voice sample. The voice
`af_heart` is already selected when the scene opens. Then a script in OBS (`coach_e2e\pick_voices.lua`)
makes the same calls as OBS when the user opens the properties, changes Theme, Debug or Voice there, or
uses Cancel or Undo. Before each of these steps, it writes the step's name to the OBS log. From the lines
that the overlay logs after each step, the test checks that:
- no voice sample comes when the scene opens, when the properties open, or when Theme or Debug changes
- when the script selects another voice, that voice speaks one voice sample to its end, also when the
  overlay gets the new setting before OBS reports the selection
- when the script selects a second voice 0.5 s after the first one, only the second voice speaks its
  voice sample to the end
- Cancel and Undo cut off the voice sample, and the voice that they restore speaks no voice sample
- **Off** cuts off the voice sample
- the log has no failure of the speech

With `--scripts`, the test makes the same checks in less than a second, without OBS or the fake LMU,
except the checks of the reference file, of the voice sample and of the speech program. It runs the
scripts through the corner analysis, as the fake LMU publishes them and the reader converts them. Then it
writes each corner's line, each zone pass's line and each voice line as the overlay does. Use it while
you write a script.

It also checks the words of all the voice lines that the overlay can speak: every value of the time lost,
every cause with every number up to 1000, and every action. The speech program leaves out each word that
the lexicons of its voice do not have. So each word must be in the American lexicons and in the British
ones (`overlays\speech\README.md`, "The words").

A new verdict, or a new rule of the corner analysis, gets a script and a row in two files:
- **What the car does** in each script is in `shared\telemetry\games\lmu\fake\corner_scripts.cpp`,
  because the fake LMU plays the scripts.
- **What the overlay must log** for each script is in the table `kExpected` at the top of
  `coach_e2e\coach_e2e.cpp`. Each row has the script's name, if the script is a corner, the finding,
  the action and the minimum time of the corner (0 for no minimum). The test first checks that the
  table has a row for each script, in the scripts' order.

Without `--scripts`, the test needs the fake LMU, which is built only with LMU's headers. When the fake
LMU is not there, the test says so and stops. The test also needs OBS installed, and OBS and LMU closed.
It takes about five minutes, and speaks one voice line and 6 voice samples on Windows' default audio
device. The first run of any test that runs OBS takes longer, because it copies OBS (466 MB) into
`shared\e2e\out\obs_portable\`.

The test needs the voice model, also with `--scripts`. The speech test downloads it. Without the model,
the test stops before it runs OBS, and `--scripts` fails.

The coach test's files are in `out\coach\`: the test `%LOCALAPPDATA%` (the folder `appdata`, with the
reference file), the logs of the two runs of OBS (`obs.log`, and `obs_voice_picks.log` for the voice
sample) and the fake LMU's output.

## The speech test

`bin\speech_e2e.exe` runs the speech program as built, without OBS. It checks these items:
- **The download.**
  - Into an empty folder whose name has non-ASCII letters, the program downloads the 5 files, reports the
    progress, and becomes ready.
  - With a changed byte in two files, the program downloads only those two files again.
  - The program refuses a file that the server changed, and leaves no part of it.
  - The program ends with an error when no server answers.
- **The time to the first sound.** Over 10 voice lines, it is 0.3 s or less on average.
- **A new line.** It cuts off the line before it within 0.2 s, and the program speaks it to its end.
- **The end.** The program ends within 2 s when its standard input closes.
- **The voice sample** (the program's `--sample` option).
  - When the program is ready, it speaks the sample one time, and its report states that the line was a
    sample.
  - When a line comes while the sample waits, the program speaks the line in place of the sample. A line
    that comes after that cuts off the sample.
- **The plugin's client** (`overlays\coach\speech_client.*`).
  - It starts the program, sends it a line, and logs the reports.
  - When the voice changes, the client starts the program again with the new voice.
  - When the test starts the client with 4 more voices, 0.1 s apart, while a voice sample plays, only the
    last voice speaks its voice sample to the end.
  - When the test starts the client again with the same voice and a voice sample, it speaks that too.
  - The client's calls that start and stop the program return within 5 ms. In OBS, the graphics thread
    makes these calls, so they must not wait for the program.
  - After the program ended by itself, the client takes no line, and a new start of the client runs the
    program again.
  - When the client stops, the program ends.

The first run downloads the voice model (366 MB) from its GitHub release into `out\kokoro_v1_0\`. The
model stays there for later runs and for the coach test. The test's own web server, which only this PC
can reach, then serves this copy to the speech program.

The test plays the lines on Windows' default audio device, and takes about two minutes. Close OBS first:
its Coach Overlay can run the speech program too, and the test stops when a speech program already runs.
The test deletes its other files, in `out\speech\`, at its end.

## Files

| Folder or file | What |
|---|---|
| `CMakeLists.txt` | Builds the tests into `bin\` (the `coach_e2e` and `speech_e2e` targets) |
| `coach_e2e\` | `coach_e2e.exe`: the coach test. It has the table of the lines that the overlay must log (`kExpected`), the run in OBS with the fake LMU, and the run of the scripts through the corner analysis (`--scripts`). `voice_picks.*` and `pick_voices.lua` are the run in OBS for the voice sample |
| `speech_e2e\` | `speech_e2e.exe`: the speech test, with its web server |
| `speech_model.h` | Where the tests keep the voice model, and how a test gets it into its own `%LOCALAPPDATA%` |

The code that makes and runs the private copy of OBS is in `shared\e2e\` (`private_obs.*`), because
VR Mirror's tests that run OBS use it too (`vr_mirror\e2e\README.md`, "The local files test").
