# SimOptix: VR Mirror (OBS plugin)

This plugin adds two OBS sources that show the stabilized headset view, and race auto-record, which
makes OBS record each LMU race by itself. Each source draws the view itself on OBS's own frame clock.
There is no window to capture, and no mismatch between the game's clock and OBS's. The plugin is
built against OBS 32.2.2 as `simoptix_vr_mirror.dll`.

The two sources show the same view. They differ in where the game's image comes from:
- **SimOptix: Pimax Mirror** stabilizes Pimax's client mirror, a half-size copy of the game's left eye
  that the Pimax runtime makes for other programs (`src\vr_mirror\frame_sources\pimax\`). It needs Pimax
  Play.
- **SimOptix: OpenXR Mirror** stabilizes the game's own left eye or right eye at full size, from the
  API layer in the game (`src\vr_mirror\frame_sources\openxr\`). The source works in games whose OpenXR
  session uses Direct3D 11, and it uses no Pimax software. Each
  frame has the exact head pose it was drawn with. The source needs the layer installed. Unsigned, the
  layer works in LMU only when the game is started without Easy Anti-Cheat, which means offline. Signed
  with a code signing certificate Windows trusts, it loads in LMU started the usual way (the layer's
  README says more).

## Terms

| Term | Meaning |
|---|---|
| client mirror | A feature of the Pimax runtime. It shares a half-size copy of the left eye image the game draws, and a signal for each new frame, with other programs |
| game eye | The eye image a source works from. The Pimax source's is the client mirror's half-size copy of the left eye. The OpenXR source's is the full-size image of the eye that its Headset Eye setting selects |
| output delay | How far the view runs behind the game: about 0.5 s with Look-ahead, none with Instant, and 0 while the source is hidden |
| auto sync | How a VR Mirror source puts the game's sound in step with its view by itself. It times the ticks of LMU's menus against the items that light up under the pointer |
| user sync offset | The Sync Offset you set for an audio source, without the output delay that VR Mirror adds to it |
| display slot | One of the regular moments at which the headset shows a new image, one per refresh (90 per second at 90 Hz). The game draws each frame for one slot, with the head pose the runtime predicted for that slot |
| game behind | The game's GPU has fallen behind and queues up to two frames. Each arrives one or two display slots after the slot it was drawn for |
| slot check | How the Pimax source finds the slot a late frame was really drawn for: it compares small thumbnails of consecutive frames |
| cockpit correction | A refinement of the slot check. It measures how the fixed cockpit moved between two frames, and corrects the pose by what the head poses don't explain |
| look-ahead | The method behind the Look-ahead smoothing. The view runs half a second behind the game, and the smoothing plans a calm path from the head's movement in that time |
| drawn pose | The head pose a game frame was drawn with. The pipeline's second stage finds it, and the frame trace records it |
| tick | One frame of OBS's output. The OBS log counts them as "output ticks" |
| mirror app | `simoptix_vr_mirror.exe`, VR Mirror in a desktop window, for testing (`src\vr_mirror\mirror_app\README.md`) |
| observer | The debugging code in VR Mirror that numbers the stamp and writes the frame trace |
| stamp | The frame number drawn as 15 small squares in the top-left corner of the view, when Debug is on |
| frame trace | The CSV file Debug writes, with one row per drawn frame: its poses and timing |
| full telemetry | Every field that the game publishes for the player's car, in a CSV file that Debug writes, with one row each time the game publishes new data for the car |
| recorded lap | One full lap of the game that a VR Mirror source recorded for its demo. It contains the raw image of the source's eye in each frame, and the head pose that the game drew it with. The demo plays it in place of the game |
| frame ring | The store that keeps a copy of each game frame until OBS shows it. The OBS log uses this name for it |

The G-meter and the Coach Overlay come from a separate plugin, Overlays (`src\overlays\README.md`). When
both plugins are installed, they share two things through memory that each opens on its own:
- the output delay of the VR Mirror source on screen (`src\shared\program_delay.h`)
- the game's telemetry, read once for both and handed out already matched to the moment the view
  shows (`src\shared\telemetry\README.md`)

So the G-meter, the Coach Overlay, race auto-record and the audio all follow the moment the view
shows.

## Install

1. Build SimOptix with `tools\build\build.ps1`. `CONTRIBUTING.md`, "Build", has the steps and what
   the build needs. Then close OBS, and run this from the repo's root:

   ```
   cmake --install build --component simoptix_vr_mirror
   ```

   It copies the plugin to `C:\ProgramData\obs-studio\plugins\simoptix_vr_mirror\bin\64bit`. It also
   copies the plugin's `manifest.json` to `data` beside `bin`. OBS 32 reads the plugin's name and version
   from it. It copies the sources' icons to `data\icons`, and OBS 32.2 and later show them beside the
   sources. If you use the Overlays plugin, install it from the same build.
2. In OBS, add a **SimOptix: Pimax Mirror** or **SimOptix: OpenXR Mirror** source. For the OpenXR one,
   install the API layer too: close the VR games and apps that use OpenXR, and run
   `src\vr_mirror\frame_sources\openxr\install.bat`, which asks for administrator rights. The dev skill's
   `reference\openxr.md` has the steps.

Reading LMU needs its telemetry headers from the game's folder at build time, because their licence
doesn't allow copying them into this repo. The build finds the game in any Steam library. A build
without the headers says so and reads no game, and race auto-record then records nothing.

A source runs only while it is shown. Hidden (eye icon), it has no threads. The Pimax source then has
no Pimax session, and the OpenXR source doesn't read the layer, so the layer copies no frames.

The Pimax source takes about 0.4 s to connect and up to about 0.3 s to disconnect. The OpenXR source's
times were not measured. In both sources, connecting and disconnecting happen on a thread of their
own, so OBS's output never stops for them. The OBS log says "Pimax session ready after ... ms" (or
"OpenXR layer ready after ... ms") and "stopping (source hidden): graphics thread done in ... ms".

Crash dumps of either plugin go to `%LOCALAPPDATA%\simoptix`, at most two per OBS session. The newest
10 crash dumps are kept. When OBS starts, the plugins delete the oldest beyond 8, so that session's two
still fit. The OBS log says how many they deleted. A dump made in the same second as an earlier dump has
a number after the time, starting at 2, so it never replaces the earlier dump. The OBS log marks this
plugin's lines `[simoptix_vr_mirror]`.

The plugin writes its version to the OBS log when OBS loads it
(`[simoptix_vr_mirror] loaded, version 0.1.0`). Windows shows the same version in the DLL's
Properties, under Details. A build of a release shows
its number (`0.1.0`). Any other build adds the commits since that release and the commit
(`0.1.0+12.gabc1234`).

## What the sources show

**SimOptix: Pimax Mirror** shows the Pimax game eye, a half-size copy of the left eye the game
renders. It grows with Render Quality ("Recording at the source's native resolution", below). It
arrives with every game frame and costs almost nothing (`src\vr_mirror\frame_sources\pimax\README.md`).
The source keeps the image at its own size. Each frame's pose is Pimax's prediction for the slot the
frame arrived for, and the slot check finds the slot a late frame was really drawn for ("When the game
falls behind", below).

**SimOptix: OpenXR Mirror** shows the left eye or the right eye that the game itself draws, at full
size. Its Headset Eye setting (below) selects the eye. The layer copies the eye's image on the game's
graphics card after each frame goes to the headset (`src\vr_mirror\frame_sources\openxr\README.md`). The
source keeps the image at the size the canvas shows it (below). Each frame says the moment it was drawn
for and the pose it was drawn with, so its pose is exact and needs no slot check.

## Settings

The two sources have the same five settings. SimOptix: OpenXR Mirror also has the Headset Eye
setting, which is first in its properties. This table lists the six settings:

| Setting | What it does |
|---|---|
| **Headset Eye** | OpenXR Mirror only. The eye that the source shows: Left (the default) or Right |
| **Stabilization Method** | A list that sets how the camera follows the head: Off, Instant or Look-ahead (below). The list says each one's delay and how much video memory it takes ("no delay, low VRAM usage", "0.5s delay, higher VRAM usage"). Instant is the default |
| **Stabilization Strength** | A slider from 0 to 10, 3 by default: how strongly Instant and Look-ahead smooth. At 5 each method has its own tuning. Hidden while Stabilization Method is Off. Higher is calmer, and the view follows the head less closely. Lower follows the head more closely. At 0 nothing is smoothed, and the horizon is still kept level ("Stabilization Strength", below) |
| **Zoom** | A slider from 1 to 3, 1.3 by default. The source shows the middle 1/zoom of the eye image, and the image around it is the room the stabilization uses (below). The same zoom shows the same view in both sources |
| **Record races automatically** | OBS records each race by itself, from the start lights to 5 s after the car stops past the finish ("Recording races automatically", below). Off by default |
| **Debug** | Stamps frame numbers on the view and writes a frame trace, for checking a recording frame by frame ("Debug: stamp and frame trace", below). Also writes the game's full telemetry ("Debug: the full telemetry", below) |

When the Headset Eye setting changes, the source stops the game's frames and starts them again with
the new eye. When two sources show different eyes, the layer copies the image of each eye in each
frame.

Below them, under a line, four buttons run the demo ("The demo", below): **Play recorded lap**, **Record
a lap** (**Record a new lap** once one is recorded), **Open recording location** and **Delete recorded
lap**. Until a lap is recorded, only **Record a lap** shows. It is greyed out until the source has found
the headset, from its VR software or the game's frames. The buttons aren't saved, so both are off when OBS starts.

The source is always the size of the OBS canvas (Settings → Video → Base resolution), so it fills the
canvas at 1:1. When the canvas changes, the source follows at once.

Everything else is fixed in the code (the constants in `source_settings.h`, and the core's own):
- The horizon is kept level.
- The filtering is sharp (bicubic).
- Each frame is warped from the pose the game drew it with.
- The Pimax source runs the slot check while the game is behind ("When the game falls behind", below).
- The OpenXR source takes the slot and the pose each frame reports.
- Instant's filter has a 0.5 Hz cutoff, beta 2 and a 0.5° deadzone, at Stabilization Strength 5.

### Stabilization Method

- **Look-ahead:** the view runs about half a second behind the game. The source uses
  that half second to see where the head goes next, so it follows each look closely. It removes tremor
  and the headset's tracking noise completely, without the floaty lag of a filter that can't see ahead.
  For recording.
- **Instant** (the default): no delay. A filter that has to trail the head to stay smooth. For live streaming,
  where every bit of delay counts.
- **Off:** no stabilization. The view is the headset's view as it is, with no delay. Switching
  the stabilization on or off starts the smoothing afresh.

On 4.3 h of real head poses, Look-ahead's view trails the head by 0.95° at most 99% of the time
(Instant: 4.6°), and what tremor and tracking noise leave is under a tenth of a pixel. This was not
checked in a recording.

### Stabilization Strength

**Stabilization Strength** sets how strongly the smoothing works, from 0 to 10, 3 by default. At 5,
each smoothing has the tuning described here.
- **At 0 nothing is smoothed.** The view looks where the game's image looks, and the horizon is still
  kept level. The method keeps its delay, so Look-ahead still runs half a second behind the game.
- **From 1 to 10,** each level stands for a factor on the tuning: 0.25 at 1, 1 at 5 and 2 at 10. Each
  step below 5 multiplies the factor by about 1.41, and each step above 5 by about 1.15.
  - **Look-ahead** multiplies the time constants of its path by the factor. It still sees half a second
    ahead at every level.
  - **Instant** divides its filter's cutoff, and how fast the cutoff rises with the head's speed, by the
    factor.

The view trails the head more as the level rises. On the e2e suite's racing motion at Zoom 1.25, with
Look-ahead, it trails by 0.27° at most 99% of the time at 1, 1.68° at 5 and 4.4° at 10. A factor above
2 runs Look-ahead into the image's edges: at 3 it stopped the view at an edge on 2.8% of the frames of
the same motion, and the view shook. So 10 is a factor of 2. Instant changes less, because its catch-up
near the edges sets most of its lag. This was measured on recorded and made-up head motion, not checked
in a recording.

**The delay costs video memory,** because the source keeps a copy of every game frame within it. With
the Pimax source that is about 1.1 GB at Render Quality 1.0, and about 1.7 GB at 1.25.

About 2 s after the first game frame, the OBS log says the delay the source settled on: "output delay
... ms (look-ahead 530 ms)", then "copy delay fixed: ... ms, ... ms copy ready p95".

**What follows the output delay by itself:**
- The **G-Meter Overlay** and the **Coach Overlay** show what the car was doing at the moment of the
  game that the view shows. They work that moment out from the delay, not by looking at the image.
- **Record races automatically** starts and stops by that same moment. So the recording starts at the
  start lights and ends after the finish, as the recorded video shows them.
- **The sound.** While the source is shown, the plugin adds the delay to the Sync Offset you set for
  each audio source (Edit → Advanced Audio Properties), and takes it off again when the source is
  hidden.
  - Keep the Sync Offset you set for each audio source. The game's sound is the exception: once auto
    sync has found it (below), its Sync Offset is the delay plus what auto sync measured, and the value
    you set isn't added. Your value comes back when the source is hidden.
  - The OBS log says how far the sources were shifted ("audio sync: 2 audio sources now ... ms on top
    of their user sync offsets").
  - Each audio source remembers the shift it got, saved with the scene. So the Sync Offset you set
    comes back exactly, also after OBS was closed with the source shown.
  - Changing a Sync Offset while it is shifted changes the value you set by as much.

### Auto sync

The output delay, about half a second with Look-ahead, applies to every audio source as soon as the
source knows it. The game's sound reaches OBS late by an amount of its own, which auto sync measures in
LMU's menus and adds on top. That is one way of measuring it, and others can sit beside it
(`auto_sync\sync_measure.h`).

The G-meter, the Coach Overlay and race auto-record follow the output delay alone. The game draws
each frame a little after the physics step it shows, so they run slightly ahead of the view.

**How it measures:**
- **Most of LMU's menu items** light up and tick when the pointer comes onto them.
- **While you aren't driving,** the source looks in each audio source's sound for ticks: sounds whose
  high frequencies rise by 25 dB or more within a few milliseconds. It skips microphones (Mic/Aux),
  because they record the room, not the game. For each tick, it looks in the frames
  from 0.4 s before to 0.1 s after it for the frame in which a small part of the menu lit up while the
  rest held still. The menu stays put in the headset's tracking space, so turning the head doesn't count.
  The time from that frame to the tick is the audio source's lag.
- **The game's sound** is the audio source whose ticks come at the same lag, within 30 ms, three times.
  Clicks, music and voices make sharp sounds too, and the image often changes before them, but not at the
  same lag each time. Until three agree, the game's sound keeps the value from before. Then that source
  is moved back by its lag, on top of the output delay.
- **It needs** LMU's menus in view, the pointer moved over a few items, and the game's sound in an audio
  source of the scene.

**When it measures, and when it stops:**
- **It starts once the game's frames run,** about 3 s after the first (the source reads their rate
  over 3 s), in each OBS session.
- **After 5 ticks that agree,** the value is settled, and auto sync stops measuring. It is kept in
  `auto_sync.json` in VR Mirror's OBS config folder, one entry per source type (Pimax or OpenXR), and the
  next OBS session starts with it. After 60 ticks without 5 that agree, it stops with what it has.
- **It measures again when what the value depends on changes:** the game's frame rate (held for 6 s) or
  the size of its image, its frames starting again after 2 s or more without one (a restart of the game
  or of its VR session), OBS's audio sources or their settings, or Windows' default output device. A
  change while it measures starts the measuring over. The value from before applies until a new one
  settles.
- **What it costs:** while it measures, a small grey copy of each frame on the copy thread, and the last
  2 s of each audio source's sound. It works on a thread of its own, at below-normal priority, every
  250 ms. Once settled, it only reads the setup every 2 s.

The OBS log says when it starts and what it found:

```
auto sync: measuring, with 2 audio sources
auto sync: a tick in 'Application Audio Capture (BETA)' at 0.61 s (46 dB), ... ms after its highlight: a step of 30.4 against the median 0.2 of 46 frames; the next 1.0, ... ms before the tick
auto sync: a tick in 'Application Audio Capture (BETA)' at 0.22 s (67 dB), with no highlight before it: the frames held only from 204 ms before the tick to 1574 ms after the tick
auto sync now, after 3 ticks: 'Application Audio Capture (BETA)' has them ... ms after (3 agree), so it moves ... ms
audio sync: 'Application Audio Capture (BETA)' has the game's sound: sync offset ... ms, the delay plus auto sync's correction of ... ms, without its user sync offset
auto sync done, after 7 ticks: 'Application Audio Capture (BETA)' has them ... ms after (5 agree), so it moves ... ms
...
auto sync: measuring again (the game's frame rate, 90 to 72 changed), with 2 audio sources
```

A tick line comes for each tick heard: when, in seconds since the measuring started, and how far its high
frequencies rose. Then its lag after the frame that lit up most, that frame's step in grey levels against
the median step around it, and the frame with the next biggest step. Or, "with no highlight before it",
and why:
- The frames around the tick aren't all held: the grey copies had only just started, or the frames
  stopped.
- Fewer than 3 frames were there.
- The biggest step is under 4 grey levels.
- The biggest step is under 6 times the median step.

A "now" line comes each time the value moves by a millisecond or more, and the "done" line once it is
settled. A "measuring again" line says what changed.

### Zoom

More zoom means a calmer camera on big head movements. Less zoom means more detail and a wider view.

The view looks at the middle of the eye image, halfway between its edges, so it has the same room on
each side. Where the eye image reaches further outward than inward, the view looks a little outward of
straight ahead.

- With Look-ahead, a lower zoom costs less calm. The source sees each edge coming in the time
  it runs behind, and eases the view towards the head ahead of time instead of stopping it at the
  edge.
- With Instant, the view catches up faster near the edge, and stops at it as a last resort.
- A lower zoom leaves less room, so the view reaches the edge more often. How low it can go and
  stay calm depends on the headset's field of view and on the head's motion.
- The source draws on OBS's clock, so each OBS frame shows a game frame drawn for a slightly later
  moment, or the previous one again. The smoothing keeps the view inside that frame's image and plans
  ahead for it.

## The demo

The demo plays a recorded lap of the game in place of the game, through the same stabilization. Changing
a setting while it plays shows what each setting does, without the game or the headset. The
**Play recorded lap**, **Record a lap** and **Delete recorded lap** buttons in the source's properties run
it.

When the source has no image to show and its properties window is open, it shows an empty state: a
dark screen titled "Waiting for the game". That is when the game sends no frames (none yet, or none for
2 s), and the demo isn't playing. With the properties window closed, it draws nothing then.
OBS draws a source alike in every window, so while the properties window is open the empty state is
also in the recording or stream, if one runs.
Under the title, the empty state shows the next step: start a game in VR, or press **Play recorded
lap**. With no lap recorded, it suggests **Record a lap** instead. While a lap is asked for, it shows
"Start LMU in VR", because recording a lap needs LMU's telemetry. Under a divider it shows one thing:
- **An error:** the headset can't be read, or the last lap wasn't recorded. A heading in amber, and the
  numbered steps that fix it.
- **The recording's steps:** while a lap is asked for, how to drive it, with a note on what starts it
  over.
- **The setup**, otherwise:
  - **Source:** the headset's refresh rate and the size of the source's eye image, and whether that
    is the game's full resolution or half (Pimax's client mirror), as the game shows them. Until the game
    has run with the source, they are what the runtime reports when the source starts, without the game.
    Pimax reports the refresh rate, the eye, and the size it renders the eye at with Pimax Play's Render
    Quality, and the client mirror is half that size. OpenXR reports the refresh rate and the eye only to
    an app in VR. So each time the properties window opens with no game in VR, the OpenXR source is one
    for about a second: the headset shows "Collecting headset info" on black, and the source reads what
    a game would get. It stops trying after 5 s. Meanwhile every row shows a softly
    pulsing bar where its value will be, Canvas too, and the values come in together. When the headset
    can't be read (it is off, or its VR software isn't running), the error takes the setup's place, with
    the steps for the source: Pimax Mirror asks for Pimax Play to be started. OpenXR Mirror asks for the
    headset's VR software to be started and the headset to be worn, because some VR software runs the
    headset test only while the headset is worn. Opening the properties window again tries again.
  - **Canvas:** OBS's canvas and frame rate.
  - **VRAM usage:** the expected VRAM usage at the current settings. Before the game has run, it is the
    most the store can take ("Up to"): the time a copy takes is measured with the game, and until then
    it is taken as the longest the source allows, 45 ms. A faster copy holds a few frames fewer.
  - **Native recording:** whether the recording is at native resolution at the zoom and canvas set now
    ("Recording at the source's native resolution", below), then the zoom or the canvas that keeps it
    there: "Yes. Native up to zoom 1.45, canvas up to 4224 × 2376", "No. Lower zoom to 1.31 or canvas
    to 2560 × 1440", a Yes in green and a No in amber. It follows Zoom as you change it.

Once the game runs, what it measures replaces what the runtime reported. Each opening of the properties
window with no game frames coming reads the headset again, so a resolution or refresh rate changed in the
headset's VR software shows at once. The game's measurements stay while the headset reads the same image
size and refresh rate, until OBS closes. Nothing is saved with the scene.

**Record a lap** records the lap the demo plays:
1. With the game running and the source shown, press **Record a lap** in the source's properties, and
   keep them open.
2. In an LMU practice session, leave the pits and drive. The recording starts when the car crosses the
   start/finish line, and stops when it crosses it again. So it holds one full lap, which ends where it
   starts.
3. With Debug on, the OBS log says how the recording of the lap stands, in lines that start
   "recorded lap:": waiting for the start/finish line, recording, saved, or why it wasn't recorded.
   Why a lap wasn't recorded is written with Debug off too.

The lap is thrown away if, before the start/finish line, the car goes into the pits, the player leaves
the car, the game pauses or a new session starts. The recording then waits for the next crossing. **Cancel lap
recording** cancels it, and so does closing the source's properties, unless the lap is already being
saved.

With a lap recorded, the button reads **Record a new lap**, and asks before it starts: once the new lap is
saved, it replaces the recorded one. Until then the recorded lap stays, so a lap thrown away or cancelled
loses nothing. **Open recording location** opens its folder in File Explorer, with the lap selected. **Delete recorded
lap** deletes it, after asking. It is greyed out while the lap plays or
a lap records.

What a recorded lap holds:
- the raw game eye of each game frame the source copied, encoded as HEVC video
  on the graphics card by Windows' own encoder. The Pimax source, and Instant, copy every frame. The
  OpenXR source with Look-ahead copies only the frames OBS will show ("Video memory", below), so with OBS
  slower than the headset the lap misses the frames OBS skips. The video has the dimensions of the
  images that the source stores. While a lap is asked for, the OpenXR source stores its images at the
  dimensions of the game's eye image. The canvas has no effect on these dimensions. If the video memory
  for the stored images is not sufficient, the source stores each image smaller ("Recording at the
  source's native resolution", below).
- each frame's moment in the lap, and the head pose the game drew it with. From the OpenXR source that
  pose is exact. From the Pimax source it is the pose Pimax predicted for the display slot the frame
  arrived for, which is right while the game keeps up.

Before the first crossing, the recording only waits. The source keeps its last 24 frames, and once the
crossing is known the recording takes the lap's frames from there, so the out-lap costs the game next to
nothing.

The video uses approximately 0.1 bit for each pixel of each frame, but not more than 150 Mbit/s. At
90 fps, an eye image with more than approximately 16.7 million pixels gets the limit of 150 Mbit/s. Each
pixel of such an image gets less than 0.1 bit. At 150 Mbit/s, a lap of two minutes uses approximately
2.2 GB. The lap is kept in `%LOCALAPPDATA%\simoptix\recorded_laps`. Only one
is kept: the one before is deleted when a new one is saved.

**Play recorded lap** plays the lap in a loop, in place of the game:
- The source stops reading the game and plays the lap's frames at their own moments, at the headset's
  refresh rate the lap was recorded at. **Stop playing** goes back to the game.
- The frames go through the same pipeline as the game's, with the source's settings. The view and
  the output delay behave as with the game, and OBS's audio is shifted by the same delay. The
  G-meter, the Coach Overlay and race auto-record keep reading the game itself.
- The lap ends on the start/finish line it started from, so it plays on into its start, with the smoothing carrying
  on across the join.
- The output delay is right from the first frame: the lap's copies take about 2 ms, so the source starts
  at the shortest copy delay, 4 ms, and the warm-up keeps it. The game's source starts at the copy delay
  measured the last time the game ran since OBS started (40 ms before that), so the view doesn't jump a
  few frames when the warm-up fixes it.
- Windows decodes the video on the graphics card. That needs Windows' HEVC Video Extension. Without it,
  the OBS log says the video can't be decoded, and the source goes back to the game.
- **Play recorded lap** shows once a lap is recorded. Playing it cancels a lap being recorded,
  and **Record a new lap** is greyed out while it plays.

## Recording races automatically

Tick **Record races automatically** in a VR Mirror source's properties, and OBS records each LMU race
by itself. It is off by default.

- **Races only:** LMU's race sessions, not practice, qualifying or warm-up.
- **The recording starts when the start lights come on** (LMU's "start-light countdown" phase).
  - On a rolling start, that is the end of the formation lap, when "hold speed" shows. The formation
    lap itself isn't recorded.
  - If LMU goes straight from the formation lap to green without the plugin seeing the countdown, the
    recording starts at green.
  - Joining a race that is already under way starts no recording.
- **It stops 5 s after the car stops past the finish line,** once LMU marks the player's race
  finished, retired or disqualified. Driving on after the flag (a cool-down lap) keeps it recording
  until the car stands still for 5 s. A pit stop during the race doesn't stop it.
- **It also stops:**
  - 5 s after the player leaves the race (back to the monitor, no car, LMU closed)
  - 35 s after LMU stops sending updates (its menus send none)
  - straight away when a new session starts: the next session, or the race restarted. A restarted
    race is recorded again from its lights.
- **Recordings started by hand are left alone.** If OBS is already recording when the lights come on,
  the plugin starts and stops nothing in that race. If you stop the plugin's recording by hand, it
  starts again only at the next race.
- **It follows the output delay.** The view runs behind the game, so every timing above is counted on
  the moment of the game that the view shows, worked out from the delay this source publishes. With
  Look-ahead the recording starts about half a second after the game's start lights, so the recorded video begins
  at the lights. Auto-record checks four times a second, and OBS takes a moment to start recording, so
  the first 0.1–0.35 s of the lights are not in the recording. With the source hidden, the delay is 0.
- **It works whenever a VR Mirror source of either kind is in the scene collection,** shown or not.
  With several, it is on while any of them has it ticked.

Race auto-record reads LMU's shared memory, the official interface for outside tools, through the
telemetry both plugins share (`src\shared\telemetry\README.md`). One reader serves the whole of OBS, and
runs only while something needs it, for example a G-meter on screen or race auto-record switched on.

The OBS log shows each step, in lines that start "LMU race auto-record:":
- on and off
- every change of LMU's session and phase, for example "session race, phase start-light countdown"
- "starting the recording", "recording the race" and "stopping the recording", with the reason

The decision is in `race_auto_record\race_recorder.cpp`, which is logic only and makes no OBS calls.
`race_auto_record\auto_record.cpp` checks it four times a second of the view's time on OBS's graphics
thread, never waiting for the telemetry reader. It starts and stops the recording through OBS's
frontend on the UI thread.

## Recording at the source's native resolution

Record at the source's **native** resolution, one recorded pixel per source pixel, and upscale once,
at the end. Every scaling step in between softens the image. Set OBS's frame rate to the headset's
refresh rate, which you choose in the headset's software, such as Pimax Play. While the game keeps up,
it draws one frame per refresh, so the source shows every game frame exactly once and motion is even.

The canvas that is native depends on the headset, its resolution setting (Pimax Play's Render Quality,
for one) and the zoom. The root `README.md` ("Recording in OBS") suggests a canvas for each measured
headset and setting, and the highest zoom at which it stays native. Above that zoom, the image is enlarged, and the video gets softer.

**The OpenXR source** keeps each frame's image at the game's own size when the canvas shows it at 83%
of that size or more. Otherwise it keeps the image at the size the canvas shows it 1:1. Each
resampling softens the finest detail, so near the game's size the view resamples the image once,
straight from the game's.
- All stored images together may take at most 4.7 GB of video memory. With a 90 Hz headset,
  Look-ahead stores 52 to 55 images, and more at a higher refresh rate (81 to 86 at 144 Hz). When that
  many don't fit at the game's own size, each is stored smaller, to fit.
- The OBS log says the size each image is stored at ("frame ring: ...").

**For more detail from the Pimax game eye, raise Render Quality in Pimax Play.** The game eye is always
half the size of the eye image Pimax asks the game to draw, with no cap. The price is the game's: it
draws 1.56× the pixels at 1.25. Restart the game after changing Render Quality if it picks its render
size at start. The Pimax runtime has no size, crop or field-of-view option for its
mirrors, so Render Quality is the only way to a larger game eye.

## Diagnostics

### The OBS log

VR Mirror's lines in the OBS log (Help → Log Files) are debugging output, like the frame trace. A
source writes them only while it has **Debug** on. Race auto-record writes its lines while a source
that has it ticked has Debug on, and the audio's delay is logged while any source has Debug on. With
Debug off, VR Mirror writes its version when OBS loads it, and a line only when something fails, such
as "could not write the frame trace". The telemetry reader's lines are also written only with Debug
on (`src\shared\telemetry\README.md`), and so is the OpenXR layer's log
(`src\vr_mirror\frame_sources\openxr\README.md`).

With Debug on, the OBS log says what each source runs with. Each line shows where the source takes the
game's frames from, `Pimax session` or `OpenXR layer`:
- its settings as `key=value`, when Debug is turned on and whenever one of them changes:
  `settings (OpenXR layer): smoothing=2 zoom=1.32 drawn_pose=1`
- the game's eye when the frame trace starts, at the game's first frame: its field of view in degrees
  from straight ahead, and how far it is turned against the head:
  `eye (OpenXR layer): left <a> right <b> up <c> down <d> deg, turned <e> deg against the head`

Every 10 s while a source is shown with Debug on, even while no game runs, VR Mirror writes these stats
into the source's frame trace as `#stats,` lines ("Debug: stamp and frame trace", below). They go to
the trace and not to the OBS log:
- how many output ticks showed a new game frame, a repeat, or held the last image
- how many game frames weren't copied because no tick would show them (the OpenXR source with
  Look-ahead, below)
- the game's frame rate over the same 10 s. When OBS's frame rate is the headset's refresh rate, the
  repeats match the frames the game never rendered.
- the footprint ("footprint: ..."):
  - how much CPU the source's own threads use, as a percentage of one core, and how often each wakes
    up. They are the poll thread, which watches the frame signal and samples head poses, and the copy
    thread.
  - how long OBS's graphics thread spends each tick choosing the frame and computing the warp (99th
    percentile and longest)
  - The plugin that runs the telemetry reader logs the reader's footprint to the OBS log every 10 s,
    with that plugin's tag ("footprint: telemetry thread (Le Mans Ultimate) ..."). It logs the
    footprint while the reader is connected to a game and at least one user of the telemetry has Debug
    on. The users are (`src\shared\telemetry\README.md`):
    - a G-meter
    - a Coach Overlay
    - a VR Mirror source that records races, measures auto sync or records a lap
    - a VR Mirror source that is shown with Debug on, because Debug writes the full telemetry
