# Overlays: end-to-end tests

The tests in this folder check what the Coach Overlay logs after each corner and each zone pass: the
verdict, the time against the best pass, and the voice line. They do not check what it draws.

- **The coach test** runs the real, built plugins in a private copy of OBS, with the fake LMU in
  place of LMU.
- **The coach scripts test** runs the same corners and laps through the telemetry's analyses,
  without OBS, in less than a second.

Each test is a GoogleTest test. CTest runs them, and selects them by their program's label: `coach_obs`
and `coach_scripts`. `.agents\skills\dev\reference\e2e.md` describes how to run and write them.

## Terms

| Term | Meaning |
|---|---|
| corner script | One made-up corner, or a lift that does not count as a corner, that the fake LMU plays with `--corners` (`shared\telemetry\games\lmu\fake\corner_scripts.cpp`) |
| zone | The part of the track around one corner: from halfway between the previous corner and this corner, to halfway between this corner and the next corner |
| zone pass | One pass of the car through a zone, from the zone's start to its end |
| best pass | The fastest zone pass through a zone. A pass with 2 or more wheels off the road at any point does not count |
| corner reference | The zones of one car on one track, and the best pass through each zone. The telemetry reader keeps them in one file for each car and track |
| under, over | Under: a moment of a corner in which the car uses less grip than it has. Over: a moment in which a tyre slides more than the analysis allows, or a wheel is off the road (`overlays\README.md`, "What it shows") |
| verdict | What the Coach Overlay shows after a corner: the finding (what happened, for example "Spare grip on entry") and the action (what to do, for example "Turn in earlier, carry more speed") |
| voice line | What the Coach Overlay speaks with Voice on, after a zone pass that was 0.05 s or more slower than the zone's best pass, for example "3 tenths on entry. Braked 8 metres early. Brake harder and shorter." |

## The coach test

