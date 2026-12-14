# Findings: the shared telemetry

Terms: `reference\terms.md`. How the telemetry works: `shared\telemetry\README.md`.

## Why one reader

- LMU's lock on its telemetry lets several readers take turns.
- LMU's signal for "new data" isn't documented as waking more than one waiting reader per update. The
  fake LMU (`shared\telemetry\games\lmu\fake`), written to match what was seen of LMU, wakes only one.
- So two readers might each see only part of the updates. With one reader the question doesn't arise.
- Not checked: what LMU itself does. LMU wasn't running when this was written.

## One reader for both plugins

Checked with the fake LMU and no headset.

- **In OBS,** with the G-meter shown and auto-record ticked in the Pimax source:
  - One reader ran, started in VR Mirror, counting 2 users.
  - The fake's 60 s wrote 5,997 updates.
  - The thread used 0.03% of one core, at 100 wake-ups a second.
  - When OBS closed, the reader stopped as auto-record switched off.
  - The G-meter moved while the fake ran: 136 of the sampled pixels changed in 0.7 s, and none without
    the fake.
- **Matched to the view.** A delay of 0.5 s was written into OBS's shared memory, standing in for VR
  Mirror's, which publishes one only with the headset running.

  | | Start after the fake's lights | Stop after the car stood still |
  |---|---|---|
  | No delay | 0.24 s | 5.25 s |
  | 0.5 s delay | 0.53 s | 5.54 s |

  Auto-record checks four times a second, so 0.5–0.75 s and 5.5–5.75 s were expected.
- **Moving between plugins,** outside OBS. Two copies of this code, built as two DLLs in one program,
  stood in for the two plugins, with the fake running.
  - The reader started once, in the first DLL. It kept running there while only the second needed it.
  - When the first unloaded, the second started it at its next read. No two readings were more than
    0.041 s apart, and the session number stayed the same.
  - After the last release it stopped.