- for the OpenXR source, the frames read and the frames that were gone before they were copied
  ("OpenXR frames: ..."). While the source has Debug on, the layer logs its own numbers for the same
  frames, including the copy's time on the graphics card (`src\vr_mirror\frame_sources\openxr\README.md`).
- for the Pimax source, every call into the Pimax runtime ("Pimax calls: ..."), by kind, per second,
  with its average and longest time. Each is a call into Pimax's compositor (`pi_server`), so this is
  the load the source puts on it.
  - `clock`, `pose` and `slot` are the poll thread's samples.
  - `prediction` is the pose asked for each new display slot.
  - `status` is the check whether Pimax wants the session closed.
  - `config` is the mirror's handles, which the copy thread asks for every 2 s.
  - `now` is the clock asked before the source has synced it (the first moment after starting). It
    should stay near 0.

  Only the source's own threads call Pimax, under a lock of their own. OBS's graphics thread reads
  the frames and head poses under another lock, held only to copy them. So a slow Pimax call can't
  hold up OBS's output.

CPU is counted in cycles (`QueryThreadCycleTime` against the processor's timestamp counter), because
`GetThreadTimes` can't see a thread that runs a few microseconds at a time.

### The file beside each recording

When OBS starts a recording while a VR Mirror source has **Debug** on, VR Mirror writes a text file
beside it, with the recording's name and `.simoptix.txt` in place of its extension. Without Debug on,
no file is written. The file says what each source with Debug on ran with while OBS recorded, in the
same words as the OBS log:
- the plugin's version, on its first line
- for each source with Debug on, its settings, the game's eye and its frame trace

Each line starts with its time in the video. The lines at `0:00.000` hold what the sources ran with
when the recording started. VR Mirror adds a line when one of these changes while OBS records, such as
a setting, or the eye and the trace at the game's first frame.

```
0:00.000 OpenXR layer: settings: smoothing=2 zoom=1.32 drawn_pose=1
0:00.000 OpenXR layer: frame trace: %LOCALAPPDATA%\simoptix\traces\trace_<time>_ticks.csv
1:23.456 OpenXR layer: settings: smoothing=2 zoom=1.5 drawn_pose=1
```

The file stays when the recording's logs and traces are long gone, so a recording can be analysed
with what it ran with.

### Video memory

The source copies each game frame into a ring of textures as soon as it arrives, because the game
overwrites its image about a frame later. It shows the copy a fixed delay later (the OBS log: "output
delay ... ms", about 4–5 ms measured). The frame picker (`src\vr_mirror\core\pipeline\3_frame_picker\`,
`FixedDelayPicker`) decides which copy each tick shows, the delay, and the copies needed.
- Until it has measured that delay, the ring keeps the frames of 45 ms plus 3: 8 copies with a 90 Hz
  headset, 10 at 144 Hz. It then keeps only the frames inside the delay plus 3, and at least 4. When
  OBS records slower than the headset, it keeps a few frames more, so a frame it hasn't shown yet
  isn't overwritten before OBS's next tick.
- **The OpenXR source with Look-ahead copies only the frames OBS will show.** When a frame arrives,
  the source works out whether a tick will show it even if the next frame comes on time. Such a
  frame is copied at once. The others wait for the next frame, which settles whether a tick shows
  them, and are copied or not. The layer keeps each image until the third frame after it, so a
  waiting frame is still there. When OBS records slower than the headset, the ring then holds only
  the frames shown: at most one per OBS tick. At 90 Hz with OBS at 60 fps that is about 37 copies
  instead of 54, and about a third of the frames are never copied. With Instant every frame is
  copied as it arrives: its frames are due too soon after they arrive to be sure.
  The Pimax source copies every frame as it arrives, because its image is gone by the next frame.
  When OBS's frame rate changes while the source runs, it measures its output delay again ("OBS at
  ... fps" in the log), so the ring follows the new rate.
- From the OpenXR source each copy is the game's own size, or the size the canvas shows it (above).
  From the Pimax source each copy is the size of the game eye. A copy takes 4 bytes per pixel, so 4
  copies take half the memory of 8.
- The log says "frame ring: ... 8 slots, ... MB" when the first frame arrives, and "frame ring: 4
  slots, ... MB" about 2 s later.
- If a copy is ever too late for its frame, the 10 s stats count it as "held the last image (copy
  late)". That number should stay 0.

