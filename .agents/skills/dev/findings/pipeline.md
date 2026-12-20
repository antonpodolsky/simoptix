# Findings: the frame pipeline's stages

Terms: `reference\terms.md`. What each stage does: `src\vr_mirror\core\pipeline\README.md` and the stage's
own README. The e2e side of most findings here is in `findings\e2e.md`.

"Lower is better" holds for every measure in this file unless a row says otherwise.

## Stage 1: arrival timing

### Timing noise

- Raw arrivals wobble by about 0.7 ms rms.
- Presenting a fixed delay after the de-jittered arrival spaces the mirror app's presents to about
  0.13 ms rms in e2e, against about 1 ms when presenting right away
  (`src\vr_mirror\core\pipeline\1_arrival_timing\README.md`, and `src\vr_mirror\mirror_app\README.md`, "Paced
  presents").
- The noise removed is logged every 12 s ("arrival timing noise removed"). Pimax Play running pushed
  it from 0.52 to 1.46 ms rms in one e2e run (`reference\e2e_results.md`, "Results on the current
  build").

### Fixed: a single late frame takes the free slot before

Rounding to the nearest slot put a frame that arrived more than half a period late on the *next*
slot. The frame after it then took that slot too. Two frames sat on one slot, and the first was lined up
from the next slot's head pose: a one-frame jolt, 3.5 px at 1080p at 7:39 of race F
(`src\vr_mirror\e2e\replay\late_frame_same_slot.csv`).

The rule: a frame falling more than 0.2 periods (2.2 ms) before its nearest slot gets the slot before,
when both hold:
- that slot is still free (the previous frame is on an earlier one)
- the previous frame was on time (within 0.15 periods of its slot)

Measured over 4.4 h of traced driving and in e2e:

| Measure | Nearest slot | The rule |
|---|---|---|
| Two consecutive frames on one slot, race F / session E traces | 87 / 150 | 52 / 116 |
| Frames moved to another slot, race F / session E | – | 122 / 152 (0.02% / 0.02%) |
| e2e `replay_late_frame_same_slot`, frames from the wrong pose, Instant / Smooth / Smoothest | 1 / 1 / 1 (0.17°) | 0 / 0 / 0 |
| e2e `replay_queued_late_frames_smooth`, frames from the wrong pose, several runs | 4.0–5.7% | 4.1–4.9% |

The pairs left, race F / session E (`pairs_left.py` in the data folder):
- a late frame right after another late frame, which the rule leaves alone on purpose: 26 / 80
- two frames arriving almost together, the second 1.5–2.6 ms after the first (median), both rounding
  to one slot: 24 / 27
- a late frame whose slot before was taken: 2 / 9

Most come in rough stretches: 39 of 52 and 98 of 116 have another late frame among the five before.
Session E's recording has 12 pairs, which showed no jolt because the head was too still. Race F's
recording has one pair, at 7:39. Not checked: whether the drawn pose stage catches them.

**Tried and dropped on the way:**
- **Without the "previous frame on time" condition.** It took more pairs (87 → 29, 150 → 56). Every
  moved frame whose true slot session E's video shows (19) was indeed drawn earlier. But many of them
  were frames in a queue: 8 of the 19 were three slots early. There the drawn pose stage counts its
  lag from this stage's slot, so the two corrections added up. e2e `replay_queued_late_frames_smooth`
  went to 7.0–7.3% from the wrong pose (limit 7%, failing), against 4.0–5.7%.
- **Also never putting a frame on the previous frame's slot (putting it on the next one then).** It
  moved 550–2,000 frames forward to remove the same pairs, each moved frame pushing the next. In a burst of
  queued frames the truth is the other way: they were drawn for earlier slots.

The scripts and numbers are in the data folder's investigation of the stutter with smoothing 2 (`snapping.py`,
`snap_rule.py --steady 0.15`, `snap_truth.py`).

### The reported slot and pose

`ReportedArrivalTiming` and `ReportedDrawnPose` serve the OpenXR layer, whose frames carry the
display time the game drew them for, and its pose.

- **Tried and dropped: the drawn slot as the frame's slot,** with its de-jittered arrival that slot
  minus the running median gap from arrival to slot.
  - In `stage_replay` it matched the default: no frame from the wrong pose.
  - In e2e (the fake game with the layer's frames) it broke as soon as the game's timing did. When the
    game falls a slot behind, the gap changes by a period and the median flips at once. One frame's
    step then jumps by about 11 ms. `openxr_game_behind` at Instant: jitter 13.5 times the head's, a
    stall, and 1.9% of frames missed.
  - With the de-jittered arrival measured on the grid instead, the drawn slot as the frame's moment
    still put frames off the arrival rhythm. A frame seen a period late (its copy's marker checked a
    frame later, after a dropped one) kept its early moment while it was shown a period later. The
    look-ahead's path then ran through moments out of step with the images.
    `openxr_dropped_frames_smooth`: jitter 0.93 of the head's (limit 0.1, Pimax 0.02).
- **What replaced it, as for Pimax:**
  - Stage 1 returns the arrival measured on the display grid (the phase's circular median), and the
    slot the frame is shown in at that rhythm, which is the drawn slot when the frame is on time.
  - Stage 2 takes the pose of the drawn slot, which travels in the frame's record (`drawnSlot`).
  - `stage_replay --pipeline --arrival_timing reported --drawn_pose reported`, with each frame
    reporting the slot it was really drawn for: no frame from the wrong pose in any input at Instant or
    Smoothest, and the same lag and edge numbers as the default.
  - In e2e all 15 OpenXR runs pass, every frame from its exact pose.
- **Open: the horizon's worst tilt with the look-ahead.** In the OpenXR scenarios, Smooth and
  Smoothest tilt the horizon 0.05–0.14° more at their worst than Instant. That is beyond the 0.05° the
  comparison with Instant allows.

  | Scenario | Instant / Smooth / Smoothest, worst tilt |
  |---|---|
  | `openxr_stabilization` | 0.22 / 0.29 / 0.26° |
  | `openxr_dropped_frames` | 0.18 / 0.26 / 0.26° |
  | `openxr_black_borders` | 0.64 / 0.63 / 0.78° |
  | The Pimax scenarios, for comparison | 0.23 / 0.21 / 0.22° |

  - Typical frames are more level than Pimax's: a median of 0.035–0.041° against 0.07°.
  - It isn't tied to the head's speed. A four times smaller fake image (less averaging in the store)
    doesn't change it.
  - Not explained.
  - With the view's camera levelled itself (below, "Fixed: the same zoom showed a narrower view"), all
    four comparisons passed in one full run: worst tilts 0.15–0.24° at every smoothing
    (`reference\e2e_results.md`, run 6). The fake OpenXR eye is turned 1°, so the old camera tilted
    with the head's pitch, and the look-ahead's pitch differs from Instant's. That is the likely cause.
    One run only, so not settled.
  - The next full run showed the same, with `openxr_game_behind` failing too (0.175 / 0.259
    / 0.256°). Which look-ahead setting is worst changes from run to run (`openxr_dropped_frames`
    0.198 / 0.314 / 0.221°). See `reference\e2e_results.md`.

## Stage 2: drawn pose

- **`stage_replay --stage drawn_pose`** (`reference\e2e.md`): its numbers when it was made equal
  the lag scores before. `queued_late_frames`: 8.6 / 8.3 / 4.3 / 4.3% wrong, at the mirror app's Instant,
  the plugin's Instant, half a second later and a second later.
- **The cockpit correction, measured** in e2e `queued_cockpit` (the game behind at 82 fps with a
  detailed cockpit, `findings\e2e.md`, "The cockpit correction"): visible pose jumps on 1.1–1.2% of
  frames, against 12.7–29.3% with the slot check alone. The replays hold only 64×32 thumbnails of the
  middle of the eye, so they can't judge it.

### Tried and dropped for the cockpit correction

An offline bench of the e2e fake's cockpit and queue, 15 s, measured in visible jumps:
- **Patches at fixed areas in both frames.** A turning head carried the cockpit out of them, by 12–23
  texels a frame in fast glances, and every patch failed there. The moved second set of patches took
  the jumps from 10.6% to 5.6%.
- **Measuring from the slot check's pose without the last correction.** Every step then had to find
  the whole correction (1–2°), beyond the search.
- **The fade scaling the filter itself.** Fading compounded frame by frame: the correction shrank by
  the fade's share each frame, a jump of 0.1° a frame at fade-out. The fade scales only what is shown.
- **A step limit from the head's own turn over four slots.** The predictions of neighbouring slots
  differ by up to 0.4° in head tremor where the head moved 0.05°, so true steps were refused.
- **Pulling back at the time constant's full speed.** 6.3% visible jumps, against 1.4% at most 3°/s.
  The pull itself glided the image by 0.1° a frame, and more where the slot error was 3–4°.
  - Longer time constants (0.5–2 s) without the limit: 2.7–1.5%.
  - With no pull back at all, the correction drifted 3.4° on average.
- **The rotation agreed on from the median yaw and pitch alone.** Steps with roll were refused.
- **No robust weights and no record of disagreeing patches.** With the head still while the car
  cornered, the correction crept 0.12° a frame towards the scenery past the windscreen's edge.

### Fixed: after hiding and showing the OBS source, the stage saw each frame's image late

- **What happened.** The OBS plugin makes a new D3D device each time the source is shown. The feed
  (`src\vr_mirror\core\adapters\d3d\drawn_pose_feed.*`) kept its thumbnail and patch makers from the old
  device, and used them with the new device's context. So the stage saw each frame's image only 1–2 s
  after it arrived.
- **Its effect.** In race F (hidden, then shown 10 s later), the frames shown at Smooth's 533 ms delay
  found their own judgement on 0.2% of ticks, for the rest of the session. Records turned up 1.2–2 s
  after arrival, so only frames shown during pauses had one. Each frame fell back to the slot judged
  last.
- **The other traces.** The four other traced sessions of the same build had no hide and show, and
  found their own judgement on 100% of ticks (one on Smooth included).
- **A crash, maybe related.** OBS also crashed on closing after race F, and only then. Not checked
  whether this was why: there was no debugger to read the dump.
- **The fix.** `Init` with another device makes the images afresh, and the ring's `Stop` releases them
  (`DrawnPoseFeed::Release`).
- e2e can't show it, because the mirror app makes its device once. `judged_scan.py` in the data
  folder's investigation of the stutter with smoothing 2 checks a trace.

### Other findings

- **The moment is the slot a frame is shown in,** not the earlier one a late frame was drawn for.
  With the earlier one, a re-timed frame's view jumped back along the path by a frame's motion: up to
  0.35° in `replay_false_retiming_featureless_cockpit` at Smoothest (`findings\e2e.md`, "Smoothing
  compared with Instant: what it found"). The moment has since become plain frame data
  (`FrameTimes::moment`) instead of being worked out from the frame's lag, with the same numbers
  (`stage_replay --golden` byte for byte).
- **Tried and dropped: the arrival slot as the measured head's moment** (`stage_replay --pipeline
  --drawn_pose measured`). The measured pose is the head at the pose time, about 22 ms
  before the slot. So the look-ahead's view trailed the image by that much head motion:

  | Input | Measure | Before | After |
  |---|---|---|---|
  | `edge_test+heartbeat`, zoom 1.2, Smooth | Edge limit | 0% | 16.1% |
  | | Small-move jitter | 0.022° | 0.334° |
  | | Lag p99 | 4.48° | 5.49° |
  | `racing+heartbeat` | Small-move jitter | 0.002° | 0.027° |

  So a drawn pose says where its poses sit (`MomentOf`).
- **The path's moments are checked against their predicted pose.** Against the measured head, the
  predictions' own error (1.7° rms in `black_borders`' turns) left the last-resort limit acting on 1.5%
  of frames at zoom 1.2 (`findings\e2e.md`, "Edges planned for with the look-ahead").
- **`MeasuredDrawnPose::PosesAt` copied the window's heads** instead of asking again, because a live
  `PimaxSource` can extrapolate differently between two calls. (The measured drawn pose has since
  been removed, below.)
- **Merged from two stages.** Before, the frame matching (stage 2 then) handed hosts a lag
  and a pose correction per frame. The hosts kept them beside each frame, and the drawn pose (stage 4
  then) turned them into a pose. The lag also set traces' columns and a stand-in image's lead. Since,
  one stage answers with the pose. `stage_replay --golden` was byte for byte main's after the merge.
- **In `findings\e2e.md`:**
  - "Fixed (the mirror app and the OBS plugin): when LMU falls behind, frames were warped from a pose
    that is too new", with its tried-and-dropped penalties and gates
  - "Why the dust replay fails": the 64×32 thumbnails can't tell the lags apart there
  - "Fixed: with Smooth and Smoothest, more frames got the wrong pose": hindsight for held frames

## Stage 3: frame picker

- **Identical to the plugin's own picking before this stage,** tick by tick. Checked with
  `stage_replay --stage frame_picker`, at each smoothing:
  - on two OBS traces, of 54,444 and 403,469 ticks
  - on synthetic ticks at 50, 59.94, 60 and 144 Hz, with the smoothing changed mid-run

  Compared: the entry, the kind, the delay, the moment, the tick the delay is fixed, and the entries in
  use. 0 differences. The copy of the plugin's code it was checked against was removed after.
- **`kHeld` never happens as written.** When nothing due is ready, the last shown frame is still in
  the store only if it is among the ordered entries, and then it is picked as a repeat. 0 held ticks
  in all of the above. It is left as it is, because it is the plugin's behaviour. A store whose shown
  entry can be ready but excluded would need it.
- **The ring's size follows the delay:** the frames in the delay plus 3, at least 4
  (`src\vr_mirror\obs_plugin\README.md`).
- **Fixed: the ring was too small when the host's ticks come slower than the headset.** Its size
  counted only the frames inside the output delay, not how many could arrive before the next tick.
  When more frames arrived between two ticks than the ring held, the frame shown at the previous
  tick fell out of the ring. `FixedDelayStep` then took its branch for when the previous frame isn't
  found, which has no 4 ms slack and always labels its pick `kNext`, however far it caught up. The
  size now adds the frames that can arrive before the next tick (`ceil(tickPeriod / period)`), when
  the host ticks slower than the display.

  Measured with `stage_replay --stage frame_picker`, synthetic frames, Look-ahead, before and after:

  | Headset, OBS | Entries | Ticks labelled `kNext` | Frames shown after a `WillShow` no |
  |---|---|---|---|
  | 144 Hz, 60 fps | 81 → 84 | 290 → 89 | 102 → 15 |
  | 90 Hz, 60 fps | 52 → 54 | 951 → 952 | 6 → 6 |
  | 90 Hz, 50 fps | 52 → 54 | 374 → 376 | 8 → 8 |

  At 144 Hz, 2.4 headset frames arrive for every OBS tick, so most ticks should be `kJump` (catching
  up over several frames) once the previous frame is found. With the ring too small, most were
  mislabelled `kNext` instead. At 90 Hz the mismatch is smaller, so the fix only recovers a frame or
  two over each run. `stage_replay --golden` and the two OpenXR traces (90 Hz headset, OBS at 90 fps, where
  the ring's size doesn't change) are unchanged.
- **The fixed delay stores every frame, and OBS shows only some of them.** Measured with
  `stage_replay --stage frame_picker` on the synthetic frames of a 90 Hz headset, with Look-ahead for
  most of each 30 s run. Shares are of the frames due before the run ends, about 2,550 per run:

  | OBS | Frames shown | Still stored when due | Most entries holding a frame |
  |---|---|---|---|
  | 144 fps, faster than the headset | 98% | 100% | 55 |
  | 90 fps, the headset's own rate | 98% | 98% | 55 |
  | 60 fps, slower than the headset | 68% | 99% | 57 |
  | 59.94 fps | 67% | 99% | 57 |
  | 50 fps | 56% | 98% | 57 |

  - At 144 fps the 2% not shown are skipped where the view jumps ahead. 44 frames go at the switch
    from Look-ahead to Instant (0.5 s), and 3 each time the copy delay is fixed (about 35 ms). A few
    single frames are skipped with Instant, when their copy wasn't ready in time.
  - The 2% gone before they were due are let go of when the store shrinks. About 41 frames per run go
    at the switch from Look-ahead to Instant. Another 2–3 go each time the copy delay is fixed and the
    store shrinks to its size.
  - The store holds 55 entries during the warm-up and 52 once the copy delay is fixed, whatever OBS's
    frame rate.
- **Fixed: the warm-up's store assumed a 90 Hz headset.** It was sized for 45 ms of copy and the
  smoothing's delay at 90 Hz: 55 entries with Look-ahead, where a 144 Hz headset needs 86. Frames
  were overwritten before they were due, and OBS had nothing to show. The size now comes from the
  display's period that the frame source reports, at the start and on every tick of the warm-up.
  Measured on the synthetic frames of a 144 Hz headset with OBS at 60 fps:

  | | Assuming 90 Hz | The headset's period |
  |---|---|---|
  | Ticks with nothing to show | 308 of 1,800 | 67 (as at 90 Hz) |
  | Frames still stored when due | 84% | 98% |
  | Frames shown | 36% | 42% |
  | Most entries holding a frame | 81 | 86 |

  The 90 Hz runs and `stage_replay --golden` were unchanged, byte for byte.
- **Fixed: the warm-up counted each copy at every tick it stayed in the store** (#33). `WarmUp`
  pushed the delay of every copied frame in the store on every tick, so a frame held for half a
  second counted dozens of times: on the synthetic frames, 175 to 296 frames made up samples of 990
  to 13,764. It also counted the copies made before a restart. It now counts each copy once, by its
  serial, and only the copies made since the restart: those before may have been made another way
  (held for the next frame, with Look-ahead before a switch to Instant). A high-water mark of the
  serials counted would miss the copies that finish late, which are the 95th percentile's.
  - On an OpenXR trace, copy times synthetic, the delay fixed was 5.0 ms with Instant and 9.7 ms
    with Look-ahead from the same copy times. It is now 8.9 ms for both, and 20.1 ms for both when
    each frame is held for the next.
  - The synthetic runs still fix 5.0 ms at 90 Hz and 9.8 ms at 144 Hz. Their copies take 1–3 ms,
    and 5% of them 5–30 ms, so the 95th percentile falls at that gap. Which side it falls on depends
    on how many slow copies the 2 s held (about 9 of 180 at 90 Hz, 14 of 288 at 144 Hz). That is the
    test's distribution, not the counting.
  - `stage_replay --golden` is unchanged. Not checked with a real GPU's copy times.
- **OBS's ticks can be predicted half a second ahead to within microseconds.** A picker that decides
  ahead which frame each coming tick shows predicts the ticks as the last tick plus whole OBS frame
  periods. Measured with `src\vr_mirror\recording_analysis\tick_regularity.py` on 8 frame traces of the
  OBS plugin with the OpenXR source, OBS at 90 fps: 1.57 million ticks in 4.9 h.
  - 0.5 and 0.6 s ahead, the real tick was off the prediction by at most 0.002 ms. None was off by
    1 ms or more.
  - The reason: the plugin's tick is the time OBS scheduled for the video frame
    (`obs_get_video_frame_time`), which steps by exactly one frame period, moved onto the frame
    source's clock. Only that clock's slow correction moves it, by microseconds.
  - OBS skipped ticks in 4 places, 1 to 10 ticks in a row. The ticks after a skip were still on the
    same grid.
  - So the margin for the clocks' noise in issue #27's first way can be far below 1 ms, and its second
    way can rely on the predicted ticks.
  - At 60 and 120 fps too: one trace with the OpenXR source and OBS's frame rate changed while it ran
    (90, 60 and 120 fps: 30,678, 2,125 and 9,269 ticks). At each rate no tick was off the prediction
    by more than 0.001 ms, 0.1 to 0.6 s ahead, and OBS skipped none. The script splits a trace where
    the rate changes. The Pimax source, on the same clock correction, wasn't measured.
- **Fixed: when the ring shrank, it could drop the frame on screen, and the fixed delay stepped
  back.** Shrinking freed the ring's entries by raw index, past the new size, whatever they held.
  Once the ring had wrapped, the newest entry's index could be anywhere, so this sometimes freed the
  frame on screen, not the oldest one. `FrameRing::ShrinkTo` (and `FrameStore`'s matching change)
  now keeps the entries most recently copied, compacted to the new size, wherever they physically
  were. Measured with `stage_replay --stage frame_picker`, synthetic frames, Look-ahead, at a 144 Hz
  headset with OBS at 60 fps: repeats with a newer frame due dropped from 3 to 0 (jittered ticks) and
  2 to 0 (exact), out of about 10 repeats total. `stage_replay --golden` is unchanged. Not checked in
  a recording.
- **`stage_replay`'s store emptied itself when it grew,** where the plugin's ring keeps its frames,
  and it took a new size at once, where the ring takes it at the next copy. Now it does as the ring
  does. At the switch back to Look-ahead the frames already held can then be shown: 3 to 7 fewer
  ticks with nothing to show per synthetic run, and the other counts move by 4 or less. The numbers
  in this file from before were measured with the old store. `stage_replay --golden` is unchanged.
- **OpenXR traces replay in `stage_replay`, as the plugin had them.** Their frames' de-jittered
  arrivals, rebuilt by the source's arrival timing, match the plugin's to within the trace's 0.001 ms
  at the median and the 99th percentile, over 615,148 and 520,199 ticks of two traces. 6 and 12
  ticks are off by more than 1 ms, all within a few frames of a new game session. With the arrival
  timing restarted at every pause over 1 s instead, 1,129 and 1,462 ticks were off by more than 1 ms: the source doesn't
  restart it.
- **The fixed delay, run ahead, says which frames no tick will show, and picks as before.** Its rule
  (`FixedDelayStep`) runs over the coming ticks on OBS's grid (`FixedDelayAhead`). Whether it shows
  frame N depends only on the frames up to N+1, so `WillShow` answers once N+1 has arrived. The picks
  are the same as before, tick for tick, on the synthetic runs and two OpenXR traces, and
  `stage_replay --golden` is unchanged. Synthetic runs with exact ticks, and the traces (90 Hz,
  OBS at 90 fps), the store keeping every frame:

  | Input | Said no | Shown after all |
  |---|---|---|
  | 90 Hz, OBS 60 fps | 633 of 2,548 | 6 |
  | 90 Hz, OBS 59.94 fps | 643 of 2,564 | 8 |
  | 90 Hz, OBS 50 fps | 867 of 2,557 | 7 |
  | 90 Hz, OBS 90 fps, the headset's own rate | 0 | 0 |
  | 90 Hz, OBS 144 fps | 0 | 0 |
  | 144 Hz, OBS 60 fps | 1,854 of 4,104 | 15 |
  | Traces, Look-ahead | 82 of 605,005 and 27 of 511,036 | 1 and 0 |
  | Traces, Instant | 87 of 605,005 and 21 of 511,036 | 3 and 1 |

  - At 60 fps it says no to about 3 of every 4 frames never shown. The rest come during the
    warm-ups (2 s after each start and smoothing switch), when it can't decide yet.
  - At the headset's own rate, or faster, it never says no: every frame is shown.
  - With all copies at 1–3 ms, the 90 Hz synthetic runs have 0 or 1 frames shown after a no: those
    are late copies, which the run ahead assumes ready.
  - At 144 Hz the store-size and shrink fixes (above) cut the frames shown after a no from 102 to
    15. What is left are late copies, as at the other rates.
  - The grid follows every tick. Kept from the first tick on, it drifted over a trace of an hour or
    two (the period rounded, the clocks' correction), and frames due near the 4 ms slack's border
    went the other way: 19 of 45 and 16 of 35 shown after a no with Look-ahead.
- **Copying only the frames shown, with Look-ahead, shows the same frames in less memory.** The
  OpenXR source can hold each frame until the next one arrives, ask the forecast, and copy it or
  not. The store then needs room for the frames shown only. `stage_replay --stage frame_picker` runs
  each input three ways: copied as they arrive (today), each held for the next and all copied, and
  held with only those shown copied. Synthetic runs with exact ticks, Look-ahead with an Instant
  third in the middle:

  | Headset, OBS | Store entries, held and all copied / only those shown | Copies made | Repeats with a newer frame due: today / held and all copied / only those shown |
  |---|---|---|---|
  | 90 Hz, 60 fps | 56 / 38 | 2,165 of 2,592 | 0 / 0 / 0 |
  | 90 Hz, 59.94 fps | 55 / 37 | 2,183 of 2,606 | 0 / 0 / 0 |
  | 90 Hz, 50 fps | 56 / 32 | 2,011 of 2,603 | 0 / 1 / 0 |
  | 144 Hz, 60 fps | 86 / 37 | 2,925 of 4,179 | 0 / 0 / 0 |
  | 90 Hz, 90 fps | 54 / 55 | all | 12 / 13 / 12 |
  | 90 Hz, 144 fps | 53 / 53 | all | 12 / 13 / 11 |

  - On an OpenXR trace of 766,094 frames (90 Hz, OBS faster than the headset), Look-ahead copied
    766,056 and repeated exactly as when all were copied, with none of its repeats with a newer
    frame due. At the headset's rate or faster nearly every frame is shown, so nothing is saved.
  - **Instant copies every frame as it arrives.** Its frames are due 5–25 ms after they arrive, and a
    copy running late (5% of the runs' copies take 5–30 ms) made the picker show a frame the forecast
    had passed over: 6 to 33 extra repeats with a newer frame due per run. So the forecast passes
    over a frame only 0.1 s after the next one's arrival (`kFixedDelayCopyDoneS`: two display periods
    of holding and the 45 ms longest copy delay), which only Look-ahead's delay reaches, and the
    picker asks for the frames to be held only then (`TickRecord::copiesShownOnly`). Holding them at
    Instant would only have delayed them: 8.9 to 20.1 ms on the trace.
  - Holding a frame for the next one adds about a display period to the copy delay: 8.9 to 20.1 ms
    with Look-ahead on the trace.
  - The frames copied before the forecast started are past only once they were due, so the store
    takes its smaller size three of the longer periods (display or tick) after the delay is fixed.
  - A smoothing switch can show a skipped frame's place as a repeat: the 50 fps run's one frame shown
    after a no arrived just before its switch to Instant, under the old delay. The view jumps by the
    smoothing's delay there anyway.
  - With the ticks jittered by ±0.25 ms, more than real OBS (above), the 59.94 fps run repeated 5
    times with a newer frame due, the others as with exact ticks.
  - At 90 and 144 fps the three ways repeat alike, all in the Instant third: late copies, at the
    exact ticks' phase. Before the warm-up counted each copy once (above), the Instant third after
    Look-ahead counted the held copies too and fixed a longer delay (15.5 against 12.6 ms), and only
    the held runs repeated there.
  - Holding every frame lost images in LMU: the layer writes a frame's texture over sooner than
    holding allows when the PC is busy (`findings\obs_plugin.md`, "Copying only the frames OBS
    shows"). Since, the forecast says as each frame arrives whether a tick shows it even with the
    next frame on time (`ShowForecast::Arrived`, run ahead without keeping its ticks), and only the
    others are held. The synthetic runs then copy 2,169 of 2,592 frames at 60 fps and 2,927 of 4,179
    at 144 Hz with OBS at 60 fps, with the repeats of copying at arrival and its 5.0 and 9.8 ms copy
    delay.
- **Tried and dropped: the tick plan (`TickPlanPicker`), issue #27's second way.** Each tick showed
  the newest frame due by its grid time, with no slack. `stage_replay --stage frame_picker
  --frame_picker tick_plan`, synthetic frames, the store keeping every frame:

  | Headset, OBS | Said no | Shown after all | Repeats, tick plan / fixed delay | Jumps |
  |---|---|---|---|---|
  | 90 Hz, 60 fps | 655 of 2,548 | 7 | 44 / 17 | 798 / 769 |
  | 90 Hz, 59.94 fps | 657 of 2,564 | 10 | 40 / 17 | 809 / 786 |
  | 90 Hz, 50 fps | 872 of 2,557 | 7 | 25 / 14 | 1,070 / 1,056 |
  | 90 Hz, 144 fps | 0 of 2,550 | 0 | 1,674 / 1,670 | 14 / 2 |
  | 144 Hz, 60 fps | 1,852 of 4,104 | 19 | 12 / 9 | 1,642 / 1,434 |

  - Every frame said yes to during the warm-ups (2 s after each start and smoothing switch), when it
    can't decide yet: about 200 per run at 60 fps were said yes and never shown.
  - The frames shown after a no: the next frame was due, but its copy wasn't finished (5% of the
    run's copies take 5–30 ms, the copy delay is 5 ms), so the tick showed the frame before. With all
    copies at 1–3 ms, none was shown after a no, but 1 right after a switch to Instant, where a
    restart drops the earlier answers. A host that skips those copies would show the last frame
    again at that tick.
  - The extra repeats come after a single dropped game frame (measured on the 60 fps run, all copies
    at 1–3 ms: 20 of its 21 extra repeats). The next frame then comes 22 ms later, more than OBS's
    16.7 ms, so one tick has no new frame. The fixed delay moves one frame per tick and catches up
    only when two frames are 4 ms overdue, so it is often a frame behind, which covers the gap.
  - **On real traces it repeats and skips far more than the fixed delay.** Two OpenXR traces with a
    90 Hz headset and OBS at 90 fps (615,149 and 520,202 ticks), copy times synthetic:

    | Smoothing | Repeats with a newer frame due, fixed delay / tick plan | Jumps |
    |---|---|---|
    | Instant | 13,087 / 21,164 and 12,063 / 18,490 | 5,825 / 20,935 and 4,704 / 18,223 |
    | Look-ahead | 2 / 121 and 2 / 708 | 83 / 269 and 28 / 681 |

    At equal rates a frame's due time can sit close to a tick for a long time, and the tick plan
    shows it at whichever tick comes first after it, so small noise moves it a tick either way: a
    repeat, then a jump. The fixed delay's 4 ms slack holds it to one frame per tick there.
  - Tried and dropped: showing frames up to 4 ms before they were due, like the fixed delay's
    slack. With all copies at 1–3 ms, the 60 fps run still repeated 40 times, and frames were shown
    after a no in three runs (41 at 50 fps, 60 at 59.94 fps, 116 at 144 Hz), because a frame 4 ms
    early often wasn't copied yet.
  - A repeat after a dropped game frame shows the game as it was, and is allowed (#27). Counting only
    the repeats with a newer frame due by the tick, the tick plan has 8 / 12 / 7 at 60 / 59.94 / 50
    fps against the fixed delay's 3 / 4 / 3, and 4 against 2 at 144 Hz. They are late copies: the
    newer frame was still being copied, where the fixed delay, often a frame behind, leaves a late
    copy more time.
  - At 144 fps it counts 140 against 22. 111 of those are the synthetic ticks' ±0.25 ms jitter: the
    picker judges a frame due by the tick's grid time, and the frame became due between the grid time
    and the jittered tick. Real OBS ticks lie on the grid to within 0.002 ms (above). The other 29
    are late copies. With the ticks on the exact grid, it counts 28 against 21 on the same frames,
    and the other runs change by 2 or less. The ±0.25 ms runs stay, because they show how the tick plan
    depends on the ticks keeping to the grid.
- **The fixed delay's moments trail their images and jump once. The slot timeline's didn't**
  (`stage_replay --stage frame_picker --frame_picker K`, the shorter of those OBS traces and
  synthetic ticks). The slot-timeline picker has since been removed (below).

  | Measure | Fixed delay | Slot timeline |
  |---|---|---|
  | The shown image's slot minus the tick's moment, median, Instant / Smooth / Smoothest | 13.4 / 23.0 / 23.0 ms | −8.4 / 1.3 / 1.3 ms |
  | The largest jump of the moments, apart from the ticks' own step | 30–35 ms | 0.8–2.3 ms |

  - Negative means the tick's moment is after the slot, with an older image standing in.
  - The fixed delay's jump is at the tick the copy delay is fixed. 40 ms is assumed until then.
  - The picks themselves are identical, run for run: the same next, repeat, jump, held and none
    counts, and the same tick and delay fixed.
- **In e2e on the mirror app's ticks** (`findings\e2e.md`, "Drawing on ticks"):
  - The shown image's drawn slot runs 16.2 ms ahead of the tick's moment with the fixed delay, and
    −5.6 ms (half a period) with the slot timeline.
  - With the edges of that date, low-zoom jitter as a share of the head's at Smoothest: 1.58 with the
    fixed delay, 0.98 with the slot timeline, and 0.39 for the window drawing per frame.
  - Instant's edge limit: 20.5% against 1.5%.
  - It was a candidate for the plugin, after an OBS recording.
- **Fixing the copy delay skips 3 frames once,** with either picker. 40 ms is assumed for 2 s, then
  the 95th percentile plus 2 ms (at least 4 ms) is fixed.
  - With copies ready in 0.2–1.4 ms (the mirror app), every frame becomes due 36 ms earlier, 3 at
    once (a `kJump`).
  - That is all of the 0.21–0.28% missed in e2e's synthetic tick runs.
  - The plugin does the same once per start (30–35 ms on the traces).
  - The slot timeline kept the view from jumping there, but not the image.

## Stage 4: smoothing

### One exact angle

The smoothings measure the head's speed and lag with `RotationAngleAcos` (`src\vr_mirror\core\common\rot.h`,
2 acos of the float dot), and the image room the view's lag and its axis with `RotationAngleAxisAcos`
(`2 acos(w)` and `sqrt(1 - w²)`). Both read a small turn as
a gap from 1 in the cosine of half the turn, which a float holds in steps of 6e-8.
`RotationAngleAtan2` (2 atan2(|v|, |w|)) reads the sine of half the turn instead. A head pose turned by
a known amount reads:

| True turn | `RotationAngleAcos` | `RotationAngleAtan2` |
|---|---|---|
| 0.01° | 0 | 0.0100° |
| 0.04° | 0.0396° | 0.0400° |
| 0.06° | 0.0396° | 0.0600° |
| 0.1° | 0.1047° | 0.1000° |
| 0.5° | 0.5020° | 0.5000° |

At 90 Hz a head turning 3°/s moves 0.033° per frame, which `RotationAngleAcos` reads as 0 or 0.04°.

#54 moved the core to `RotationAngleAtan2` (then `RotationAngle`, from `AngleBetween`), which changed
every run of `stage_replay --golden`. The core went back to `RotationAngleAcos` and `2 acos(w)` after
it, the image room's now as `RotationAngleAxisAcos`: `stage_replay --golden` is byte for byte the build
before #54 again in its 52 runs, with one local compiler. Between the two, the view differed by at most 0.28° with Instant (`false_retiming_head_turns`,
zoom 1.5, window), 0.023° with Look-ahead, and the edge stops were the same on every run. Of the 8 runs at
strength 0 that #54 added, only `edge_test+heartbeat` on ticks changed, at both smoothings: the 31 outputs
stopped at the edge, by at most 0.0002°. The fakes keep `RotationAngleAtan2`.

`stage_replay --pipeline` at zoom 1.5, before and after #54's change:

| Input | Look-ahead: jitter still / small | Instant: lag p99 / max |
|---|---|---|
| queued_late_frames | 0.0013 → 0.0009°, 0.0013 → 0.0007° | 4.57 → 4.66°, 4.65 → 4.75° |
| false_retiming_head_turns | 0.0013 → 0.0002°, 0.0015 → 0.0003° | 3.35 → 3.51°, 3.55 → 3.70° |
| false_retiming_short_hiccup | 0.0016 → 0.0009°, 0.0019 → 0.0003° | 4.25 → 4.25°, 4.64 → 4.64° |
| false_retiming_featureless_cockpit | 0.0014 → 0.0008°, 0.0021 → 0.0018° | 5.22 → 5.25°, 5.48 → 5.52° |

- **Look-ahead was calmer on the real heads:** each moment's time constant follows the head's speed, which
  the noise makes jumpy. Its lag stayed the same or fell by 0.01°.
- **Instant trailed a little more on the real heads,** up to 0.16° at p99. The noise reads small turns
  as faster, which raises its cutoff (`kBeta`). Its jitter stayed the same.
- **The synthetic motions** (`edge_test+heartbeat`, `racing+heartbeat`) changed by under 0.01° in every
  score. Black, edge limit, planned and wrong pose stayed 0 on every input.
- The fakes' pose predictions (`fake_pvr`, `fake_openxr`) took the head's turn over 4 ms with `2 acos(w)`
  too, about 0.4° at 100°/s, and use `RotationAngleAtan2` since #54.

## Stage 5: warp

- The image is warped from the pose the game drew it with, not from the measured head
  (`findings\e2e.md`, "The slot check": "Fixed (the mirror app and the OBS plugin): when LMU falls
  behind, frames were warped from a pose that is too new").

### Fixed: the same zoom showed a narrower view through OpenXR than through Pimax

- **Seen:** a recording with OpenXR Mirror at zoom 1.25 and Smooth looked more zoomed in than one with
  Pimax Mirror at the same settings (#5). The frame trace confirmed zoom 1.25 on every frame.
- **Cause:** the view looked along the eye's own axis and was as wide as the image's narrower side
  allows, divided by the zoom (`GeometryFor`). The two sources describe the same left eye image from
  different axes:
  - Pimax reports its tangents from the eye turned 2.0° outward: 50.1° out and 49.6° in.
  - LMU through OpenXR reports the game's own field of view, from straight ahead: 52.6° out and 47.6°
    in.
  - Turned by the 2.0°, Pimax's are 52.1° out and 47.6° in, the same image within 0.5°.
  - At zoom 1.25 the Pimax view was 86.4° wide, looking 2.0° outward. The OpenXR view was 82.4° wide,
    looking straight ahead, with 11.4° of room outward and 6.4° inward.
- **Fix:** the view looks at the middle of the image, halfway between its edges (`ImageMiddle`, applied
  in `ViewToEye`), and is the image's mean half-angle over the zoom on each side. At zoom 1.25: Pimax
  86.9° wide, 2.26° outward, OpenXR 87.5° wide, 2.5° outward, each with 6.37° of room on both sides.
  The inner side keeps the room it had, and Pimax's outer side has 0.5° less.
- **Test:** the e2e view-width check (`src\vr_mirror\e2e\README.md`, "Measures"), proven to fail on the build
  before (`reference\e2e_results.md`, "Proven to fail"). The test was written after the fix, against
  the dev skill's order (#7).
- **The horizon while looking up or down.** The smoothing levels the head's view, but the screen looks
  along the head turned by the eye's cant and the aim. A camera turned sideways from the head tilts as
  the head pitches, by about the turn times the sine of the pitch. The first full e2e run with the aim
  found it: `openxr_black_borders` tilted 2.01–2.11° at every smoothing (the fake's 1° cant plus the
  2.5° aim), against 0.64–0.78° before.
  - Pimax had it all along from its 2° cant: `black_borders` 1.22° on frames pitched over 15° on
    `main`.
  - Fixed by levelling the camera itself while stabilization is on (`ViewToEye`). With Smoothing at 0
    the view keeps the headset's roll.
  - Pitched over 15°: Pimax 1.21° → 0.31°, OpenXR 0.64° → 0.11°. This time the test (the tilt
    looking up or down, limit 0.5°) was written and seen to fail before the fix.
  - Left as it was: Pimax's worst tilt at level pitch in `black_borders`, 1.1° on `main` and with the
    fix, during the motion's fast head tilts. OpenXR's exact poses don't show it, so the Pimax frames'
    pose error is the likely cause. Not looked into.
- **Not measured again:** the zoom limits from the real-pose study (`findings\mirror_app.md`, "Core's
  pipeline on the same poses": nothing reaches the edge at 1.29, one frame in 750–1,300 planned at
  1.2). They were measured with the outer side's extra 0.5°.
- **Not known:** whether LMU's OpenXR views carry the eye's turn. The fix doesn't depend on it, because
  the image's middle is the same either way.

## Image room

### Inside the image actually shown, on ticks too

- The stop and Instant's room are the shown image's alone. On ticks the followed image (the tick's own
  moment) is never shown.
- The look-ahead plans against the images that will be shown at its moments, found from the frames'
  timing (`Pipeline::ShownLead`).
- On ticks at zoom 1.2 (e2e, fixed delay):

  | Measure | Before | After |
  |---|---|---|
  | Stops, Smooth / Smoothest | 13 / 12% | 0% |
  | Jitter as a share of the head's, Smooth / Smoothest | 1.52 / 1.58 | 0.51–0.60 / 0.51–0.53 |
  | Instant's stops | 33% | 27% |

- Drawing once per game frame stayed byte for byte the same.
- Some offline jitter numbers got worse: the first second, and single outputs at fast reversals
  (`findings\e2e.md`, "The edges in the smoothing", with what was tried and dropped).

### One place for the edges

- **Before,** the edges were stage 5: this room service, plus a last-resort limit that the glue ran
  after the smoothing, in two clips:
  - at 95% of the room against the followed image. It was counted, and its pull reached Instant with
    its next frame.
  - then against the shown image, when an older one stands in. It was not counted until that day, and
    had no pull.
- **Since,** both run inside each smoothing, in the same order and with the same numbers. Instant pulls
  its filter along in the same frame instead of the next.
- `stage_replay --golden` showed every view, pose and warp of every run byte for byte the same as
  before.
  Only the count changed, on the 14 runs drawn on OBS ticks, where it now includes the stops against
  the shown image.
- The experimental second implementation, `ShownPictureEdges`, went with the stage. It took the room
  and the limit against the shown image only, and planned the path against the images shown at its
  moments (`Pipeline::ShownLead`). Its idea, made sound, became the default the same day (above).

### Earlier measurements against the shown image

- **With the fixed delay's ticks, the limit acts far more often against the shown image.** Offline,
  `stage_replay --pipeline --ticks 90 --zoom 1.2 --input edge_test+heartbeat`:

  | Frame picker | Smoothing | Limit with the planned edges / against the shown image | Planned |
  |---|---|---|---|
  | Fixed delay | Smoothest | 0.10% / 6.87% of ticks | 23% / 94% of ticks |
  | Fixed delay | Instant | 16.0% / 24.8% | |
  | Slot timeline | Smoothest | 0.19% / 0.19% | |
  | Slot timeline | Instant | 1.41% / 0% | |

  The fixed delay's tick moment runs about 22 ms before the shown image's slot ("Stage 3: frame
  picker", above). So the view trails the shown image by that much more head motion than the planning
  saw. These counts left out the clip against the shown image (above). e2e: `findings\e2e.md`,
  "Drawing on ticks".
- **On ticks, the clip against the shown image is what shook the view at low zoom** (e2e, the mirror
  app with `output_clock=ticks`).
  - It is a hard clip, and the planning never saw that image. On ticks the path's moments fall between
    slots, so the planning checked the measured head, while the shown image is a frame's prediction,
    16 ms ahead with the fixed delay.
  - Low-zoom jitter as a share of the head's at Smoothest: 1.58 with the fixed delay, 0.98 with the
    slot timeline, against 0.39 for the window drawing per frame.
  - **Tried and dropped: switching the clip off.** With the slot timeline, jitter went 0.98 → 0.20 at
    Smoothest and 1.07 → 0.54 at Smooth, but 0.98% of frames were black. Offline with the fixed delay:
    15%.
- **`ShownPictureEdges` removed the hidden clip, but failed low zoom on ticks too** (the same runs,
  `findings\e2e.md`, "Drawing on ticks").
  - With the slot timeline, the limit acted on 0.66–0.74% at Smoothest. 7 of 8 times were on the
    ticks right after the copy delay is fixed: the image jumps 3 frames, the moments ease over 0.3 s,
    and the averaged lead lags about 1 s.
  - At Smooth the jitter was 1.89–1.98 (limit 1.2), from planning against the runtime's predictions,
    which overshoot on the fast reversal.
  - With the fixed delay, the planning acted on nearly every tick and the limit on 0–1.19%.
- **The stand-ins' lead by comparing poses, not the drawn slot** (`ShownPictureEdges`).
  - Before, the lead was the shown frame's drawn slot (its lag applied) minus the moment. That needed
    the drawn pose stage's lag outside its stage.
  - Then it was where the stand-in's pose sits among the drawn poses around the moment, updated only
    while the drawn poses move at least 0.02° a display period.
  - `stage_replay --pipeline --ticks 60 --zoom 1.2 --edges shown_picture --input
    edge_test+heartbeat`, drawn slot → poses:

  | Frame picker, smoothing | Jitter still | Jitter small | Edge limit | Planned |
  |---|---|---|---|---|
  | Fixed delay, Smooth | 0.0422 → 0.0432° | 0.1621 → 0.1609° | 5.95 → 5.66% | 79.3 → 85.2% |
  | Fixed delay, Smoothest | 0.0421 → 0.0433° | 0.1501 → 0.1496° | 6.24 → 6.39% | 85.3 → 85.3% |
  | Slot timeline, Smooth | 0.0044 → 0.0044° | 0.0041 → 0.0041° | 1.45 → 1.31% | 29.0 → 28.7% |
  | Slot timeline, Smoothest | 0.0050 → 0.0048° | 0.0052 → 0.0052° | 1.45 → 1.31% | 28.3 → 27.7% |

  - Without the 0.02° threshold, the lead followed the predictions' noise while the head was nearly
    still (slot timeline, Smoothest: still jitter 0.025°).
  - At 0.1° it lagged in slow turns (fixed delay, Smoothest: small-move jitter 0.160°).

### Other findings

- **Edges planned for with the look-ahead** (`findings\e2e.md`): `black_borders` at Smoothest, zoom
  1.2, went from jitter 1.06 of the head's and the limit on 1.6% of frames to 0.48 and 0%. Tried and
  dropped there: a correction shaped after the solve, and weight 100,000 with five passes.
- **Before the planning** (`findings\e2e.md`, "The first mirror app"): auto zoom and pinning the view to
  "head + room" near the edge were dropped. Instant's speed-scaled catch-up was kept.
- **A service, not a protocol.** Before, the edges planned the look-ahead's path
  themselves, in about fifteen calls that the glue interleaved with the smoothing's. So a new smoothing
  had to implement the edges' planning protocol, and the reverse. Since, the planning is the
  look-ahead's own (the same margin, weight and passes), and the image room answers room questions.
  `stage_replay --golden` was byte for byte the same.

## Observer

- In older builds each host assembled and formatted its own trace rows and stamp: the OBS plugin per
  tick, the mirror app in three places, with different columns. A stage's method details (lags,
  corrections) had to be passed out to them.
- Older traces couldn't show:
  - which frame the view followed
  - when the edge limit acted on a repeated frame. It wasn't counted at all.
  - what the drawn pose stage decided per frame

  An analysis of a real recording had to rebuild these from the poses, by guessing (the data folder's
  shake in recordings).

## Removed: the measured drawn pose and the slot-timeline frame picker

Both went with the settings and the experimental output that reached them.
- **The measured drawn pose** (`MeasuredDrawnPose`, the setting `predicted_pose` off): the measured
  head at the frame's de-jittered arrival plus `latency_ms`. It was never exactly the pose a frame was
  drawn with. The OBS plugin always used the pose the game rendered with.
- **The slot-timeline frame picker** (`SlotTimelinePicker`, only with the window's experimental
  `output_clock=ticks` and `frame_picker=slot_timeline`). It kept the fixed delay's picks, but moved
  each tick's moment on by the frames' lead from arrival to display slot, averaged over about 2 s. So
  the view was for the moment the image shows, rather than about 22 ms before it. It never became a
  default, because drawing on ticks lost (`findings\e2e.md`, "Drawing on ticks").