- **Not checked:** the real game (LMU wasn't running), and VR Mirror's real delay (it needs the
  headset).

## The games behind one interface

- A throwaway second game was built with no overlay file touched.
- The plugin was built with and without LMU's headers.
- With `lmu_fake --race` in OBS:
  - The reader connected 0.7 s after the fake appeared. Before, it looked every 2 s.
  - The recording started at the lights and stopped 5.0 s after the car stood still.
  - The thread used 0.04% of one core, at 100 wake-ups a second.
- While no game runs, the thread wakes once a second (10 times before), from the code. It logs nothing
  then.

## The overlays on the telemetry model

- The grip logic replayed both recorded sessions, dry and as wet, with output identical byte for byte
  to before. The replay tool was `tools\lmu\grip_replay`, since removed with the other one-off
  tools. The grip logic itself went with it (`findings\overlays.md`).
- Race auto-record behaved as before with `lmu_fake --race`.
- The G-meter's axis conversion is exact: only the signs and the order of the axes change. Not
  checked: its image before and after.

## The full telemetry

Checked with the fake LMU (`lmu_fake --race`) in the local files test, case `pimax_game`, and with a
separate program that formats rows. LMU itself wasn't running.

- **Rows.** In 14.2 s the file got 1,418 rows, 100.0 a second: one for each of the fake's updates. The
  telemetry steps were 9.0 to 10.9 ms apart, and no step was written twice.
- **Size.**
  - The header has 364 columns, in 10,269 characters.
  - The fake's rows were 814 bytes on average, because most of its fields are 0.
  - A row with every value at all its digits was 2,441 characters. LMU's real rows are between the
    two. So the file is 0.3 to 0.9 GB per hour at 100 updates a second.
- **Cost on the reader's thread.**
  - Formatting a row with every value at all its digits took 16 us (an optimized build), 0.16% of one
    core at 100 rows a second.
  - The reader's footprint with the full telemetry on was 0.34% and 0.51% of one core in two runs, at
    100 wake-ups a second. Earlier runs without it measured 0.03 to 0.04% ("One reader for both plugins"
    and "The games behind one interface", above).
- **The check for LMU's new fields.** With one field removed from the column list of each struct, the
  check reported "TelemInfoV01: 8 byte(s) at 524" and "VehicleScoringInfoV01: 1 byte(s) at 199". With
  the full list, it reports nothing. So the padding of LMU's structs isn't taken for a field.
- Not checked: LMU's own update rate and the size of its rows.

## The computed data

The G-meter's smoothing and highest values moved from the G-meter into the telemetry's G-force
analysis (`shared\telemetry\analyses\g_force_analysis.*`). Build: commit b03452b. A separate program
ran the G-meter's earlier code and the analysis on the same samples, and compared the values bit for
bit:

| Samples | Samples compared | Different values, other than +0 and -0 |
|---|---|---|
| The demo lap, 120 s at 100 samples a second | 12,001 | 0 |
| Recording A, with 2 driving sessions | 37,511 | 0 |
| Recording B, with 3 driving sessions | 62,914 | 0 |

- In each recording, the first sample had a lateral G of 0. The earlier code gave +0 and the analysis
  gave -0. These are equal as numbers, but not bit for bit. All other values were the same, bit for
  bit.
- **Cost in OBS.** With the fake LMU, a G-meter shown and a VR Mirror source shown with Debug on, the
  reader's footprint was 0.24% of one core, at 96 wake-ups a second. In a run with screenshots, it
  was 0.36 to 0.47%. That is the same as with the full telemetry before the analysis (0.34% and
  0.51%, "The full telemetry", above). The full telemetry got 100.1 rows a second. During the
  screenshots, the fake LMU published only 64 updates a second.
- The local files test passed. It covers the full telemetry file and the reader's connection to the
  fake LMU.
- Checked in OBS: the G-meter's demo. Not checked: the G-meter with LMU's telemetry, the same highest
  values in two G-meters, and the game's highest values after the demo stops.

## The corner analysis

The corner analysis (`shared\telemetry\analyses\corner_analysis.*`) applies the rules of a Python
reference script. The script is in the data folder, outside the repo, and was made on recordings of one
GT3 car. The car's limits and peak slip angle in the code come from that reference's fit to the same
recordings: lateral 1.274 + 2.198e-4 v² G, braking 1.635 + 1.029e-4 v² G, with v in m/s, and a peak
slip angle of 3.0° on both axles. Build: pull request #104.

- **Signs, in recordings A and B.** LMU's longitudinal ground speed is negative when the car goes
  forward. Each wheel's lateral ground speed is negative in left turns, with the same sign as the
  car's lateral velocity: the contact patch slides to the outside. The steering is negative in left
  turns, as LMU's header says. With these signs, the understeer angle (the front axle's slip angle
  minus the rear's, toward the turn) at more than 1 G is 0.5° at the median: toward understeer.
- **Against the reference.** A separate program fed each row of the recordings to the analysis as a
  car sample.

  | Recording | Corners, reference | Corners, analysis | Largest difference in the times of the lift, the slowest point, full throttle and the end | Largest difference in the under and over time |
  |---|---|---|---|---|
  | A | 21 | 21 | 0 s | 0 s |
  | B | 32 | 32 | 0 s | 0.01 s |

  - The 0.01 s comes from the time of each moment: the analysis counts the time to the next sample,
    and the reference counts 0.01 s for each sample.
  - The first version took the slowest point from the speed averaged over 0.25 s. It differed by up
    to 0.08 s from the reference, which takes it from the speed of each sample.
- **The verdicts** in the 53 corners: 38 at the limit, 4 front slides on entry, 2 rear slides on
  entry, 2 spare grip under braking, 2 spare grip on exit, and one each of spare grip on entry,
  understeer on exit, front slide on exit, off road on exit and off road at full throttle. The
  reference has no verdicts, so nothing was compared.
- Checked by the coach test: the analysis in the reader in OBS, with the fake LMU's corner scripts.
  Not checked: the analysis with LMU itself.

## The lap distance

LMU's lap distance (`mLapDist`, in the player's scoring) was measured in recording C: one GT3 car on one
track, 7 laps, 78001 physics steps of 10 ms. Build: pull request #104.

