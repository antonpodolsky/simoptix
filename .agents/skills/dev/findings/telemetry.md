# Findings: the shared telemetry

Terms: `reference\terms.md`. How the telemetry works: `src\shared\telemetry\README.md`.

## Why one reader

- LMU's lock on its telemetry lets several readers take turns.
- LMU's signal for "new data" isn't documented as waking more than one waiting reader per update. The
  fake LMU (`src\shared\telemetry\games\lmu\fake`), written to match what was seen of LMU, wakes only
  one.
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

Build: 8f328dd. Checked with the fake LMU (`lmu_fake --race`) in the local files test's case
`pimax_game`, and with a separate program that formats rows. LMU itself wasn't running. The local
files test no longer has the case `pimax_game`. Its tests whose names start with
`FullTelemetryTest.` check the full telemetry now.

- **Rows.** In 14.2 s the file got 1,418 rows, 100.0 a second: one for each of the fake's updates. The
  physics steps were 9.0 to 10.9 ms apart, and no step was written twice.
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
- **The file's disk work off the reader's thread.** Before 6622e6e, the reader's thread made the
  file, deleted the oldest files and closed the file. Each of these waits on the disk. So a slow disk
  would have held up the reader, and also the G-meter and race auto-record, which read its telemetry.
  Since 6622e6e, a thread of the file's own does this work (`lmu_full_telemetry.h`). How long the work
  took on the reader's thread wasn't measured.
- **Two files in one second.** Before 696a169, when a file stopped and the next one started in the
  same second, the next file got the same name, and opening it emptied the earlier file. Since 696a169,
  a file that starts in the same second as an earlier file has a number after the time
  (`src\shared\local_files.h`), and the trace writer never opens a file that exists. The local files
  test checks the numbered name only on the layer's logs
  (`LayerLogTest.ShouldNumberNewLog_WhenOlderLogHasSameSecond`), not on the full telemetry files.
- **LMU's menus.** In LMU's menus, the shared memory exists but gets no updates, so the reader disconnected
  and connected again about every 5 s. Each connection started a file. In the OBS logs of three sessions
  with LMU (build 6e35c19c), 116 of the 130 files had no rows. Three more had one row, from the
  connection at the moment that LMU closed. Only the newest 10 files are kept, so these files pushed out
  the files of the races: after the last session, the folder had 9 files without rows and one with one row.
  Since pull request #104, the file starts at the second physics step after the reader connects. In the test
  with the fake LMU's `--menus`, two connections started no file, and the 10 older files stayed. The new
  start of the file was not checked with LMU.
- Not checked: LMU's own update rate and the size of its rows.

## The computed data

The G-meter's smoothing and highest values moved from the G-meter into the telemetry's G-force
analysis (`src\shared\telemetry\analyses\g_force_analysis.*`). Build: pull request #103. A
separate program ran the G-meter's earlier code and the analysis on the same samples, and compared the
values bit for bit:

| Source | Samples compared | Different values (+0 and -0 count as equal) |
|---|---|---|
| The 12 s demo lap, repeated for 120 s, at 100 samples a second | 12,001 | 0 |
| Recording A, with 2 driving sessions | 37,511 | 0 |
| Recording B, with 3 driving sessions | 62,914 | 0 |

- In each recording, the first sample had a lateral G of 0. The earlier code gave +0. The analysis's
  value, with its sign changed for the G-meter's axis, gave -0. These are equal as numbers, but not
  bit for bit. All other values were the same, bit for bit.
- **Cost in OBS.** With the fake LMU, a G-meter shown and a VR Mirror source shown with Debug on,
  the reader's footprint was 0.24% of one core, at 96 wake-ups a second. In a run with screenshots,
  it was 0.36 to 0.47%. Before the analysis, it was 0.34% and 0.51% with the full telemetry (two
  runs, "The full telemetry", above). The full telemetry got 100.1 rows a second. During the
  screenshots, the fake LMU published only 64 updates a second.
- The local files test passed. It covers the full telemetry file and the reader's connection to the
  fake LMU.
- Checked in OBS: the G-meter's demo. Not checked: the G-meter with LMU's telemetry, the same highest
  values in two G-meters, and the game's highest values after the demo stops.

## The corner analysis

The corner analysis (`src\shared\telemetry\analyses\corner_analysis.*`) applies the rules of a Python
reference script. The script is in the data folder, outside the repo, and was made on recordings of
one GT3 car. The car's limits and peak slip angle in the code come from that script's fit to the
same recordings, which had ABS and TC on: lateral 1.274 + 2.198e-4 v² G, braking 1.635 + 1.029e-4
v² G, with v in m/s, and a peak slip angle of 3.0° on both axles. Build: pull request #104.

