// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "measures.h"

#include "pipeline/4_smoothing/lookahead_smoothing.h"

namespace {

    void MeasureFrames(const Scenario& sc, const Measured& d, Result& r) {
        const FakeLog& log = d.log;
        const ToolTrace& tools = d.tools;
        const std::vector<ViewSample>& caps = d.caps;

        const double gameFps = log.arrivals.size() > 1
                                   ? (log.arrivals.size() - 1) / (log.arrivals.back() - log.arrivals.front())
                                   : 0;

        double toolFps = 0, toolGap = 0;
        ToolPresentStats(tools, &toolFps, &toolGap);
        int considered = 0;
        const int missed = MissedGameFrames(log, tools, &considered);
        const double capturedFps = caps.size() > 1 ? (caps.size() - 1) / (caps.back().t - caps.front().t) : 0;
        AddMeasure(r, {"game frames/s", gameFps, std::nullopt, "fps"});
        AddMeasure(r, {"tool frames/s", toolFps, sc.limits.minToolFps, "fps", false});

        AddMeasure(
            r,
            {"game frames the tool missed",
             considered ? 100.0 * missed / considered : 0,
             sc.limits.maxMissedPct,
             "%"}
        );

        double repeatPct = 0, skipPct = 0;
        RepeatSkipPct(log, tools, &repeatPct, &skipPct);

        AddMeasure(
            r,
            {"tool frames repeating one",
             repeatPct,
             std::nullopt,
             "% (ticks showing the game frame before again)"}
        );

        AddMeasure(
            r,
            {"tool frames skipping one",
             skipPct,
             std::nullopt,
             "% (moved past a game frame without showing it)"}
        );

        AddMeasure(r, {"longest tool frame gap", toolGap, sc.limits.maxToolGapMs, "ms"});

        AddMeasure(
            r,
            {"tool present jitter",
             PresentJitterMs(tools),
             std::nullopt,
             "ms rms (lower = fewer OBS repeats)"}
        );

        double delayMs = 0, delaySpreadMs = 0;
        PresentDelayStats(tools, &delayMs, &delaySpreadMs);
        AddMeasure(r, {"arrival to present", delayMs, std::nullopt, "ms (median)"});
        AddMeasure(r, {"  its spread", delaySpreadMs, std::nullopt, "ms (1st to 99th percentile)"});
        AddMeasure(r, {"captured frames/s", capturedFps, std::nullopt, "fps (window capture)"});

        if (sc.viewOnScreen) {
            AddMeasure(
                r,
                {"60 fps OBS repeats (moving)", ObsRepeatPct(caps, log), sc.limits.maxObsRepeatPct, "%"}
            );
        }
    }

    // What the tool does before the game starts, for scenarios that start the game late.
    void MeasureBeforeGame(const Scenario& sc, const Measured& d, Result& r) {
        r.lines.push_back("  before the game started");

        if (d.openxr) {
            // No runtime to call: the tool only looks for the layer's memory once a second meanwhile.
        } else if (d.log.idleCalls < 0) {
            AddError(r, "the fake logged no idle calls (did the game start?)");
        } else {
            AddMeasure(
                r,
                {"runtime calls/s while no game ran",
                 d.log.idleCalls / std::max(1e-9, d.log.idleSeconds),
                 sc.limits.maxIdleCallsPerSec,
                 "/s"}
            );
        }

        AddMeasure(
            r,
            {"first game frames missed",
             static_cast<double>(MissedAtStart(d.log, d.tools)),
             sc.limits.maxStartMissed,
             ""}
        );
    }