- **Rate.** `mLapDist` changed 3811 times, every 200 ms at the median: 5 times a second. The world
  position (`mPos`) changed in 97.6 % of the physics steps.
- **No delay.** The distance that the car's speed adds up to was compared with each new value. Each
  value was compared with the median of its 10 neighbours, for delays of -300 to 200 ms. The best fit
  was no delay: the difference was 0.28 m rms, against 0.38 m at 200 ms. Thus each new value is the
  distance at the physics step that brings it, and the lap distance analysis adds only the distance
  that the speed gives between two values.
- **Not the car's path.** In each full lap, `mLapDist` covered 5749 to 5760 m, but the car's speed and
  its world position covered 5723 to 5734 m: 0.4 to 0.5 % less. The game measures the distance along a
  line of the track, not along the car's path. Thus the distance from the speed alone drifts by up to
  30 m in a lap, and the game's values correct it 5 times a second.
- **The analysis on the recording.** A replay of recording C through the analyses, as the reader runs
  them: when a new value came, the lap distance went back by 1.84 m at most.

## The corner reference

The same replay of recording C through the corner reference (`shared\telemetry\analyses\corner_reference.*`),
two times, the second time with the zones and best passes of the first. Build: pull request #104.

- **The zones.** 7 zones, with the corner rules of "The rear slide and the chicane at full throttle",
  below. The zones did not change in the second run.
- **The first passes.** A zone ends halfway to the next corner, and the next corner counts only after
  the car has left that point. The first version did not finish a zone that the car had left when the
  next corner counted. Thus the lap that found the zones had no passes. Now the zone is finished then.
  The out lap holds the first passes of 5 zones, and lap 1 compares from its third zone.
- **The best passes** add up to 109.73 s. The best lap was 109.92 s.
- **The passes.** From lap 3, the passes lost -0.08 to +0.15 s against the best pass, except 1.16 s in
  the zone of a spin. For example, one pass of the last zone lost 0.15 s, 0.10 s of it before the best
  pass's slowest point, with the brakes on 10 m earlier and a slowest speed 3.1 km/h lower. The pass
  with the spin lost 1.26 s after the slowest point, with a slowest speed 59 km/h lower.
- Not checked in OBS with LMU.

## The rear slide and the chicane at full throttle

Two rules of the corner analysis, checked on recording C (45 corners) with a replay through the analysis.
Build: pull request #104.

- **The rear slide.** In recording C, the rear's lateral G was highest at a slip angle of 2.5 to 3.0°
  (1.74 G), and fell above about 3.5°. The front's G still increased at 5°, so its peak is not known.
  The rule of 2 times the peak (6°) found a rear slide in only 2 events of the session. One corner had
  the rear at 4.0 to 4.7° and the front at 1.3 to 2.4°, with opposite lock, for 0.5 s on exit, and the
  analysis found no slide. Thus the rear also slides above 3.5° if it is 2° more than the front's
  toward the turn, or with opposite lock. The front's rule did not change.
- **The chicane at full throttle.** A corner ended at the first moment after full throttle with the
  lateral G at 0.5 G or less. In a chicane at full throttle, that moment is where the lateral G goes
  through 0 G. The second part of the chicane then belonged to no corner, and a spin in it got no
  verdict. Now the lateral G must stay at 0.5 G or less for 0.5 s.
- **The verdicts of recording C**, before and after the two rules: 45 corners both times. At the limit:
  41, then 34. Rear slides: 1, then 8. The corner with the slide on exit and the corner with the spin
  are now rear slides. The other verdicts did not change.