### While no game runs

The source idles.
- The OpenXR source looks for the layer's memory once a second. Otherwise it sleeps until the layer
  says a frame is copied. After 2 s without a game frame (none yet, or the game quit), it goes idle.
  The OBS log says so once each way: "OpenXR: no game frames for 2 s: idle" and "OpenXR: game frames".
- After 2 s without a game frame (none yet, or the game quit), the Pimax source stops asking Pimax for
  head poses, the time and the display slots, and only waits for the game's frame signal. It is back at
  full rate on the game's first frame, and catches that frame (e2e scenario `game_starts_late`). The
  OBS log says so once each way: "no game frames for 2 s: idle ..." and "game frames again after ... s
  idle: back to full rate".
- With Debug on, the frame trace starts at the game's first frame ("Debug: stamp and frame trace",
  below).
- The Pimax session itself stays open. The source checks Pimax's status 4 times a second, and that
  status shows when the game has taken over. While idle, the source's cost to `pi_server` is within
  `pi_server`'s own variation.

### When the game falls behind

When the game falls behind (dust clouds, heavy traffic), it can queue up to two frames. Each arrives
one or two display slots after the one it was drawn for.

- **The OpenXR source's frames say which slot that was,** so the source takes that slot's pose.
- **The Pimax source can't know, so it runs the slot check.** It judges each frame's image to find the
  slot the frame was really drawn for, and warps the frame from that slot's head pose. It does this
  only while the frame timing looks disturbed. Otherwise nothing changes.