- **Signs, in recordings A and B.** LMU's longitudinal ground speed is negative when the car goes
  forward. Each wheel's lateral ground speed is negative in left turns, with the same sign as the
  car's lateral velocity: the contact patch slides to the outside. The steering is negative in left
  turns, as LMU's header says. With these signs, the understeer angle (the front axle's slip angle
  minus the rear's, toward the turn) at more than 1 G is 0.5° at the median: toward understeer.
- **Against the reference script.** A separate program fed each row of the recordings to the
  analysis as a car sample.

  | Recording | Corners, reference script | Corners, analysis | Largest difference in the times of the lift, the slowest point, full throttle and the end | Largest difference in the under and over time |
  |---|---|---|---|---|
  | A | 21 | 21 | 0 s | 0 s |
  | B | 32 | 32 | 0 s | 0.01 s |

  - The 0.01 s comes from how each one counts the length of a moment: the analysis counts the time
    to the next sample, and the reference script counts 0.01 s for each sample.
  - The first version took the slowest point from the speed averaged over 0.25 s. It differed by up
    to 0.08 s from the reference script, which takes it from the speed of each sample.
- **The verdicts** in the 53 corners: 38 at the limit, 4 front slides on entry, 2 rear slides on
  entry, 2 spare grip under braking, 2 spare grip on exit, and one each of spare grip on entry,
  understeer on exit, front slide on exit, off road on exit and off road at full throttle. The
  reference script has no verdicts, so nothing was compared.
- Checked by the coach test: the analysis, as the reader runs it in OBS, with the fake LMU's corner
  scripts. Not checked: the analysis with LMU itself.

## The lap distance

LMU's lap distance (`mLapDist`, in the player's scoring) was measured in recording C: one GT3 car on one
track, 7 laps, 78,001 physics steps of 10 ms. Build: pull request #104.

- **Rate.** `mLapDist` changed 3811 times, every 200 ms at the median: 5 times a second. In
  comparison, the world position (`mPos`) changed in 97.6 % of the physics steps.
- **No delay.** Each new value of `mLapDist` was compared with the distance from the car's speed,
  for delays of -300 to 200 ms. Each difference was measured against the median of the differences
  of its 10 adjacent values. The best fit was no delay: the difference was 0.28 m rms, against
  0.38 m at 200 ms. Thus each new value is the distance at the step that has it. Between two values,
  the lap distance analysis adds only the distance from the speed.
- **Not the car's path.** In each full lap, `mLapDist` increased by 5749 to 5760 m. The distance from
  the car's speed, and from its world position, was 5723 to 5734 m: 0.4 to 0.5 % less. The game
  measures the distance along a fixed path of the track, not along the car's path. Thus the distance
  from the speed alone can move away from the game's value by a maximum of 30 m in a lap, and the
  game's values correct it 5 times a second.
- **The analysis on the recording.** Recording C was replayed through the analyses, as the reader runs
  them. When a new value came, the lap distance decreased by a maximum of 1.84 m.

## The corner reference

Recording C was replayed two times through the corner reference
(`src\shared\telemetry\analyses\corner_reference.*`). The second replay started with the zones and best
passes of the first. Build: pull request #104.

- **The zones.** The replay found 7 zones, with the corner rules of "The rear slide and the chicane at
  full throttle", below. The zones did not change in the second replay.
- **The first passes.** A zone ends halfway to the next corner, and the analysis closes the next
  corner only after the car leaves it. At that time, the car is already past the end of the zone
  before it. The first version did not end the zone pass through that zone, so the lap that found
  the zones had no passes. Now the corner reference ends that zone pass when it adds the next zone.
  The out lap holds the first passes of 5 zones. In lap 1, the passes from its third zone on have a
  best pass to compare with.
- **The best passes.** The sum of the best passes is 109.73 s. The best lap was 109.92 s.
- **The passes.** In laps 3 to 6, after 2 full laps had set the best passes, the passes were from
  0.08 s faster to 0.15 s slower than the best pass, except in the zone of a spin, where the pass
  was 1.16 s slower. For example, one pass of the last zone lost 0.15 s. It lost 0.10 s of it before
  the best pass's slowest point, with the brakes on 10 m earlier and a slowest speed 3.1 km/h lower.
  The pass with the spin was 0.10 s faster before the slowest point and lost 1.26 s after it, with a
  slowest speed 59 km/h lower.
- **In OBS with LMU** (build 6e35c19c), the corner reference found 6 zones on one track and 12 on another,
  and compared each later pass through a zone with that zone's best pass.

## The comparison with the best pass