`bin\coach_e2e.exe` (label `coach_obs`) checks the Coach Overlay (`overlays\README.md`, "Coach
Overlay") end to end. It runs the plugins as built in a private copy of OBS. The scene has only the
Coach Overlay, with its Debug and Voice on.

When the OBS log has `telemetry: waiting for a game`, the test starts the fake LMU with `--corners`.
The fake LMU then plays the corner scripts on LMU's interface, after a straight of 4 s. The overlay
reads them through the real telemetry reader. When the verdict of a corner can no longer change, the
overlay writes the corner to the OBS log:

```
[simoptix_overlays] Coach Overlay: corner 3: 4.15 s, under 0.69 s, over 0.00 s: Spare grip on entry, 17 %: Turn in earlier, carry more speed
```

| Scripts | What the car does | What the test expects |
|---|---|---|
| One for each verdict (12) | A corner at the limit, or with 0.5 s to 1 s of under or over time in one stage (below) | The corner's line has the next number, and the finding and the action of its row in `kExpected` |
| A short lift | The throttle off for 0.3 s, with the car at 70 % of its grip limit | No line, and the next corner gets the next number: the corner analysis counts only a lift of 0.5 s or more |
| Low G | The throttle off for 3 s at 0.55 G | No line, and the next corner gets the next number: the corner analysis counts only a lift that gets to 0.8 G |
| Two lifts, one corner | A corner at the limit with a full-throttle burst of 0.6 s in it, with the lateral G below 0.5 G, the limit that ends a corner | One line, at the limit, with a time of 4.5 s or more, so it holds both lifts |
| Rear breaks away on exit | The rear's slip angle at 4.5° for 0.6 s: below 6° (2 times the peak), but 2.5° more than the front's | A rear slide on exit |
| Chicane at full throttle | A corner at the limit, then at full throttle the lateral G goes through 0 G to the other side, and is below 0.5 G for less than 0.5 s | One line, at the limit, with a time of 5.5 s or more, so it holds both parts |
| 3 laps (9) | 3 laps of a track with 3 corners at the limit. In lap 2, the second corner's slowest speed is 3 m/s (10.8 km/h) lower than in lap 1. In lap 3, it is 3 m/s higher than in lap 1 | A line at the limit for each corner, the zone passes and the voice line (below) |

The 11 verdict scripts with under or over time:
- spare grip under braking, on entry and on exit
- understeer on entry, and on exit with the brake on at the slowest point and with it off
- a front slide on entry and on exit
- a rear slide under braking and on exit
- off road on exit

The share in each line is not checked, because the analysis averages the samples, which changes the
share a little at the start and the end of a stage.

The laps are for the corner reference (`shared\telemetry\README.md`, "The corner reference"). The
scripts before the laps have no track, so the corner reference ignores them. After lap 3, the car
crosses the start line into lap 4, and after 1 s it has no track again. Thus lap 4 has no zone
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
- after the run, the reference file of `lmu_fake car` at `lmu_fake` in the test `%LOCALAPPDATA%` has
  3 zones, each with a best pass

With Voice on, the overlay writes each voice line after the line of its zone pass
(`overlays\README.md`, "What it says"):

```
[simoptix_overlays] Coach Overlay: voice: 1 tenth on entry. Slowest speed 10 kilometres an hour lower.
```

The test checks that:
- only the second zone in lap 2 gets a voice line, 1 line in all, with the lower slowest speed as its
  cause
- the overlay connected to Windows' text-to-speech (`Coach Overlay: voice: ready`), and the speaker
  took the line: the line does not end with "(not spoken)"
- the log has no failure of the text-to-speech (`ISpVoice::Speak failed`)

No other zone pass gets a voice line: in lap 1, no zone has a best pass, and in laps 2 and 3, the
other passes are faster, or less than 0.05 s slower.

A new verdict, or a new rule of the corner analysis, gets a script in one file and a row in another:
- **What the car does** in each script is in `shared\telemetry\games\lmu\fake\corner_scripts.cpp`,
  because the fake LMU plays the scripts.
- **What the overlay must log** for each script is in the table `kExpected` at the top of
  `coach_e2e\coach_expect.cpp`. Each row has the script's name, whether the script counts as a
  corner, the finding, the action and the minimum time of the corner (0 for no minimum). The coach
  scripts test checks that the table has a row for each script, in the scripts' order.

The test needs the fake LMU. The build makes the fake LMU only when it finds LMU's headers. Without the
fake LMU, the test shows as not run, and its output says why. The test needs OBS installed, and OBS and
LMU closed. A run takes about four minutes, and speaks the voice line one time, on Windows' default
audio device. The first run of any test that runs OBS takes longer, because it copies OBS (466 MB) into
`shared\e2e\out\obs_portable\`. The coach test's files are in `out\coach\`: the test `%LOCALAPPDATA%`
(the folder `appdata`, with the reference file) and OBS's log.

## The coach scripts test

`bin\coach_scripts.exe` (label `coach_scripts`) has the same expectations as the coach test, except
for the reference file and Windows' text-to-speech. It needs no OBS, no LMU and no fake LMU. It
makes the car's samples that the reader would get from the fake LMU, and runs them through the
telemetry's analyses. Then it writes each corner's line, each zone pass's line and each voice line
as the overlay does. Use it while you write a script.

## Files

| Folder or file | What |
|---|---|
| `CMakeLists.txt` | Builds both tests into `bin\` (the `coach_e2e` and `coach_scripts` targets) |
| `coach_e2e\coach_test.cpp`, `coach_fixture.*` | The coach test, and its run in OBS with the fake LMU |
| `coach_e2e\coach_scripts_test.cpp`, `coach_scripts_fixture.*` | The coach scripts test, and its run of the scripts through the telemetry's analyses |
| `coach_e2e\coach_expect.*` | The expectations of both tests, with the table of the verdicts that the overlay must log (`kExpected`) |
| `coach_e2e\coach_log.*` | Reads the overlay's lines from OBS's log |

`shared\e2e\` has the code that makes and runs the private copy of OBS (`private_obs.*`) and that runs
the fake LMU (`fake_lmu.*`), because VR Mirror's tests that run OBS use it too
(`vr_mirror\e2e\README.md`, "The local files test").