    // The smoothing itself, from the tool's intended view at every frame (90 Hz, exact times).
    void MeasureSmoothing(const Scenario& sc, const Measured& d, Result& r) {
        const Series& intended = d.intended;
        const Series& eye = d.eye;
        r.lines.push_back("  smoothing (tool's intended view)");
        double maxLag = 0;

        for (size_t i = 0; i < intended.t.size(); i++) {
            maxLag = std::max(maxLag, AngleDeg(intended.dir[i], eye.dir[i]));
        }

        const double eyeJitter = JitterDeg(eye), intendedJitter = JitterDeg(intended);
        AddMeasure(r, {"head jitter (input)", eyeJitter, std::nullopt, "deg rms"});
        AddMeasure(r, {"smoothed view jitter", intendedJitter, sc.limits.maxSmoothedJitterDeg, "deg rms"});

        AddMeasure(
            r,
            {"jitter ratio smoothed/head",
             eyeJitter > 1e-6 ? intendedJitter / eyeJitter : 0,
             sc.limits.maxSmoothedRatio,
             ""}
        );

        AddMeasure(
            r,
            {"stalls mid-turn", static_cast<double>(CountStalls(intended, eye)), sc.limits.maxStalls, ""}
        );

        // As a 60 fps recording shows it: held frames (drops) and the 90-to-60 fps judder included.
        AddMeasure(
            r,
            {"recorded view jitter",
             RecordedJitterDeg(d.tools, d.log.outputAxis, 60),
             sc.limits.maxRecordedJitterDeg,
             "deg rms (60 fps)"}
        );

        AddMeasure(r, {"max lag behind head", maxLag, sc.limits.maxLagDeg, "deg"});

        AddMeasure(
            r,
            {"max view from its image", MaxViewFromImageDeg(d.tools), sc.limits.maxViewFromImageDeg, "deg"}
        );
    }

    // Exactly which pose each game frame was warped from, against the one it was rendered with.
    void MeasurePoses(const Scenario& sc, const Measured& d, Result& r) {
        const FakeLog& log = d.log;
        const ToolTrace& tools = d.tools;
        r.lines.push_back(sc.fake.count("replay") ? "  poses (replay)" : "  poses");
        const std::vector<double> errors = PoseErrorsDeg(log, tools);
        double sumSq = 0, worst = 0;

        for (double e : errors) {
            sumSq += e * e, worst = std::max(worst, e);
        }

        int considered = 0;
        const int wrong = WrongPoseFrames(log, tools, &considered);

        AddMeasure(
            r,
            {"frames from the wrong pose",
             considered ? 100.0 * wrong / considered : 0,
             sc.limits.maxWrongPosePct,
             "%"}
        );

        AddMeasure(
            r,
            {"pose error",
             errors.empty() ? 0 : std::sqrt(sumSq / errors.size()),
             sc.limits.maxPoseErrorRmsDeg,
             "deg rms"}
        );

        AddMeasure(r, {"  worst frame's pose", worst, std::nullopt, "deg"});
        const std::vector<double> jumps = PoseJumpsDeg(log, tools);
        const auto isVisible = [](double jumpDeg) { return jumpDeg > kVisibleJumpDeg; };
        const double visible = static_cast<double>(std::count_if(jumps.begin(), jumps.end(), isVisible));

        AddMeasure(
            r,
            {"visible pose jumps",
             jumps.empty() ? 0 : 100.0 * visible / jumps.size(),
             sc.limits.maxPoseJumpPct,
             "% of frames (the error changing over 0.1 deg; lower is better)"}
        );

        AddMeasure(
            r,
            {"  largest jump",
             jumps.empty() ? 0 : *std::max_element(jumps.begin(), jumps.end()),
             std::nullopt,
             "deg"}
        );

        // Drift: a drawn pose that corrects poses from the image (the cockpit correction) follows
        // the image from frame to frame and the head poses in the long run, so over the whole run
        // its error averages out; one that drifts doesn't (offline, with no pull back: 3.4 deg). Was the
        // correction's own mean (0.08-0.10 deg), which no longer leaves the drawn pose;
        // the pose error's mean read 0.29-0.31 deg there, 0.19 with the slot check alone. Over a second
        // it may hold a slot error.
        const std::vector<Vec3> errorVectors = PoseErrorVectorsDeg(log, tools);

        AddMeasure(
            r,
            {"pose drift",
             LargestMeanDeg(errorVectors, static_cast<int>(errorVectors.size())),
             sc.limits.maxPoseDriftDeg,
             "deg (the pose error's mean over the run; lower is better)"}
        );

        AddMeasure(
            r,
            {"slow pose error",
             LargestMeanDeg(errorVectors, 90),
             std::nullopt,
             "deg (largest 1 s mean of the pose error; lower is better)"}
        );
    }

