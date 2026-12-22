# Telemetry (shared by both plugins)

This folder reads the game's telemetry: what the car is doing (acceleration, speed, steering,
pedals, ABS and TC, and each wheel's slip) and where the session is (practice or race, the start
lights, the finish). It also computes data from the car's samples, for example the smoothed G-force
that the G-meter shows. For each car and track, it keeps the fastest pass through each corner in a
file, and compares each new pass with it. These read the telemetry: the G-meter and the
Coach Overlay (Overlays), race auto-record, auto sync and the lap recorder for VR Mirror's demo. For
debugging, it also writes every field that the game publishes for the player's car to a file (the
full telemetry). Both plugins compile this folder in.

## Terms

| Term | Meaning |
|---|---|
| computed data | Data that the telemetry reader computes from the car's samples, one time for all the users that read it, for example the G-force ("The data that each user reads", below) |
| full telemetry | Every field that the game publishes for the player's car, written to a CSV file with one row each time the game publishes new data for the car, while a VR Mirror source is shown with Debug on |
| auto sync | How a VR Mirror source puts the game's sound in step with its view by itself. It times the ticks of LMU's menus against the items that light up under the pointer |
| output delay | How far VR Mirror's view runs behind the game: about 0.5 s with Look-ahead, none with Instant, and 0 while the source is hidden. The G-meter, the Coach Overlay, race auto-record and OBS's audio follow it |
| telemetry model | The one description of the car and the session that every game is turned into (`telemetry_model.h`) |
| under, over | Under: a moment of a corner in which the car uses less than 85 % of its grip, with no pedal fully pressed, no ABS or TC acting, and no quick change of the G. Over: a moment in which a tyre slides more than the analysis allows, or a wheel is off the road ("The corner data", below) |
| verdict | What the Coach Overlay shows after a corner: the finding (what happened, for example "Spare grip on entry") and the action (what to do, for example "Turn in earlier, carry more speed") |
| lap distance | The car's distance along the lap from the start line, in metres, at each sample of the car |
| zone | The part of the track around one corner: from halfway between the previous corner and this corner, to halfway between this corner and the next corner ("The data that each user reads", "The corner reference") |
| zone pass | One pass of the car through a zone, from the zone's start to its end |
| best pass | The fastest zone pass through a zone. A pass with 2 or more wheels off the road at any point does not count |
| incident | A zone pass that lost more than 1 s against the zone's best pass, for example because of a spin, a stop or a drive through the pit lane. If the next zone pass is also slower than the best pass of its zone, that pass is an incident too, because the car was still slow from the first one when the pass started |
| corner reference | The zones of one car on one track, and the best pass through each zone. The telemetry reader keeps them in one file for each car and track |
| corner script | One made-up corner, or a lift that does not count as a corner, that the fake LMU plays with `--corners` (`src\shared\telemetry\games\lmu\fake\corner_scripts.cpp`) |

## One reader for the whole of OBS

One thread in OBS reads the game, however many things need its telemetry and in whichever plugin they
are.

- **Where its data lives.** The reader writes each update from the game into a block of memory that both
  plugins open by name (`telemetry_area.*`). The block holds the last 10 s or so of updates. Reading
  holds nothing up: not the game, not the reader, not OBS's drawing.
