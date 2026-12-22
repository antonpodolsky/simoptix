# SimOptix: Overlays (OBS plugin)

This plugin draws the game's telemetry and performance over the video, as three sources: **SimOptix:
G-Meter Overlay**, **SimOptix: Performance Overlay** and **SimOptix: Coach Overlay**. The plugin is
built against OBS 32.2.2 as `simoptix_overlays.dll`. The G-meter and the Coach Overlay work without
Pimax, also over a capture of a flat-screen game. The performance overlay needs the OpenXR API layer in
the game (`src\vr_mirror\frame_sources\openxr\README.md`).

## Terms

| Term | Meaning |
|---|---|
| output delay | How far VR Mirror's view runs behind the game: about 0.5 s with Look-ahead, none with Instant, and 0 while the source is hidden. The G-meter, the Coach Overlay, race auto-record and OBS's audio follow it |
| computed data | Data that the telemetry reader computes from the car's samples, one time for all the users that read it, for example the G-force (`src\shared\telemetry\README.md`, "The data that each user reads") |
| grip use | The car's G as a share of its grip limit at its speed. The limit is an ellipse of the car's lateral and braking limits, which increase with the square of the speed. 100 % is the limit |
| under, over | Under: a moment of a corner in which the car uses less than 85 % of its grip, with no pedal fully pressed, no ABS or TC acting, and no quick change of the G. Over: a moment in which a tyre slides more than the analysis allows, or a wheel is off the road ("What it shows") |
| verdict | What the Coach Overlay shows after a corner: the finding (what happened, for example "Spare grip on entry") and the action (what to do, for example "Turn in earlier, carry more speed") |
| zone | The part of the track around one corner: from halfway between the previous corner and this corner, to halfway between this corner and the next corner |
| zone pass | One pass of the car through a zone, from the zone's start to its end |
| best pass | The fastest zone pass through a zone. A pass with 2 or more wheels off the road at any point does not count |
| incident | A zone pass that lost more than 1 s against the zone's best pass, for example because of a spin, a stop or a drive through the pit lane. If the next zone pass is also slower than the best pass of its zone, that pass is an incident too, because the car was still slow from the first one when the pass started |
| corner reference | The zones of one car on one track, and the best pass through each zone. The telemetry reader keeps them in one file for each car and track |
| voice line | What the Coach Overlay speaks, when a voice is selected, after a zone pass that was 0.05 to 1 s slower than the zone's best pass, for example "Three tenths on entry. Braked eight metres early. Brake harder and shorter." |
| voice sample | The line that the Coach Overlay speaks when the user selects a voice, so that they hear how the voice sounds: "Three tenths on entry. Braked twelve metres early. Brake harder and shorter." |
| speech program | `simoptix_speech.exe`, which speaks the voice lines and the voice sample with Kokoro v1.0, a voice model that runs on the PC's CPU. The Coach Overlay starts it and ends it (`src\overlays\speech\README.md`) |
| headroom | The part of a frame's time budget left on the CPU or the GPU: 100 × (budget − time) / budget, in percent, where the budget is one frame's time at the target rate. Negative when a frame takes longer than its budget |

The stabilized headset view comes from a separate plugin, VR Mirror
(`src\vr_mirror\obs_plugin\README.md`). When both are installed, they share two things through memory
that each opens on its own:
- the output delay of the VR Mirror source on screen (`src\shared\program_delay.h`)
- the game's telemetry, read once for both and handed out already matched to the moment the view
  shows (`src\shared\telemetry\README.md`)

While a VR Mirror source is shown, its view trails the game by the output delay. The G-meter and the
Coach Overlay stay in step with the view: they show what the car was doing at the moment of the game
that the view shows. The telemetry works out that moment from the delay that VR Mirror publishes,
and does not look at the view. Without VR Mirror the delay is 0.

## Folders