    // What actually ends up on screen: the intended view plus the error from the game having
    // drawn the frame with a different head pose than the tool corrected with.
    void MeasureOnScreen(const Scenario& sc, const Measured& d, Result& r) {
        const Matched& m = d.m;
        r.lines.push_back("  on screen (captured)");

        if (!sc.viewOnScreen) {
            return;
        }

        // A camera turned sideways from the head tilts as the head pitches unless it is levelled itself,
        // so the tilt is also graded where the view looks well up or down.
        constexpr double kPitchedDeg = 15;
        double sumSq = 0, maxMismatch = 0, maxRoll = 0, maxPitchedRoll = 0;

        for (size_t i = 0; i < m.seen.t.size(); i++) {
            const double a = AngleDeg(m.seen.dir[i], m.intended.dir[i]);
            const double roll = std::fabs(m.roll[i]);
            sumSq += a * a;
            maxMismatch = std::max(maxMismatch, a);
            maxRoll = std::max(maxRoll, roll);

            if (std::fabs(PitchDeg(m.seen.dir[i])) > kPitchedDeg) {
                maxPitchedRoll = std::max(maxPitchedRoll, roll);
            }
        }

        const double seenJitter = JitterDeg(m.seen), seenEyeJitter = JitterDeg(m.eye);

        AddMeasure(
            r,
            {"image/pose mismatch", std::sqrt(sumSq / m.seen.t.size()), sc.limits.maxMismatchDeg, "deg rms"}
        );

        AddMeasure(r, {"  worst frame", maxMismatch, sc.limits.maxWorstMismatchDeg, "deg"});
        AddMeasure(r, {"view jitter (on screen)", seenJitter, sc.limits.maxJitterDeg, "deg rms"});

        AddMeasure(
            r,
            {"jitter ratio view/head",
             seenEyeJitter > 1e-6 ? seenJitter / seenEyeJitter : 0,
             sc.limits.maxJitterRatio,
             ""}
        );

        AddMeasure(r, {"max horizon tilt", maxRoll, sc.limits.maxRollDeg, "deg"});

        AddMeasure(
            r,
            {"  looking up or down", maxPitchedRoll, sc.limits.maxPitchedRollDeg, "deg (pitch over 15 deg)"}
        );
    }

    // The view's width on screen against the one its zoom asks for: the image's half-angle on each side
    // of its middle, over the zoom (FakeLog::QuarterSpanDeg). The direction it looks is graded with the
    // image/pose mismatch, which compares it with the middle of the image.
    void MeasureViewWidth(const Scenario& sc, const Measured& d, double outputAspect, Result& r) {
        std::vector<double> spans;

        for (const auto& c : d.caps) {
            if (c.valid) {
                spans.push_back(c.quarterSpanDeg);
            }
        }

        if (spans.empty() || d.tools.zoom.empty()) {
            return;
        }

        std::vector<float> zooms = d.tools.zoom;
        std::nth_element(spans.begin(), spans.begin() + spans.size() / 2, spans.end());
        std::nth_element(zooms.begin(), zooms.begin() + zooms.size() / 2, zooms.end());
        const double seen = spans[spans.size() / 2];
        const double asked = d.log.QuarterSpanDeg(zooms[zooms.size() / 2], outputAspect);

        AddMeasure(r, {"view width (between the quarter patches)", seen, std::nullopt, "deg (median)"});
        AddMeasure(r, {"  off its zoom", std::fabs(seen - asked), sc.limits.maxViewWidthErrorDeg, "deg"});
    }

    // Black borders: any of the scenario's edge and corner patches showing no direction code, in
    // every capture that could be read (also those whose view direction couldn't).
    // None in replays, whose real image covers nearly all of the window.
    void MeasureBorders(const Scenario& sc, const Measured& d, Result& r) {
        int decodedCaps = 0, blackCaps = 0;

        for (const auto& c : d.caps) {
            if (!c.decoded) {
                continue;
            }

            decodedCaps++;
            blackCaps += (c.noCode & sc.borderPatches) != 0;
        }

        AddMeasure(
            r,
            {"frames with black borders",
             decodedCaps ? 100.0 * blackCaps / decodedCaps : 0,
             sc.limits.maxBlackEdgePct,
             "%"}
        );
    }