- **When it runs.** The block also keeps a tally of what needs telemetry right now. Each G-meter on
  screen counts one, and so does each Coach Overlay on screen. Race auto-record counts one while it
  is switched on. A VR Mirror source counts one while it shows the game, for auto sync, and one while
  it records a lap. It also counts one while it is shown with Debug on, for the full telemetry ("The
  full telemetry", below). The first of these, in either plugin, starts the reader in its own
  plugin. The reader keeps running while the tally is above zero and stops by itself when it reaches
  zero.
- **When it logs.** The tally also counts which of those users have Debug on: a G-meter with its
  Debug ticked, a Coach Overlay with its Debug ticked, a VR Mirror source's auto sync or lap
  recording while that source has Debug on, a VR Mirror source that is shown with Debug on, and race
  auto-record while a source that has it ticked has Debug on. Each user calls `Telemetry::SetDebug`
  before `Telemetry::Acquire`, so that the reader knows on its first pass whether to log. The reader
  writes its lines to the OBS log only while at least one user has Debug on. Two kinds of line are
  always written: a failure, such as "telemetry: the other plugin is a different build", and the end
  of a full telemetry file.
- **When the reader moves to the other plugin.** The reader stops when no user in the two plugins
  reads the telemetry, or when its plugin unloads before the other plugin (OBS closing). Then the
  next user that reads the telemetry starts the reader again, in that user's plugin. Thus the reader
  can move from one plugin to the other while OBS runs.
- **Driving sessions** are numbered by the reader, and the number is kept in the shared block. So a new
  session is never seen just because the reader moved from one plugin to the other.
- **Different builds.** The block starts with a version number and its size. If the two plugins come
  from different builds and disagree, each reads the game on its own and the OBS log says so:
  "telemetry: the other plugin is a different build". Install both from one build.

With Debug on, the OBS log says which plugin runs the reader: "telemetry: reader started" and
"telemetry: reader stopped", with that plugin's tag (`[simoptix_vr_mirror]` or `[simoptix_overlays]`).

**Why one reader.** LMU's lock on its telemetry lets several readers take turns. LMU's signal for "new
data" is not documented as waking more than one waiting reader per update, so two readers might each
see only part of the updates. With one reader the question doesn't arise.

## The data that each user reads

Each user of the telemetry specifies the kinds of data that it reads when it holds the telemetry
(`Telemetry::Acquire` and `Telemetry::Release`, with a set of bits from `telemetry_data.h`). The tally
in the shared block counts the users of each kind.

| Kind | Data | Users |
|---|---|---|
| `kTelemetrySession` | The session (`Telemetry::SessionAt`) | The G-meter, race auto-record, auto sync, the lap recorder |
| `kTelemetryCar` | The car's samples, as the game publishes them (`CarData::sample`) | The G-meter: the pedals, ABS and TC |
| `kTelemetryGForce` | The computed G-force (`CarData::gForce`) | The G-meter |
| `kTelemetryFullFile` | The full telemetry, in its file ("The full telemetry", below) | A VR Mirror source that is shown with Debug on |
| `kTelemetryCorner` | The computed corner data (`CarData::corner`): the grip state of each moment, each corner's under and over time and verdict, and the last zone pass against the zone's best pass | The Coach Overlay |
| `kTelemetryLapDistance` | The computed lap distance at each sample (`CarData::lapDistance`) | None. The reader computes it while a user reads the corner data, because the corner reference needs it |

- **Computed one time, only while a user reads it.** The reader computes each kind of computed data
  only while at least one user reads that kind, or a kind that needs it: the corner data needs the
  lap distance. It computes the data on its own thread, one time for all the users of both plugins,
  at each sample of the car (`analyses\`). No user computes data from the telemetry. A user only
  reads the data.
- **Kept with its sample.** The shared block keeps the computed data of each sample with the sample
  (`CarData`). Thus a user that reads as of the moment that the view shows ("Matched to the view",
  below) gets the sample and its computed data of the same moment. `CarData::computed` specifies
  which kinds the reader computed for a sample. A sample that the reader got before a user started to
  read a kind has no data of that kind.
- **The state of an analysis.** Each kind of computed data has its analysis, which keeps its state
  from one sample to the next (for example, the highest values of the driving session). An analysis
  keeps its state while no user reads its kind, and continues from it when a user reads the kind
  again. The shared block keeps the analyses. Thus, when the reader moves to the other plugin, the
  analyses continue from the same state. The move of the analyses' state to the other plugin was not
  checked in OBS with LMU.
- **The G-force** is the force that the driver feels, in G, opposite to the car's acceleration. It
  points forward when the car brakes, and to the right when it turns left. It is smoothed with an
  80 ms filter, because the raw acceleration is noisy over kerbs. The analysis also keeps the highest
  value in each of the four directions, from the samples that it computed in the driving session.
  These values start again at 0 in a new driving session (`analyses\g_force_analysis.*`).
- **The corner data.** The corner analysis rates each moment against the grip limit of one GT3 car
  (below), not against a reference lap (`analyses\corner_analysis.*`, which has the rules). The first of
  these states that applies is the moment's state:
  - over: an axle's slip angle above 2 times the tyre's peak, or a wheel off the road. The rear is
    also over when its slip angle is above 3.5° and one of these is true: measured toward the turn, it
    is more than 2° larger than the front's, or the steering has opposite lock
  - at the limit: 85 % of the grip or more
  - not rated: below 85 %, but the throttle or the brake is fully pressed, ABS or TC acts, or the G
    changes at more than 1.5 G/s
  - under: all other moments

  A corner starts at the lift. When the throttle is full again, the corner ends at the first moment
  of 0.5 s in which the lateral G stays at 0.5 G or less. In a chicane at full throttle, the lateral
  G goes through 0 G in less than 0.5 s, so the chicane is one corner. The corner's data has its
  under and over time, and the stage (braking, entry, exit or full throttle) that holds most of each.
  At the corner's end, it also has a verdict. A lift less than 1.5 s after the throttle became full
  continues the corner, also when the corner has ended.

  Because a lift can continue an ended corner, the verdict is final only when the corner is closed
  (`CornerData::closed`). The corner closes when it has ended and the throttle has been full for 1.5 s or
  more. If it does not end, it closes at the next lift. At 100 samples a second, the G and the speed are
  averages over 25 samples (0.25 s) centred on the moment, and the rate of change needs one more sample.
  Thus a sample has the data of the moment 13 samples (0.13 s) before it (`CornerData::t`). The car's
  grip limits and its tyres' peak slip angle are fixed: those of one GT3 car
  (`.agents\skills\dev\findings\telemetry.md`, "The corner analysis"). With a different car, the verdicts
  are less accurate.
- **The lap distance.** The game can measure the lap distance less often than it sends samples. LMU
  measures it 5 times a second. Thus the analysis computes the distance at each sample
  (`analyses\lap_distance_analysis.*`). Each new measured value is the distance at the sample that
  contains it. Between two measured values, the computed distance increases with the car's speed. At a
  new lap, the computed distance starts again at 0 m, from the moment that the car crossed the start
  line. A measured value that is more than 100 m from the computed distance is ignored, because the
  previous lap's value can stay for a short time after the car crosses the start line. When three such
  values come in a row, the analysis uses the third one, because then the game has moved the car. The
  measurements are in `.agents\skills\dev\findings\telemetry.md` ("The lap distance").
- **The corner reference.** While a user reads the corner data, the reader compares each zone pass
  with the zone's best pass in the corner reference (`analyses\corner_reference.*`):
  - **The zones.** Each corner that the corner analysis closes adds a zone, if these are true:
    - The corner, from its lift to its end, overlaps no other zone's corner.
    - The lap distance is known at the lift and at the end, and both are on the same lap.
    - The end is within the lap's length, and the track has fewer than 64 zones.

    A zone starts halfway between the previous corner's end and its own corner's lift, and ends
    halfway between its corner's end and the next corner's lift. The first zone starts at the start
    line, and the last zone ends at the start line. A new zone between two zones moves the end of the
    zone before it and the start of the zone after it, so these two zones lose their best passes. In
    a recorded session, the zones did not change after the first lap
    (`.agents\skills\dev\findings\telemetry.md`, "The corner reference").
  - **The zone passes.** For each lap, the reader keeps a point every 2 m: the time from the lap's
    start, the speed and the pedals. When the car leaves a zone, its time through the zone is
    compared with the best pass's time (`CornerData::pass`). The time that the car lost is divided at
    the best pass's slowest point: before it and after it (in the log, "entry" and "exit"). The zone
    pass also has its differences from the best pass in the braking point, the slowest speed and the
    point of full throttle. In some zones, a pass does not have all three points:

    | Point | Where it is | When a pass does not have it |
    |---|---|---|
    | Slowest point | Where the speed in the zone is lowest | Before this place, or after it, the speed in the zone is never 2 m/s or more higher. An example is a zone that starts in the middle of a turn |
    | Braking point | Where the brakes first go on, up to the slowest point | The brakes are already on at the zone's start, or do not go on up to the slowest point |
    | Point of full throttle | Where the throttle first becomes full after the slowest point, and stays full for 1.5 s or up to the zone's end | After the slowest point, the throttle never becomes full, or it becomes full only for less than 1.5 s |

    A pass without a slowest point has neither of the other two points. A difference is known
    (`PassDifference::known`) only when both passes have the point. If the best pass has no slowest
    point, the zone pass has only its time and the time that it lost. The same is true of an incident.
    If only the zone pass itself has no slowest point, it also has the lost time before and after the
    best pass's slowest point.
    The measurements are in `.agents\skills\dev\findings\telemetry.md`, "The comparison with the best
    pass".
  - **The first zone passes.** The reader adds a corner's zone only when the corner analysis closes the
    corner, after the car has left it. The new zone also moves the end of the zone before it, to a
    point that the car can already be past. The reader then ends the pass through the zone before it
    at once. Thus the lap that finds the zones also has their first zone passes.
  - **The file.** The reader keeps the corner reference of each car and track in
    `%LOCALAPPDATA%\simoptix\references\corner_reference_<car> at <track>.bin`, where `<car>` and
    `<track>` are the game's names of the car's model and the track. It loads the file when the car
    or the track changes. It saves the changes at the start of each lap, before it loads the file of
    a different car or track, and when the game disconnects or the reader stops. It keeps the files
    of all cars and tracks. In the file's name, `_` replaces each character that a file name cannot
    have. A file that a build with a different file layout wrote is not read, and the corner
    reference starts empty. With Debug on, the OBS log has one of these lines when the reader loads
    the file:

    ```
    telemetry: corner reference for <car> at <track>: loaded, <n> zones
    telemetry: corner reference for <car> at <track>: new, 0 zones
    ```
  - **Limits.** The reader adds zones and best passes only while a user reads the corner data. It
    compares a pass only if the lap distance was known through the full zone. The corner reference does not
    take the weather into account. A pass on a wet track can be more than 1 s slower than a best pass from a
    dry track, even when the car did not spin or stop. That pass then counts as an incident.
- **The demo lap.** The G-meter and the Coach Overlay compute the data of their demo lap themselves
  (`demo_telemetry.*`), with the same analyses, because the demo plays without the reader.

## Matched to the view

VR Mirror's view runs behind the game by the output delay. The telemetry is handed out already matched
to it, so the G-meter, the Coach Overlay and auto-record never deal with the delay.

- **One moment for everything.** The telemetry works out which moment of the game the view is showing:
  the time now, less the delay VR Mirror publishes (`src\shared\program_delay.h`, 0 without its view on
  screen).
  - The match is only as good as that published delay, because nothing looks at the view's image.
  - The G-meter, the Coach Overlay and auto-record ask for that moment once per frame or check
    (`Telemetry::Shown`).
    They then read the car's samples up to it, and the session as it was then, from the last 10 s or
    so of the game's updates that the reader keeps, each stamped with the time it arrived.
- **Example.** With the view 1 s behind, the G-meter's dot shows the G-force from 1 s ago. Auto-record
  starts the recording at its first check after the moment the view shows reaches the start lights.
  That is 1 s after the game reached them, plus up to 0.25 s until that check, because it checks four
  times a second.
- **The moment only moves forward.** When the delay grows (the view starting, or switched to a smoother
  setting), the moment holds still until the clock catches up, so already shown data isn't shown again.
  When the delay shrinks (the view hidden), the moment jumps forward.
- **The demo lap** of the G-meter and the Coach Overlay (`demo_lap.*`, `demo_telemetry.*`) is not game
  data and has no view to follow. It plays in real time.

## The telemetry model

Every overlay reads the same description of the car and the session, whichever game it comes from
(`telemetry_model.h`):
- times in performance-counter seconds
- the car's axes as in ISO 8855 (x forward, y left, z up)
- SI units
- the car: its acceleration and velocity, the pedals, the steering, ABS and TC, and for each wheel,
  the ground's speed at its contact patch (forward and to the left) and whether the wheel is off the
  road (on grass, dirt or gravel)
- the session in plain terms: practice, qualifying or race, the formation lap, the start lights, green,
  and so on, plus the player's result
- the player's lap: its number, when the car crossed the line to start it, and whether the car is in
  the pits. VR Mirror's lap recorder finds the lap for its demo with it
- the car's position on the track, its lap distance as the game measures it, and the lap's length
- the names of the car's model and the track, as the game shows them

A tyre's slip angle is the angle between the wheel's forward direction and the direction of its ground
speed.

Each game's own reading code turns the game's units, axes and codes into these. For LMU that is
`games\lmu\lmu_convert.h` (LMU's car axes are +x left, +y up, +z rear). The overlays and the analyses
are written in the model's terms. A field is added to the model only when an overlay or an analysis
uses it.

## Games

Each game has its own reading code under `games\` (`game_adapter.h` says what it does). The reader runs
it.
- While no game is connected, the reader tries each listed game once a second and sleeps in between.
- Once one connects, the reader follows that game until it quits (for LMU, 5 s without an update).
- The OBS log says "telemetry: waiting for a game (Le Mans Ultimate)", "telemetry: connected to Le Mans
  Ultimate" and "telemetry: Le Mans Ultimate disconnected". Every 10 s while connected, it also logs the
  thread's footprint ("footprint: telemetry thread (Le Mans Ultimate) ...").

A game whose SDK can't be shipped (LMU) is compiled only when its SDK is found, and then defines
`HAVE_<GAME>`. LMU's headers are looked for in every Steam library (`games\lmu\find_lmu_sdk.ps1`).
`LMU_SDK` specifies their folder instead.

**The fake LMU** (`games\lmu\fake\lmu_fake.exe`) publishes made-up telemetry on LMU's interface while
LMU is closed, so the plugins read it exactly as they read the game. It refuses to run while LMU's
interface exists.
- It plays the demo lap for 60 s, or for the number of seconds on its command line. `--start` picks
  the lap time to begin at.
- With `--race` it also plays a race's scoring:
  - formation lap from 0 s
  - start lights from 5 s
  - green from 10 s
  - the checkered flag at `--finish` (default 30 s)
  - then the car slowing to a stop over 5 s

  `--session` picks LMU's session type (default 10, a race).
- With `--menus` it publishes one update and then nothing, as LMU does in its menus. The reader
  disconnects after 5 s without an update, and connects again.
- With `--corners` it plays the corner scripts (`games\lmu\fake\corner_scripts.*`) in place of the
  lap, after a straight of 4 s:
  - one made-up corner for each of the corner analysis's verdicts
  - a rear slide that stays below 6° (2 times the tyre's peak), but is over because the rear's slip
    angle is 2.5° more than the front's
  - two lifts that do not count as a corner: a short one, and one with little lateral G
  - two lifts that are one corner
  - a chicane at full throttle

  A script sets the car's G as a share of its grip at the corner analysis's own limits
  (`LateralLimitG`, `BrakingLimitG`), so it puts the car exactly at, under or over the limit. The
  coach test (`src\overlays\e2e\README.md`, "The coach test") checks the Coach Overlay's verdict for
  each.

  Then it plays 3 laps of a track with 3 corners at the limit, for the corner reference. In lap 2,
  the second corner's slowest speed is 3 m/s less than in lap 1. In lap 3, it is 3 m/s more than in
  lap 1. Then the car crosses the start line into lap 4, which ends lap 3's last zone. After 1 s on
  the straight, the car has no track again (a lap's length of 0), as in the corner scripts before
  the laps. Thus lap 4 has no zone passes. A zone pass on a straight at full speed would be faster
  than the passes of the laps, and would become the best pass.

  The scripts and the laps take about 205 s, so set the run time in seconds, for example
  `lmu_fake.exe 220 --corners`. With the default of 60 s, the fake LMU stops after the 8th script. It
  also publishes the player's lap: the lap's number and start time at each step, and the car's lap
  distance 5 times a second, in the scoring. The car's name is `lmu_fake car`, and the track's name is
  `lmu_fake`. `--start` then picks the moment of the scripts to begin at.

## The full telemetry

While a VR Mirror source is shown with Debug on, the reader writes the full telemetry to a file, for an
analysis of the car's data. No overlay reads the file.

- **The file.** `%LOCALAPPDATA%\simoptix\traces\full_telemetry_<time>_lmu.csv`, with the time when the
  file starts. A file that starts in the same second as an earlier file has a number after the time,
  starting at 2 (`full_telemetry_<time>-2_lmu.csv`), so it never replaces the earlier file.
  - A file starts at the second physics step that the game sends after the reader connects, if such a
    source is shown. If such a source is shown only later, the file starts then. It stops when the game
    disconnects, or when no such source is shown.
  - While LMU shows its menus, it sends no physics steps, so no file starts. The reader connects again
    about every 5 s, and a file for each connection would push the files of the races out of the newest 10.
    LMU can send one step as it closes, so the file waits for the second one.
  - The OBS log shows the file's path and how many older files were deleted ("full telemetry: ..."),
    and at its end, its number of rows ("full telemetry closed: ... rows").
  - The newest 10 files are kept. When a file starts, the oldest beyond 10 are deleted.
- **Who asks for it.** The tally counts the VR Mirror sources that are shown with Debug on, as the
  users of the kind `kTelemetryFullFile`. Each one is also a user of the telemetry with Debug on. The
  reader writes the file while at least one of them is shown, so the plugin that runs the reader
  writes it. Debug in a G-meter doesn't start the full telemetry.
- **Rows.** One row for each update of LMU that has a new physics step for the player's car
  (`mElapsedTime`), or a change in its scoring. So the rate of the rows is LMU's own rate. The fake LMU
  publishes 100 updates a second.
- **Columns.** The first line is the column header.
  - `t` is the time when the reader read the update, in performance-counter seconds, the clock of all
    the times in SimOptix's code.
  - `telemetry.<field>` is each field of LMU's `TelemInfoV01` for the player's car, in the order of
    LMU's header. Each wheel has its columns, `telemetry.mWheel[<i>].<field>`, in LMU's order of the
    wheels: front left, front right, rear left, rear right.
  - `scoring.<field>` is each field of the player's `VehicleScoringInfoV01`. These columns are empty
    while the player isn't in LMU's scoring.
  - A vector has three columns (`.x`, `.y`, `.z`), and an array has one column for each item (`[<i>]`).
    Text is in double quotes. A number is written with all its digits, so a value read back from the
    file is the same value. The values are in LMU's units and axes, not in those of the telemetry
    model.
  - LMU's reserved bytes (`mExpansion`, `mUnused`) aren't written. When the reader starts a file, it
    examines LMU's structs for bytes that no column holds, for example the fields of a newer LMU. The
    OBS log then says where they are: "full telemetry: LMU has fields that it doesn't write
    (TelemInfoV01: 8 byte(s) at 524)".
  - LMU's force feedback value and the scoring of the whole session (`ScoringInfoV01`) aren't in the
    file, because they aren't values of the car.
- **The driver.** The file contains the driver's name and Steam ID, from LMU's scoring. It stays on the
  PC.
- **Cost.**
  - The reader copies the update under LMU's lock, and formats the row after it lets go of the lock,
    in a buffer that it makes once.
  - The file has two threads of its own. One makes the file, deletes the oldest files and closes the
    file. The other writes the rows to disk (`src\shared\trace_writer.*`). So the reader doesn't wait for
    the disk while it reads the game. When the game disconnects, or the reader stops, the reader waits
    until the file's last rows are written. If the disk falls behind by 4 MB, rows are dropped, and the
    OBS log says how many when the file closes.
  - A row is 0.8 to 2.5 KB. At 100 updates a second, the file is 0.3 to 0.9 GB per hour. These sizes
    come from the fake LMU's rows and from rows in which each value has all its digits. They aren't
    measured with LMU.

## Files

| File | What |
|---|---|
| `telemetry.*` | What the overlays and auto-record call: hold telemetry while needed, and read it as of the view's moment |
| `shown_moment.h` | The moment the view shows |
| `telemetry_model.h` | The description of the car and the session that every game is turned into |
| `telemetry_data.h` | The kinds of data that the users read, and the car's data with its computed data |
| `analyses\` | The computed data: `car_analyses.*` runs the analysis of each kind that a user reads, `g_force_analysis.*` computes the G-force, `lap_distance_analysis.*` the lap distance, `corner_analysis.*` the corner data, and `corner_reference.*` the zones and their best passes |
| `reference_file.*` | Loads and saves the corner reference of each car and track |
| `telemetry_area.*` | The block of memory both plugins share |
| `telemetry_ring.*` | The recent updates in that block, read without waiting |
| `telemetry_reader.*` | The one reading thread |
| `session_count.h` | Numbers the driving sessions |
| `game_adapter.h`, `game_registry.*` | What each game's reading code does, and the list of games |
| `games\lmu\` | Le Mans Ultimate: reads its shared memory (`lmu_telemetry.*`), converts its terms (`lmu_convert.h`), writes the full telemetry (`lmu_full_telemetry.*`, with its columns in `lmu_full_telemetry_columns.*`) and finds its headers (`find_lmu_sdk.ps1`) |
| `games\lmu\fake\` | The fake LMU (`lmu_fake.cpp`, `CMakeLists.txt`), and its corner scripts (`corner_scripts.*`) |
| `demo_lap.*` | The made-up 12 s lap of the demos of the G-meter and the Coach Overlay. Its speed comes from its longitudinal G, and its steering and the tyres' slip angles from its lateral G |
| `demo_telemetry.*` | The demo lap with its computed data, for the demos of the G-meter and the Coach Overlay |
| `qpc_clock.h` | The clock every time is on |
| `CMakeLists.txt` | The source list both plugin builds use, and LMU's headers |
