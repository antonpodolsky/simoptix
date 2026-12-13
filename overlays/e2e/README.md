# Overlays: end-to-end tests

These tests run the real, built Overlays plugin in a private copy of OBS, with fakes in place of the
game. The copy of OBS and the code that runs it are in `shared\e2e\`, because VR Mirror's tests that
run OBS use them too (`vr_mirror\e2e\README.md`, "The local files test").

## Terms

| Term | Meaning |
|---|---|
| corner script | One made-up corner, or a lift that does not count as a corner, that the fake LMU plays with `--corners` (`shared\telemetry\games\lmu\fake\corner_scripts.cpp`) |
| verdict | What the Coach Overlay shows after a corner: the finding (what happened, for example "Spare grip on entry") and the action (what to do, for example "Turn in earlier, carry more speed") |

## The coach test

`bin\coach_e2e.exe` checks the Coach Overlay (`overlays\README.md`, "Coach Overlay") end to end. It runs
the plugins as built in a private copy of OBS, with only the Coach Overlay in its scene and its Debug on.
When the OBS log has `telemetry: waiting for a game`, the test starts the fake LMU with `--corners`. The
fake LMU then plays the corner scripts on LMU's interface, after a straight of 4 s. The overlay reads
them through the real telemetry reader and writes each corner to the OBS log when its verdict is final:

```
[simoptix_overlays] Coach Overlay: corner 3: 4.15 s, under 0.69 s, over 0.00 s: Spare grip on entry, 17 %: Turn in earlier, carry more speed
```

The input and the expected result are in two files:
- **What the car does** in each script is in `shared\telemetry\games\lmu\fake\corner_scripts.cpp`,
  because the fake LMU plays the scripts.
- **What the overlay must log** for each script is the table `kExpected` at the top of
  `coach_e2e\coach_e2e.cpp`: one row for each script, with the script's name, whether it is a corner,
  the finding, the action and the shortest time. The test first checks that the table has a row for
  each script, in the scripts' order.

| Scripts | What the car does | Checks |
|---|---|---|
| One for each verdict (12) | A corner at the limit, or with 0.5 s to 1 s under or over the limit in one stage (below) | The corner's line has the next number, and the finding and the action of its row |
| A short lift | The throttle off for 0.3 s, at 0.7 of the grip | No line, and the next corner gets the next number: the corner analysis counts a lift of 0.5 s or more |
| Low G | The throttle off for 3 s at 0.55 G | No line, and the next corner gets the next number: the analysis counts a lift that gets to 0.8 G |
| Two lifts, one corner | A corner at the limit with a full-throttle burst of 0.6 s in it, with the lateral G below the exit's 0.5 G | One line, at the limit, with a time of 4.5 s or more, so it holds both lifts |

The 11 scripts with under or over time:
- spare grip under braking, on entry and on exit
- understeer on entry, and on exit with the brake on at the slowest point and with it off
- a front slide on entry and on exit
- a rear slide under braking and on exit
- off road on exit

The share in each line is not checked, because it depends on the analysis's means at the edges of a
stage.

With `--scripts`, the test makes the same checks in less than a second, without OBS or the fake LMU.
It runs the scripts through the corner analysis, as the fake LMU publishes them and the reader converts
them, and writes each corner's line as the overlay does. Use it while you write a script.

The test needs the fake LMU, which is built only with LMU's headers. Without it, the test says so and
stops. It needs OBS installed, and OBS and LMU closed. A run takes about two minutes. The first run of
any test that runs OBS takes longer, because it copies OBS (466 MB) into `shared\e2e\out\obs_portable\`.
Its files, OBS's log and the fake LMU's output among them, are in `out\coach\`.

A new verdict, or a new rule of the corner analysis, gets a script in `corner_scripts.cpp` and a row in
`kExpected`.

## Files

| Folder or file | What |
|---|---|
| `build.bat` | Builds the coach test into `bin\` |
| `coach_e2e\` | `coach_e2e.exe`: the coach test. Its table of expected lines (`kExpected`), the run of OBS with the Coach Overlay and the fake LMU, and the run of the scripts through the corner analysis (`--scripts`) |