    // Guard: the zoom should stay at its setting (an earlier auto zoom changed it during turns).
    void MeasureZoom(const Scenario& sc, const ToolTrace& tools, Result& r) {
        const float rest = *std::min_element(tools.zoom.begin(), tools.zoom.end());
        const float peak = *std::max_element(tools.zoom.begin(), tools.zoom.end());
        int zoomed = 0;

        for (float z : tools.zoom) {
            zoomed += z > rest + 0.02f;
        }

        AddMeasure(r, {"zoom: peak", peak, std::nullopt, ""});
        AddMeasure(r, {"zoom: frames zoomed in", 100.0 * zoomed / tools.zoom.size(), std::nullopt, "%"});

        AddMeasure(
            r,
            {"edge limit acted",
             100.0 * tools.edgeClamps / tools.zoom.size(),
             sc.limits.maxEdgeClampPct,
             "% of frames"}
        );

        AddMeasure(
            r,
            {"edge correction planned",
             100.0 * tools.edgePlanned / tools.zoom.size(),
             std::nullopt,
             "% of frames"}
        );
    }

}

bool LoadRun(const Scenario& sc, const fs::path& dir, Measured* d, Result& r) {
    d->openxr = UsesOpenXr(sc);

    if (!d->log.Load(dir / "fake.log")) {
        AddError(r, "fake runtime log missing or empty");
        return false;
    }

    double validPct = 0;

    {
        std::ofstream f(dir / "captures.csv");

        f << "t,received,valid,no_code\n";  // no_code: bit per Patch (patches.h) showing no direction
                                            // code
        f.precision(9);

        for (const auto& c : d->caps) {
            f << std::fixed << c.t << "," << c.received << "," << (c.valid ? 1 : 0) << "," << c.noCode
              << "\n";
        }
    }

    if (!d->tools.Load(dir / "tool_frames.csv")) {
        AddError(r, "tool frame trace missing (SIMOPTIX_VR_MIRROR_TRACE)");
        return false;
    }

    // The tool's look-ahead delay (the scenario's smoothing): it presents each frame that long after
    // its own moment, so the head is taken at presented - delay.
    // Frames are matched between the fake's log and the tool's trace by when they arrived; the OpenXR
    // layer's by the display slot they were drawn for, which both know exactly (the tool sees them a
    // frame or two after the game ended them, when the layer has seen their copies finished).
    if (d->openxr) {
        d->tools.arrival = d->tools.drawnSlot;
        d->log.arrivals = d->log.targets;
    }

    const double delay = sc.smoothing > 0 ? LookaheadOutputDelayS() : 0;
    d->m = MatchCaptures(d->caps, d->log, d->tools, delay, &validPct);
    IntendedSeries(d->tools, d->log, delay, &d->intended, &d->eye);
    r.lines.push_back("  frames");

    if (sc.viewOnScreen) {
        AddMeasure(r, {"decodable captures", validPct, sc.limits.minValidPct, "%", false});
    }

    if ((sc.viewOnScreen && d->m.seen.t.size() < 60) || d->intended.t.size() < 60) {
        AddError(r, "too few frames to analyze");
        return false;
    }

    if (sc.viewOnScreen) {
        WriteTrackCsv(dir / "track.csv", d->m);
    }

    return true;
}

void MeasureRun(const Scenario& sc, const Measured& d, double outputAspect, Result& r) {
    MeasureFrames(sc, d, r);

    if (sc.fake.count("game_start_s")) {
        MeasureBeforeGame(sc, d, r);
    }

    MeasureSmoothing(sc, d, r);

    // Replays, and synthetic scenarios with the game behind: exactly which pose each game frame was
    // warped from, against the one it was rendered with (Scenario::posesExact).
    if (sc.fake.count("replay") || sc.posesExact) {
        MeasurePoses(sc, d, r);
    }

    MeasureOnScreen(sc, d, r);

    if (sc.viewOnScreen) {
        MeasureViewWidth(sc, d, outputAspect, r);
    }

    if (sc.borderPatches) {
        MeasureBorders(sc, d, r);
    }

    if (!d.tools.zoom.empty()) {
        MeasureZoom(sc, d.tools, r);
    }

    if (sc.limits.maxTrackErrorDeg) {
        double delay = 0;
        const double err = TrackErrorDeg(d.m.seen, d.log, &delay);
        AddMeasure(r, {"view vs head (aligned)", err, sc.limits.maxTrackErrorDeg, "deg"});
        AddMeasure(r, {"  at delay", delay, std::nullopt, "ms"});
    }
}
