// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "replays.h"

#include <cctype>

#include "runner_options.h"

namespace {

    fs::path ReplayFolder() {
        return Root() / "e2e" / "replay";
    }

    double LastArrival(const fs::path& replay) {
        double last = 0;
        std::ifstream file(replay);
        std::string line;

        while (std::getline(file, line)) {
            long long serial = 0;
            double arrival = 0;

            if (sscanf_s(line.c_str(), "F,%lld,%lf", &serial, &arrival) == 2) {
                last = std::max(last, arrival);
            }
        }

        return last;
    }

}

std::vector<std::string> ReplayNames() {
    std::vector<std::string> names;
    std::error_code ec;

    for (const fs::directory_entry& entry : fs::directory_iterator(ReplayFolder(), ec)) {
        if (entry.path().extension() == ".csv") {
            names.push_back(entry.path().stem().string());
        }
    }

    if (ec) {  // to stderr: CTest reads the list of the tests from stdout
        fprintf(stderr, "the replays were not read: %s\n", ec.message().c_str());
    }

    return names;
}

std::string ReplayTestName(const std::string& name) {
    std::string testName = name;

    for (char& letter : testName) {
        if (!std::isalnum(static_cast<unsigned char>(letter))) {
            letter = '_';
        }
    }

    return testName;
}

Scenario ReplayScenario(const std::string& name) {
    const fs::path replay = ReplayFolder() / (name + ".csv");

    Scenario sc;
    sc.name = "replay_" + name;
    sc.motion = "still";
    sc.fake["replay"] = replay.string();

    // The game's real images, as the slot check saw them: the replay's thumbnails, rebuilt
    // from the session's recording. The fake shows them where the mirror app makes its thumbnails,
    // which covers nearly all of the window (u 0.2-0.8, v 0.25-0.85 of the eye; the window shows
    // about u 0.17-0.83, v 0.28-0.72), so the view is judged by poses (exact here), not read on
    // screen, and black borders aren't checked (the real image's dark pixels hold no direction
    // code; the corners read 85-100% "black"). black_borders covers them.
    sc.fake["thumbs"] = (ReplayFolder() / (name + ".thumbs.png")).string();
    sc.viewOnScreen = false;
    sc.borderPatches = 0;

    // Capture until shortly before the replay's last frame (the mirror app starts and settles first).
    sc.seconds = std::max(3.0, LastArrival(replay) - 2.5);

    return sc;
}