| Folder | What |
|---|---|
| `obs_plugin\` | The OBS module (`plugin.cpp` registers the sources), the DLL's version resource (`version.rc`), `CMakeLists.txt`, and the icons OBS shows beside the sources (`data\icons\`, one SVG for OBS's dark themes and one for its light themes) |
| `gmeter\` | The G-meter: the source (`gmeter_source.cpp`), its two themes (`meter_theme.h`: Chrono in `meter_chrono.*`, OLED in `meter_oled.*`), the dot both draw (`meter_dot.*`), the values it draws (`meter_view.h`), and its image layers, embedded by `gmeter.rc` from `design\` |
| `performance\` | The performance overlay: the source (`performance_source.cpp`), its Chrono and OLED themes (`performance_theme.*`), where each reading is (`performance_layout.h`), what each cell shows (`performance_view.*`), and its image layers, embedded by `performance.rc` from `design\`. The frame times it reads are in `src\shared\performance\` |
| `coach\` | The Coach Overlay: the source (`coach_source.cpp`), its Chrono and OLED themes (`coach_theme.*`), what it shows of the corner and the verdict's words (`coach_view.*`), what it logs, speaks and shows as it reads the telemetry (`coach_reports.*`), its voice line and its voice sample (`coach_voice.*`), its **Voice** setting (`coach_voice_setting.*`), the client that starts the speech program and sends it the lines (`speech_client.*`), and its image layers, embedded by `coach.rc` from `design\`. The corner analysis that it reads is in `src\shared\telemetry\analyses\` |
| `speech\` | The speech program (`speech\README.md`) |
| `common\` | What any overlay can reuse: shapes (`meter_draw.*`), labels (`meter_text.*`), image layers (`meter_image.*`), the box on the canvas that keeps an overlay drawn at its shown size and places a new one (`overlay_box.*`), and the 1:1 properties preview (`properties_preview.*`). Text is rasterised by `src\shared\text_raster.*`, which VR Mirror uses too |
| `e2e\` | The plugin's end-to-end tests: those of the Performance Overlay, of the Coach Overlay and of the speech program (`e2e\README.md`) |

The demo lap that the G-meter and the Coach Overlay can play without the game is in
`src\shared\telemetry\demo_lap.*`, beside the telemetry it stands in for.

## Install

1. Build SimOptix with `tools\build\build.ps1`. `CONTRIBUTING.md`, "Build", has the steps and what
   the build needs. Then close OBS, and run this from the repo's root:

   ```
   cmake --install build --component simoptix_overlays
   ```

   It copies these files:
   - the plugin, to `C:\ProgramData\obs-studio\plugins\simoptix_overlays\bin\64bit`
   - the plugin's `manifest.json`, to `data` beside `bin`. OBS 32 reads the plugin's name and version
     from it
   - the sources' icons, to `data\icons`. OBS 32.2 and later show them beside the sources
   - the speech program, with the files that it needs, to the `speech` folder in `data`

   If you use the VR Mirror plugin, install it from the same build.
2. In OBS, add a **SimOptix: G-Meter Overlay**, a **SimOptix: Performance Overlay** or a **SimOptix:
   Coach Overlay** source.

Reading LMU needs its telemetry headers from the game's folder at build time, because their licence
doesn't allow copying them into this repo. The build finds the game in any Steam library. A build
without the headers says so and reads no game, and the demo lap still plays.

Crash dumps of either plugin go to `%LOCALAPPDATA%\simoptix`, at most two per OBS session. The newest
10 crash dumps are kept. When OBS starts, the plugins delete the oldest beyond 8, so that session's two
still fit. The OBS log says how many they deleted. A dump made in the same second as an earlier dump has
a number after the time, starting at 2, so it never replaces the earlier dump. The OBS log marks this
plugin's lines `[simoptix_overlays]`.

The plugin writes its version to the OBS log when OBS loads it
(`[simoptix_overlays] loaded, version 0.1.0`). Windows shows the same version in the DLL's
Properties, under Details. A build of a release shows
its number (`0.1.0`). Any other build adds the commits since that release and the commit
(`0.1.0+12.gabc1234`).

## G-Meter Overlay

The G-meter is a friction circle (G-G meter) drawn from LMU's telemetry, like an in-car G-meter. It
has two themes, picked by its **Theme**.

**Chrono** looks like a physical instrument:
- a black bezel
- a dark face with 1G, 2G and 3G rings under domed glass
- brake and throttle bars just inside the 3G ring
- a window under the centre that shows the live G

**OLED** looks like a self-lit display:
- a solid black disc with a thin edge and a soft dark halo
- 1G and 2G rings of small dots, and a solid 3G ring
- segmented brake and throttle bars just outside the 3G ring
- no bezel, glass or live G

### What it shows

- **The dot** shows the force. Its direction from the centre is the direction of the force, and its
  distance is the amount, against the 1G, 2G and 3G rings.
- **The force the driver feels,** as in-car G-meters show it. Braking moves the dot forward (up), and a
  left turn moves it right.
- **The dot is lightly smoothed** (an 80 ms filter), because raw acceleration is noisy over kerbs.
- **The comet tail** is the dot's last second, shrinking and fading. It shows how braking blends into
  cornering.
- **The highest G** reached in each direction (braking, acceleration, left, right) stands outside the
  outer ring. It resets when a new driving session starts (the game's session or track changes, or the
  session restarts). All G-meters show the same values. The values come only from the time while at
  least one G-meter was shown. The demo has its own highest values (**Start demo / Stop demo**,
  below).
- **Brake and throttle** fill two faint tracks near the 3G ring: brake on the left in red, throttle on
  the right in green. While ABS or TC intervenes, its bar turns a darker red or green. On OLED the
  bars light in 40 steps, one segment of the track at a time.

The scale is fixed at 3 G, as the rings are in the image.

### How it is drawn

Everything that never moves is one of the design's image layers (`gmeter\design\`, embedded in the
plugin by `gmeter.rc`):
- **Chrono:** a base layer with the bezel, face, rings, notches and pedal tracks, and a glass layer. The
  glass is a crescent-shaped reflection whose lower edge fades out.
- **OLED:** one layer with the display, rings, centre point and pedal tracks.

The plugin scales each layer once to the source's size with a high-quality filter and draws it 1:1.
Scaling takes about 20 ms on OBS's graphics thread, once, when the source is created, its size changes
or its Theme changes. The layers are 960 px, so the meter is sharpest up to that size.

The dot (with a glow), its tail, the bars and all the text are drawn live, over the base layer and
under Chrono's glass. The text is the numbers and the 1G, 2G and 3G ring labels.
- The dot, its glow and its tail are the same in both themes. The tail is a slightly warmer orange than
  the dot, so the dot stands apart from it.
- The live G and the highest values use the font's tabular digits, placed by their digit cells, so the
  digits don't shift as the values change.
- Chrono's live G is centred on its window to a fraction of a pixel, then 0.8 design px right (half a
  pixel at size 300), which looks centred.

**Text** is rasterised with DirectWrite (`src\shared\text_raster.cpp`) at the size it is shown and drawn
1:1:
- grayscale anti-aliasing, because ClearType's colour fringes don't survive a video encode
- outlines grid-fitted vertically, so horizontal strokes land on whole pixels
- a slight contrast boost, so light strokes on the dark face don't read thin
- one weight heavier below 9 px

Rebuilding the four highest values and the live G at once takes 0.3–0.6 ms on the graphics thread.

### Properties

- **Theme:** **Chrono** or **OLED**. Chrono is the default.
- **Start demo / Stop demo:** the meter plays a made-up 12 s lap instead of the game's telemetry. It
  lets you see the meter or set it up without driving. The lap has:
  - full braking from about 2.4 s, with ABS at about 3 s
  - a long left-hander
  - an exit with TC at about 6.5 s
  - a shorter brake into a right-hander

  The demo works with or without the game running. It isn't saved, so it is off again when OBS
  restarts. Starting or stopping it clears the tail. The demo has its own highest values, which start
  at 0 each time that the demo starts, so demo numbers never mix with real ones. When the demo stops,
  the meter shows the game's highest values of the driving session again. It shows them also while
  the game publishes no new samples of the car, for example while the game is paused or the player
  has no car. Not checked in OBS with LMU. The lap is in `src\shared\telemetry\demo_lap.cpp`.
- **Debug:** while it is ticked, the G-meter writes its lines to the OBS log, and so does the telemetry
  reader while the G-meter is shown (`src\shared\telemetry\README.md`). With Debug off, the plugin writes
  only its version when OBS loads it, and a line when something fails, such as "overlay image ...
  couldn't be read from the plugin".

Everything else is fixed in the code: the G-force in `src\shared\telemetry\analyses\g_force_analysis.cpp`,
and the rest in the constants at the top of `gmeter_source.cpp`:
- The dot shows the force the driver feels.
- The dot is smoothed over 80 ms.
- The tail is 1 s long.
- Brake, throttle, ABS and TC are always shown.

### Placing it in a scene

Add it to the scene above the VR Mirror source.
- A new G-meter starts in the bottom-right corner, sized in proportion to the canvas: 300 px on
  1920x1080 and 400 on 2560x1440. At 1080 its box sits 16 px from the right edge and 11 from the
  bottom. Move or resize it like any overlay.
- It always draws itself at the size it is shown on the canvas, so it stays sharp at any size. When the
  canvas changes, OBS keeps it in proportion. With Debug on, the OBS log says the size it draws at
  ("drawn at 400 x 400 px").
- While you drag its size, it shows the last build stretched and rebuilds 0.3 s after the drag stops.
- Leave its scale filtering at **Disable** and leave it uncropped. OBS draws a cropped or filtered item
  at its base size first (300 px) and then stretches that.
- Its **Properties** window resizes itself when it opens, whatever size it was left at. The preview
  then shows the meter at exactly its size on the canvas (1:1), and again if that size changes while
  the window is open. The window moves up or left if it would leave the screen. With Debug on, the log
  says "properties preview ... (1:1)". OBS has no way for a source to find which window shows its
  properties. So the plugin takes the window OBS activates as it opens them, with the source's name in
  its title. This works in any OBS language.

## Performance Overlay

The performance overlay shows the game's frame rate and how much of each frame's time is left on the
GPU and on the CPU. It has two themes, **Chrono** (a dark bezel with a sunken face under glass) and **OLED** (a black display with
segmented bars). Three cells sit side by side:

| Cell | Reading | Bar and colour |
|---|---|---|
| FPS | The game's frames in the last second | No bar. Red when the frame rate is more than 2 below the target |
| GPU HR | GPU headroom, % | Fills with the headroom. Green from 10%, amber from 5%, red below 5% |
| CPU HR | CPU headroom, % | As GPU HR |

- **The target** is the headset's refresh rate, as the headset's runtime reports it to the game. A
  frame's budget is one refresh: 11.1 ms at 90 Hz. 34% GPU headroom means the GPU finished each frame
  with 3.8 ms of that left.
- **The GPU time** of a frame runs from the game's start of the frame to its hand-over to the
  headset, on the graphics card. **The CPU time** runs from the moment the runtime lets the game start
  a frame to when the game asks to start the next.
- **A negative headroom** is shown as it is ("-17%"), with an empty bar. The frame took that much longer
  than its budget.
- **A red reading** turns its number red too, because green and red differ mostly in hue.
- **The readings change once a second.** Each is the average of the last whole second.
- **A reading that isn't known shows as `--`.** For GPU HR and CPU HR, the bar is then empty.
  - All three readings are unknown without the game, without the API layer, in a game whose OpenXR
    session doesn't use Direct3D 11, and in the first second after the source is shown.
  - CPU HR is unknown when the game starts its next frame before it has ended the current one, which
    cuts its CPU time short.
  - GPU HR is unknown:
    - in a game that draws its images with another graphics API or on another device, and only hands them
      over with Direct3D 11. There the layer can time only the hand-over.
    - in any other game, until it draws its first scene.
    - when the game begins its frames on one thread and ends them on another, without protecting its
      graphics device for that.

### Where the numbers come from

The OpenXR API layer times the game's frames, and only while a Performance Overlay source is shown.
The source signs in a small piece of shared memory (`src\shared\performance\performance_share.h`), and
the layer stops timing 1.5 s after it stops signing. While it times, the layer reads the clock three
times per frame and puts two timestamps in the game's graphics queue. Until one frame draws a scene on
the graphics device that the layer times, the layer also counts what each frame draws on that device
(`src\vr_mirror\frame_sources\openxr\README.md`).

With Debug on, the plugin logs when it finds the layer's frame times ("performance: reading the game's
frame times").

### How it is drawn

The bezel, face, dividers, empty bar tracks and Chrono's glass are the design's image layers
(`performance\design\`, embedded by `performance.rc`), scaled once to the source's size and drawn 1:1.
The labels, readings, % and bar fills are drawn live between them, in Bahnschrift. Text is rasterised
at the size shown as the G-meter's is, with the readings in tabular digits placed by their digit cells,
so they don't shift as the numbers change.

### Properties

- **Theme:** **Chrono** or **OLED**. Chrono is the default.
- **Debug:** while it is ticked, the performance overlay writes its lines to the OBS log, and the
  OpenXR layer writes its own log while the overlay reads the layer's frame times
  (`src\vr_mirror\frame_sources\openxr\README.md`). With Debug off, the plugin writes only its version
  when OBS loads it, and a line when something fails.

### Placing it in a scene

- A new performance overlay starts in the top-right corner, sized in proportion to the canvas: 208 ×
  109 px on 1920x1080. Its bezel's right edge sits 47 px from the canvas's right edge, in line with the
  G-meter's rim, and its top 42 px from the top. Move or resize it like any overlay.
- It draws itself at the size it is shown on the canvas, and OBS keeps it in proportion when the canvas
  changes, as for the G-meter. With Debug on, the OBS log says the size it draws at ("Performance
  Overlay: drawn at 416 x 218 px").
- Its box has room for the shadow round the bezel, more below than above.
- Leave its scale filtering at **Disable** and leave it uncropped, as for the G-meter.

## Coach Overlay

The corner analysis rates each moment of a corner against a grip limit, not against a reference lap.
The limit is that of one GT3 car ("What it shows"). The Coach Overlay shows the result, and after the corner
it shows what to change. Separately, the telemetry reader compares each zone pass with the zone's best
pass. When the car leaves a zone in which a corner counted, the overlay shows the pass's time against
the best pass. When a voice is selected in the **Voice** setting, the overlay also speaks after each
zone pass that was 0.05 to 1 s slower: the time lost, the main cause and what to change. It has the
performance overlay's two themes, **Chrono** and **OLED**. The corner analysis is computed data
(`src\shared\telemetry\README.md`, "The data that each user reads").

### What it shows

A lift (throttle below 98 %) starts a corner. The corner counts only when the lift lasts 0.5 s or more
and the lateral G gets to 0.8 G. Once the throttle is full again, the corner ends when the lateral G
stays at 0.5 G or less for 0.5 s. The end is the first moment of that 0.5 s. In a chicane at full
throttle, the lateral G goes through 0 G in less than 0.5 s, so the chicane is one corner. A new lift
less than 1.5 s after the throttle became full continues the same corner.

- **The trace** shows the last 12 s in 200 columns. Its right edge is the moment that the overlay
  shows, so the trace moves to the left as time goes on. The tyre's peak, in the table, is the slip
  angle at which it has the most grip. A column shows its worst moment. The table lists the states with
  the worst one first, and Not rated last:

  | State | Rule | Column |
  |---|---|---|
  | Over | An axle's slip angle above 2 times the tyre's peak, or a wheel off the road. The rear is also over when its slip angle is above 3.5° and one of these is true: measured toward the turn, it is more than 2° larger than the front's, or the steering has opposite lock | Red, above the line. Its height increases with the slip angle, from 1 to 3 times the peak. Off the road: full height |
  | Under | Grip use below 85 %, neither pedal fully pressed, ABS and TC not acting, and the G changes at 1.5 G/s or less | Amber, below the line. Its depth increases as the grip use decreases from 100 % to 50 % |
  | At the limit | Grip use 85 % or more | Green, just below the line, in the faint band round it |
  | Not rated | Grip use below 85 %, but a pedal is fully pressed, ABS or TC acts, or the G changes at more than 1.5 G/s | White, at 16 % opacity, with the same depth as Under |

- **The stage line** above the trace runs from the lift to the trace's right edge, or to the corner's
  end. It moves to
  the left with the trace, and its start goes out of view at the trace's left edge. Its notches mark
  the turn-in, the slowest point and full throttle, and cut it into four stages: braking, entry,
  exit and full throttle. The turn-in is where the steering first gets to 30 % of its largest value
  before the slowest point. The analysis confirms the slowest point 0.3 s after it, because until then
  the car can become slower again. It confirms it sooner when the throttle gets full or the corner ends.
  It needs the slowest point to find the turn-in, so both notches appear at that time. Until then, it
  cannot separate braking from entry, and the rows count all the time from the lift as entry. Notches
  stay at least 2 columns apart.
- **During the corner, the UNDER and OVER rows** show the under and over time as a share of the
  corner's time from the lift. Under time is counted only up to full throttle. Each row also shows
  the stage that holds most of that time, for example "On entry". The OVER row also shows the kind
  of over, for example "Front slide on exit". A share turns amber (under) or red (over) when one
  stage holds 0.3 s or more of that time. Before the first corner, the rows show a dash.
- **After the corner, the verdict** replaces the rows: the finding in the colour of its state (amber,
  red or green), with its share, and below it the action. At the limit has no share. The finding's stage
  is marked in the same colour on the stage line. The verdict stays until the next corner counts, or
  until a new lift continues the same corner. Then the rows come back.
- **When the car leaves the corner's zone, the time** replaces the verdict's share. It is the
  difference between the time through the zone and the zone's best pass, for example "+0.15 s"
  (slower) or "–0.04 s" (faster). It is in the finding's colour. The first pass through a zone has no
  best pass to compare with, so the verdict keeps its share. If no corner counted in the zone, for
  example because the car was slow, the last verdict stays as it is. The corner analysis finds a
  corner's end up to about 0.6 s after the end. If the car leaves the zone between the two, the verdict
  appears after the car left the zone, with the time in place of the share. The telemetry reader keeps
  the zones and their best passes for each car and track (`src\shared\telemetry\README.md`, "The corner
  reference").

The finding comes from the under time or the over time. Only a time with 0.3 s or more in one stage
counts, and when both count, the larger one decides. The finding's stage is the stage that holds
most of that time. When neither counts, the finding is At the limit. Under time is understeer when
the front axle's slip angle is more than 1° above the rear axle's, on average over that stage. Under
time in the braking stage is always spare grip.

The findings and their actions:

| Finding | Action |
|---|---|
| At the limit | No action |
| Spare grip under braking | Brake harder and shorter |
| Spare grip on entry | Turn in earlier, carry more speed |
| Understeer on entry | Less lock: the front is scrubbing |
| Spare grip on exit | Full throttle sooner |
| Understeer on exit | Rotate the car, then full throttle |
| Understeer on exit, with the brake still on at the slowest point | Brake off before the slowest point |
| Front slide under braking or on entry | Turn in slower, with less lock |
| Front slide on exit or at full throttle | Less lock before the throttle |
| Rear slide under braking or on entry | Release the brake more slowly |
| Rear slide on exit or at full throttle | Less throttle, later |
| Off road, in any stage | Less entry speed, or a later apex |

The car's grip limits and its tyres' peak slip angle are those of one GT3 car, fitted to recordings
of its laps (`.agents\skills\dev\findings\telemetry.md`, "The corner analysis"). With a different
car, the verdicts are less accurate. The over state comes only from the slip angles and from wheels
off the road, so a locked or spinning wheel is not over.

### What it says

When a voice is selected in the **Voice** setting, the Coach Overlay speaks a voice line when the car
leaves a corner's zone, if the zone pass was 0.05 to 1 s slower than the zone's best pass. The first
pass through a zone has no best pass to compare with, so it gets no voice line. An incident gets no voice
line, because its time does not show how the driver drove the corner. A new voice line cuts off the voice
line or the voice sample that the overlay is still speaking.

The Coach Overlay speaks voice lines only while OBS shows it. It ignores each zone pass that ends while
OBS hides the overlay or while the demo lap plays. For such a pass, the overlay speaks no voice line,
shows no time and writes no line to the log, even after OBS shows the overlay again or the demo stops.

The speech program speaks the voice lines and the voice sample with Kokoro, a voice model that runs on
the PC's CPU. They play on Windows' default audio device, for example the headset. The recording and the
stream have them only when OBS captures that device.

A voice line follows the output delay, as the rest of the overlay does. The driver hears it one output
delay after the car leaves the zone, plus about 0.3 s. The speech program needs that time to make the
first sentence (`src\overlays\speech\README.md`).

When the user selects a voice in the properties, that voice speaks the voice sample one time, even when
LMU does not run or OBS does not show the overlay. The voice sample starts when the speech program is
ready, about 2 s after the selection, or after the download of the voice model ("Properties"). If the
user selects another voice before the speech program is ready, only the last voice speaks. **Off** cuts
off the voice sample, and so does Cancel in the properties window when it restores the previous voice.
The Coach Overlay speaks no voice sample when OBS loads the scene, or when the user changes a different
setting.

The voice line has these parts, in this sequence. Each voice line has the first part:

- The time that the pass lost, rounded to a tenth of a second: "One tenth", "Three tenths", "One second".
- The part of the zone in which the pass lost more of the time: "on entry" or "on exit". The entry part
  is the zone up to the best pass's slowest point, and includes the braking. The exit part is the zone
  after that point. These two parts are different from the stages of the stage line. If the best pass
  has no slowest point (`src\shared\telemetry\README.md`, "The corner reference"), the voice line does not
  say "on entry" or "on exit", and has no cause.
- One cause in that part, when it meets its condition in the table that follows. The values are first
  rounded to whole metres and whole km/h, as the voice line states them. Both this pass and the best pass
  must have the point that the cause compares. For example, if one of them has no braking point, the
  braking point is not a cause.
- The action of the corner's verdict, if the corner ended in this zone pass and its verdict has an action.
  If no corner counted in the zone, for example because the car was slow, the voice line has no action.
  It also has no action if the car leaves the zone before the corner analysis finds the corner's end
  ("What it shows").

For example: "Four tenths on exit. Full throttle twelve metres later. Full throttle sooner."

| Cause | Condition | Words, for example |
|---|---|---|
| Braking point | On entry: 5 m or more before the best pass's braking point | "Braked eight metres early." |
| Full throttle | On exit: 5 m or more after the best pass's full throttle | "Full throttle twelve metres later." |
| Slowest speed | On entry when the braking point is not a cause, or on exit when full throttle is not a cause: 3 km/h or more lower than the best pass's slowest speed | "Slowest speed four kilometres an hour lower." |

The numbers are in words, because the voice model cannot read digits. The overlay speaks a number above
999 as 999.

### How it is drawn

The bezel, the face, the faint band round the line, and Chrono's glass are the design's image layers
(`coach\design\`, embedded by `coach.rc`), scaled once to the source's size and drawn 1:1, as the
performance overlay's are. The trace, the line, the stage line, its notches and all the text are drawn
live between them. The labels and shares are in Bahnschrift, with the shares in tabular digits, and the
rows' stage text and the verdict in Bahnschrift SemiCondensed.

### Properties

- **Theme:** **Chrono** or **OLED**. Chrono is the default.
- **Start demo / Stop demo:** the overlay shows the same demo lap as the G-meter
  (`src\shared\telemetry\demo_lap.cpp`) in place of the game's telemetry. The lap has a left-hander and
  a right-hander. The overlay counts them as one corner of 9.4 s, because the lift for the second
  comes less than 1.5 s after the throttle became full. Its verdict is spare grip on exit. The demo
  works with or without the game running. It is not saved, so it is off again when OBS restarts. When
  you start or stop the demo, the overlay clears the trace, the rows and the verdict. After a stop, the
  overlay shows the car's most recent corner in the game again when the game sends new data of the car.
- **Voice:** **Off** (the default), or one of the American and British voices in the list ("What it
  says"). One voice model (366 MB) has all the voices. The speech program downloads it when a voice is
  selected for the first time, and the Coach Overlay speaks nothing until the program is ready. The
  speech program takes about 500 MB of memory while a voice is selected.

  When the speech fails, the OBS log states the cause. What to do depends on the cause:
  - The audio device failed, or the voice model made no speech for a voice line: do nothing. The speech
    program continues with the next voice line.
  - The speech program's file is missing: close OBS, install the plugin again, and start OBS.
  - Any other failure, for example a download that stopped or a crash of the speech program: change any
    setting of the source, or restart OBS. The speech program then starts again.
- **Debug:** while it is ticked, the Coach Overlay writes its lines to the OBS log, and so does the
  telemetry reader while the overlay is shown (`src\shared\telemetry\README.md`). The Coach Overlay
  writes each corner when its verdict can no longer change: when the corner has ended and the throttle
  has been full for 1.5 s or more, or, if the corner does not end, at the next lift:

  ```
  [simoptix_overlays] Coach Overlay: corner 3: 4.15 s, under 0.69 s, over 0.00 s: Spare grip on entry, 17 %: Turn in earlier, carry more speed
  ```

  If the verdict of the car's most recent corner became final while OBS hid the overlay or the demo
  played, the overlay writes that corner afterwards, if the telemetry still has it.

  It also writes each zone pass when the car leaves the zone, except the zone passes that it ignores
  ("What it says"). The line has the pass's differences from the zone's best pass. A negative
  difference is the opposite: "-2.0 m later" is 2.0 m earlier. Each difference compares a point
  of the two passes, for example the braking point. If this pass or the best pass does not have that point
  (`src\shared\telemetry\README.md`, "The corner reference"), the line leaves out the difference. If the
  best pass has no slowest point, the line has only the pass's time and the time that it lost, as for zone 3
  below. The line of the first pass through a zone ends with ", the first pass". The
  line of a later pass that becomes the zone's best pass ends with ", the best pass". The line of an
  incident has only the pass's time and the time that it lost, and ends with ", an incident":

  ```
  [simoptix_overlays] Coach Overlay: zone 2: 7.02 s, the first pass
  [simoptix_overlays] Coach Overlay: zone 2: 7.08 s, +0.07 s (entry +0.06 s, exit +0.01 s), brakes +0.0 m earlier, slowest speed +10.4 km/h lower, full throttle -2.0 m later
  [simoptix_overlays] Coach Overlay: zone 2: 6.95 s, -0.07 s (entry -0.05 s, exit -0.02 s), brakes +0.0 m earlier, slowest speed -10.6 km/h lower, full throttle +6.0 m later, the best pass
  [simoptix_overlays] Coach Overlay: zone 3: 7.31 s, +0.21 s
  [simoptix_overlays] Coach Overlay: zone 2: 9.10 s, +2.15 s, an incident
  ```

  When a voice is selected, the Coach Overlay also writes:
  - the words of the voice sample, when the user selects a voice
  - the progress of the download of the voice model, soon after it starts (0 %) and at each 10 % after it
  - "ready", when the speech program can speak
  - "sample spoken" or "sample cut off" for the voice sample, with the time from "ready" to its first
    sound
  - each voice line, with "(not spoken)" at the end when the speech program did not take the line, for
    example because the program was not ready
  - "spoken" or "cut off" for each voice line, with the time from the voice line to its first sound

  ```
  [simoptix_overlays] Coach Overlay: voice sample: Three tenths on entry. Braked twelve metres early. Brake harder and shorter.
  [simoptix_overlays] Coach Overlay: speech: downloading the voice model: 10 %
  [simoptix_overlays] Coach Overlay: speech: ready
  [simoptix_overlays] Coach Overlay: speech: sample spoken (first sound after 0.30 s)
  [simoptix_overlays] Coach Overlay: voice: Three tenths on entry. Braked eight metres early. Brake harder and shorter.
  [simoptix_overlays] Coach Overlay: speech: spoken (first sound after 0.29 s)
  ```

  When the speech fails, a line that starts with "Coach Overlay: speech failed:" states the cause, also
  with Debug off. The **Voice** setting above states what to do then.

  With Debug off, the plugin writes only its version when OBS loads it, and a line when something
  fails, for example the speech.

### Placing it in a scene

- A new Coach Overlay starts at the right, below the performance overlay, sized in proportion to the
  canvas: 208 × 133 px on 1920x1080. Its bezel's right edge sits 47 px from the canvas's right edge,
  in line with the performance overlay's bezel and the G-meter's rim. Its bezel's top sits 10 px
  below the bottom of the performance overlay's bezel. Its box has room for the shadow round the
  bezel, more below than above. Move or resize it like any overlay.
- It draws itself at the size it is shown on the canvas, and OBS keeps it in proportion when the canvas
  changes, as for the G-meter. With Debug on, the OBS log says the size it draws at ("Coach Overlay:
  drawn at 416 x 266 px").
- Leave its scale filtering at **Disable** and leave it uncropped, as for the G-meter.

## Telemetry

The G-meter and the Coach Overlay read LMU's shared memory, the official interface for outside tools,
through the telemetry both plugins share (`src\shared\telemetry\README.md`). One reader serves the whole of
OBS, and runs only while something needs it, for example a G-meter or a Coach Overlay on screen, or race
auto-record switched on.

Each G-meter specifies the data that it reads: the session, the car's samples (the pedals, ABS and
TC) and the G-force. The G-force is computed data: the reader computes it only while a G-meter reads
it, one time for all the G-meters. Each Coach Overlay specifies only the corner data, which is also
computed data: the reader computes it only while a Coach Overlay reads it.

The plugin that runs the telemetry reader logs the reader's footprint every 10 s, with that plugin's
tag ("footprint: telemetry thread (Le Mans Ultimate) ..."). It logs the footprint while the reader is
connected to a game and at least one user of the telemetry has Debug on. The users are
(`src\shared\telemetry\README.md`):
- a G-meter
- a Coach Overlay
- a VR Mirror source that records races, puts the game's sound in step with the view, or records a lap
- a VR Mirror source that is shown with Debug on, because Debug writes a telemetry file
