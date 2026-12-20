// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The lines of a log, as the tests of both plugins look through them. Knows nothing about what the lines
// mean.
#pragma once

#include <sstream>
#include <string>
#include <vector>

inline bool StartsWith(const std::string& line, const std::string& start) {
    return line.compare(0, start.size(), start) == 0;
}

// The lines of `log`, without their ends.
inline std::vector<std::string> LinesOf(const std::string& log) {
    std::vector<std::string> lines;
    std::istringstream in(log);
    std::string line;

    while (std::getline(in, line)) {
        while (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        lines.push_back(line);
    }

    return lines;
}