Every 10 s the log then says how many frames were judged, and how many had been drawn for an earlier
slot ("game behind: X frames rendered for an earlier slot ..., Y frames judged by image"). Every
stage of the pipeline reports its own numbers this way, so a new method's numbers show up without
changes here.

With Look-ahead a frame is shown about half a second after it arrives, so its slot is decided with
the frames after it too. With Instant each frame is decided from the frames before it only.

The method is fixed in the code (`kDrawnPose`, the setting `drawn_pose` of
`src\vr_mirror\core\common\settings.h`). With the stabilization on, it is the slot check plus the cockpit
correction (2). With it off, it is off (0). The mirror app reads the setting from its ini file,
where 1, the slot check alone, is the default.

- **1, slot check:** as above.
- **2, slot check and cockpit correction:** the slot check, and while the game's frames arrive
  irregularly (dropped frames, bunching, slot jumps), each frame's pose is also corrected by how far
  its fixed cockpit (roof, pillars, dashboard) moved against the frame before, beyond what the head
  poses explain.
  - From frame to frame the image decides, and in the long run the head poses do. The correction is
    pulled back towards them over 0.3 s, so it can't drift.
  - It fades in and out over 0.3 s, and goes after half a second of the game keeping up with the
    headset. While the game keeps up, it does nothing extra.
  - Where the cockpit is too plain to measure, the frame keeps the slot check's pose
    (`src\vr_mirror\core\pipeline\2_drawn_pose\README.md`, "The cockpit correction").
  - Every 10 s the log says how many frames it corrected, how many it measured from the image, how
    many couldn't be measured, and the largest correction ("cockpit correction: ..."). It also shows
    the copy thread's time on frames with patches ("looking at images with patches: ... frames, ...
    us avg, ... us max").