The first version of the comparison assumed that each zone pass has a slowest point, a braking point and a
point of full throttle. For a point that a pass doesn't have, it used the zone's start, the slowest point
or the zone's end. Thus the overlay spoke differences that were not real, for example "Braked one hundred
and eighty four metres early". Session D is one session in OBS with LMU, with the overlay's lines in the OBS
log (build 6e35c19c). In session D, 20 of the 119 voice lines did not help the driver. 8 were for incidents.
10 were for the three zones whose best pass has no slowest point, and 2 stated a braking point for the zone
whose best pass has none. These zones are from the best passes at the end of session D. The rules below are
from pull request #104.

- **The slowest point.** In recording C, the speed on both sides of each real slowest point is at least
  54 km/h higher. In session D, on the track with 12 zones, three best passes have their lowest speed at the
  zone's edge. In one of them, the speed is 218 km/h at the edge and 219 km/h inside the zone. The limit of
  2 m/s (7 km/h) separates these three from the real slowest points.
- **The braking point.** On the same track, the best pass of a fourth zone has no braking point, because the
  driver did not brake.
- **Incidents.** In session D, the largest losses were 24.61, 11.84, 10.07, 8.93, 7.43, 6.10, 2.78 and
  1.78 s. The next one was 0.94 s, with the brakes on 170 m earlier. The spin in recording C lost 1.16 s.
  The limit is 1 s. A limit in percent of the best time does not separate the incidents from the other
  losses: the loss of 1.78 s was 8.4 %, and the loss of 0.94 s was 10.9 %.
- **The pass after an incident.** In session D, a zone pass came right after each of the 8 incidents. One of
  these passes lost 2.78 s, and is itself one of the 8. Of the other 7, 6 also lost time (0.14 to 0.86 s),
  because the car was still slow from the incident when the pass started. For example, one lost 0.86 s with a
  slowest speed 63 km/h lower. So a slower pass right after an incident is an incident too. The seventh pass
  was faster than its zone's best pass, so it became the best pass.
- **Full throttle.** The driver can touch full throttle for a moment and lift again. In 6 laps of two
  recordings, the first touch and the first full throttle that lasted 1.5 s were at different places in
  3 passes: 1002 and 1018 m, 2534 and 2576 m, 3952 and 3996 m. The 1.5 s come from the corner analysis, in
  which a lift less than 1.5 s after full throttle belongs to the same corner. A third rule was also tried:
  full throttle that lasts up to the zone's end. In a chicane, that point was up to 218 m after the first
  touch, because the driver lifts again for the second part.
- **Which rule agrees with the lost time.** In 29 passes, the correlation of the difference in full
  throttle with the time lost on exit was 0.63 for the first touch, 0.60 for 1.5 s and 0.53 for full
  throttle up to the zone's end. The first two are too close to decide between them. The 1.5 s rule was
  selected because it ignores the short touches. In session D, three passes in a row had full throttle 112,
  116 and 66 m after the best pass's. The corner reference kept that best pass only until a faster one, so it
  is not known if its full throttle was only a short touch.
- **The new rules on the recordings.** Recording C was replayed again. One zone, in which the car only
  accelerates at full throttle, has only the times, and the pass with the spin is an incident. The largest
  difference in full throttle is 68 m, and the recorded pedals confirm it: full throttle was at 5290 m in
  one pass and at 5221 m in the best pass. The best passes of session D were also replayed as passes that
  were 2 % slower, and compared with the originals. The three zones whose lowest speed is at the edge have
  only the times, and the fourth zone has no difference in the braking point.
- Not checked: the new rules in OBS with LMU.

## The rear slide and the chicane at full throttle

Two rules of the corner analysis were checked on recording C (45 corners), with a replay through the
analysis. Build: pull request #104.

- **The rear slide.** In recording C, the rear's lateral G was highest at a slip angle of 2.5 to
  3.0° (1.74 G), and fell above about 3.5°. The front's G still increased at 5°, so its peak is not
  known. The rule of 2 times the peak (6°) found a rear slide only twice in recording C. One corner
  had the rear at 4.0 to 4.7° and the front at 1.3 to 2.4°, with opposite lock, for 0.5 s on exit.
  The analysis found no slide there. Thus the rear is now also over when its slip angle is above
  3.5° and one of these is true: measured toward the turn, it is more than 2° larger than the
  front's, or the steering has opposite lock. The front's rule did not change.
- **The chicane at full throttle.** Before, a corner ended at the first moment after full throttle
  with the lateral G at 0.5 G or less. In a chicane at full throttle, that moment is where the
  lateral G goes through 0 G. The second part of the chicane then belonged to no corner. Thus a spin
  in it got no verdict. Now a corner ends only when the lateral G stays at 0.5 G or less for 0.5 s.
- **The verdicts of recording C**, before and after the two rules: 45 corners both times. At the
  limit: 41, then 34. Rear slides: 1, then 8. The corner with the slide on exit and the corner with
  the spin now have the verdict rear slide. The other verdicts did not change.
