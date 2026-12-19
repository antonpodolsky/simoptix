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

Build: 8f328dd. Checked with the fake LMU (`lmu_fake --race`) in the local files test's case
`pimax_game`, and with a separate program that formats rows. LMU itself wasn't running. The local
files test no longer has the case `pimax_game`. Its tests whose names start with
`FullTelemetryTest.` check the full telemetry now.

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
- **The file's disk work off the reader's thread.** Before 6622e6e, the reader's thread made the
  file, deleted the oldest files and closed the file. Each of these waits on the disk. So a slow disk
  would have held up the reader, and also the G-meter and race auto-record, which read its telemetry.
  Since 6622e6e, a thread of the file's own does this work (`lmu_full_telemetry.h`). How long the work
  took on the reader's thread wasn't measured.
- **Two files in one second.** Before 696a169, when a file stopped and the next one started in the
  same second, the next file got the same name, and opening it emptied the earlier file. Since 696a169,
  a file that starts in the same second as an earlier file has a number after the time
  (`shared\local_files.h`), and the trace writer never opens a file that exists. The local files test
  checks the numbered name only on the layer's logs
  (`LayerLogTest.ShouldNumberNewLog_WhenOlderLogHasSameSecond`), not on the full telemetry files.
- Not checked: LMU's own update rate and the size of its rows.

## The computed data

The G-meter's smoothing and highest values moved from the G-meter into the telemetry's G-force
analysis (`shared\telemetry\analyses\g_force_analysis.*`). Build: pull request #103. A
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
