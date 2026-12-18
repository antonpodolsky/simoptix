// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "golden.h"

#include <windows.h>

#include <cstring>

#include "runs.h"

namespace pipeline_replay {

    namespace {

        const char* const kReplays[] = {
            "queued_late_frames",
            "false_retiming_head_turns",
            "false_retiming_short_hiccup",
            "false_retiming_featureless_cockpit"
        };

        const char* const kMotions[] = {"edge_test+heartbeat", "racing+heartbeat"};

        void Write(std::string* out, int index, const WarpParams& p, const Pipeline& st) {
            float w[28];
            static_assert(sizeof(w) == sizeof(WarpParams), "28 floats");
            std::memcpy(w, &p, sizeof(w));
            char line[2048];
            int n = snprintf(line, sizeof(line), "%d", index);
            for (float v : w) {
                n += snprintf(line + n, sizeof(line) - n, " %.6a", double(v));
            }
            for (const Quat* q : {&st.LastRaw(), &st.LastView(), &st.LastImagePose()}) {
                n += snprintf(
                    line + n,
                    sizeof(line) - n,
                    " %.6a %.6a %.6a %.6a",
                    double(q->x),
                    double(q->y),
                    double(q->z),
                    double(q->w)
                );
            }

            snprintf(line + n, sizeof(line) - n, " %u %u\n", st.EdgeStops(), st.EdgePlanned());
            *out += line;
        }

        std::string LabelOf(const GoldenRun& run, const char* extra) {
            char label[256];

            snprintf(
                label,
                sizeof(label),
                "%s smoothing=%d zoom=%.2f host=%s%s",
                run.input->name.c_str(),
                run.settings.smoothing,
                run.settings.zoom,
                run.ticks ? "ticks" : "window",
                extra
            );

            return std::string(label);
        }

    }

    std::string DefaultReplays() {
        char path[MAX_PATH];
        GetModuleFileNameA(nullptr, path, MAX_PATH);

        std::string folder = path;
        folder = folder.substr(0, folder.find_last_of("\\/"));             // vr_mirror\e2e\bin
        return folder.substr(0, folder.find_last_of("\\/")) + "\\replay";  // vr_mirror\e2e\replay
    }

    bool LoadInputs(const std::string& replays, std::vector<std::unique_ptr<Input>>* inputs) {
        std::string error;

        for (const char* name : kReplays) {
            inputs->push_back(std::make_unique<Input>());

            if (!LoadReplay(replays + "\\" + name + ".csv", name, inputs->back().get(), &error)) {
                printf("%s\n", error.c_str());
                return false;
            }
        }

        for (const char* spec : kMotions) {
            inputs->push_back(std::make_unique<Input>());

            if (!MakeSynthetic(spec, 12.0, inputs->back().get(), &error)) {
                printf("%s\n", error.c_str());
                return false;
            }
        }

        return true;
    }

    std::vector<GoldenRun> GoldenRuns(const std::vector<std::unique_ptr<Input>>& inputs) {
        std::vector<GoldenRun> runs;

        for (const auto& input : inputs) {
            for (int smoothing = 1; smoothing <= 2; smoothing++) {
                for (float zoom : {1.2f, 1.5f}) {
                    for (bool ticks : {false, true}) {
                        GoldenRun run;
                        run.input = input.get();
                        run.settings.smoothing = smoothing;
                        run.settings.zoom = zoom;
                        run.ticks = ticks;
                        run.label = LabelOf(run, "");
                        runs.push_back(run);
                    }
                }
            }
        }

        // Stabilization switched off and on, at every smoothing and both host styles.
        for (int smoothing = 1; smoothing <= 2; smoothing++) {
            for (bool ticks : {false, true}) {
                GoldenRun run;
                run.input = inputs[4].get();
                run.settings.smoothing = smoothing;
                run.settings.zoom = 1.2f;
                run.ticks = ticks;
                run.stabilizeOff = 200;
                run.stabilizeOn = 260;
                run.label = LabelOf(run, " stabilize off 200-260");
                runs.push_back(run);
            }
        }

        // Strength 0, nothing smoothed: on queued_late_frames, whose ticks show an older image standing in,
        // and on edge_test+heartbeat, whose fast turns reach the image's edges. At every smoothing and both
        // host styles.
        for (int index : {0, 4}) {
            for (int smoothing = 1; smoothing <= 2; smoothing++) {
                for (bool ticks : {false, true}) {
                    GoldenRun run;
                    run.input = inputs[index].get();
                    run.settings.smoothing = smoothing;
                    run.settings.zoom = 1.2f;
                    run.settings.strength = 0;
                    run.ticks = ticks;
                    run.label = LabelOf(run, " strength 0");
                    runs.push_back(run);
                }
            }
        }

        return runs;
    }

    std::string GoldenOutput(const GoldenRun& run) {
        HostRun host;
        host.input = run.input;
        host.settings = run.settings;
        host.config = ConfigFor(run.settings);  // as the hosts build it
        host.ticks = run.ticks;
        host.tickHz = 60;
        host.stabilizeOff = run.stabilizeOff, host.stabilizeOn = run.stabilizeOn;
        std::string out;
        RunHost(host, [&](const HostOutput& o) { Write(&out, o.index, o.warp, *o.pipeline); });
        return out;
    }

    void RunGolden(const GoldenRun& run, FILE* out) {
        fprintf(out, "# %s\n", run.label.c_str());
        fputs(GoldenOutput(run).c_str(), out);
    }

}