- **0, off:** every frame is warped from the slot its arrival time puts it in, and no images are judged.

### Debug: stamp and frame trace

For checking a recording frame by frame, the **Debug** setting does two things:
- It draws the stamp, the frame number as 15 small squares in the top-left corner of the view.
- While the source is shown, from the game's first frame, it writes two files to
  `%LOCALAPPDATA%\simoptix\traces`:
  - `trace_<time>_ticks.csv`, the frame trace, with one row per drawn frame:
    - the stamped number, the game frame shown, and the display slot it arrived for (`slot`)
    - the head poses the warp used
    - `img`, the pose the frame was drawn with as the drawn pose stage found it, and
      `drawn_pose`, how it was found: `slot_check`, `arrival_slot` or `cockpit`
    - timing and counters
    - the game frame the view followed, which differs from the frame shown on a repeated frame
    - how often and how far the smoothing had to stop the view at the edge of the image, as a last
      resort
    - the output's shape
    - the slot check's own notes on each frame, for example how many slots back it judged the frame,
      and how far the cockpit correction turned it
    - every 10 s, the stats ("The OBS log", above) and the stages' own lines, as `#stats,` rows. Each
      sits among the rows of the tick in which it was written
    - after the column header, the settings and the game's eye as the OBS log has them, as
      `#settings,` and `#eye,` rows, and a `#settings,` row again where a setting changes

    The pipeline's observer writes it, and `src\vr_mirror\core\pipeline\observer\README.md` has the
    columns. `src\vr_mirror\recording_analysis` finds the slot a frame was drawn for by comparing `img`
    with the predictions.
  - `trace_<time>_pimax.csv`, from the Pimax source only: head poses at 1 kHz, the pose Pimax predicted
    for each display slot, and every game frame's arrival.
  - `trace_<time>_openxr.csv`, from the OpenXR source only: every frame the OpenXR layer published,
    with which of the game's swapchain images it showed and on which of the game's threads it was
    handed over, and when its copy arrived (`src\vr_mirror\frame_sources\openxr\README.md`, "The reader").

Turn Debug on and record, and the recording can be matched to the poses frame by frame. Leave it off
otherwise. The trace takes about 300 MB per hour with the Pimax source. With the OpenXR source it takes
about 100 MB per hour, and its own file adds about 30 MB (estimated from its rows' size, not
measured). It is written to disk on its own thread, so a slow disk never holds up OBS or the frame
signal. If the disk falls a minute behind, rows are dropped, and the OBS log says how many.

The newest 10 traces are kept. When a trace starts, VR Mirror deletes the oldest beyond 10, each with
all its files. The OBS log says how many it deleted, in the "frame trace:" line. A trace that starts in
the same second as an earlier trace has a number after the time, starting at 2
(`trace_<time>-2_ticks.csv`), so it never replaces the earlier trace.

### Debug: the full telemetry

While a source is shown with **Debug** on and you drive in LMU, the full telemetry is written to
`%LOCALAPPDATA%\simoptix\traces\full_telemetry_<time>_lmu.csv`. Each row is one update of LMU. It
has all the fields that LMU publishes for the player's car: its telemetry, its four wheels and its
scoring. The first column, `t`, is the time when the update was read.

- A new file starts when the plugin has connected to LMU and LMU sends the car's telemetry. If no source is
  shown with Debug on at that time, the file starts when the first one is shown. No file starts while LMU
  shows its menus.
- One file serves all the sources, in both plugins. The plugin that reads the telemetry writes it, and the
  OBS log shows its path ("full telemetry: ...").
- The file contains the driver's name and Steam ID, from LMU. It stays on the PC.
- The newest 10 files are kept. At 100 updates a second, a file takes 0.3 to 0.9 GB per hour
  (estimated, not measured with LMU).
- A file that starts in the same second as an earlier file has a number after the time, starting at 2
  (`full_telemetry_<time>-2_lmu.csv`), so it never replaces the earlier file.

`src\shared\telemetry\README.md`, "The full telemetry", lists the columns and describes how the reader
writes the file.
