// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "coach_reports.h"

void CoachReports::StartAt(double t) {
    start_ = t;
    hasPassCount_ = false;
}

CoachReport CoachReports::Read(double t, unsigned session, const CornerData& corner) {
    const ZonePass& pass = corner.pass;
    CoachReport report;

    // The corner's number can go back: when the analysis drops an unfinished corner, the one before it is
    // the newest again. The numbers start again in each driving session.
    const bool reported = session == closedSession_ && corner.corner == closedCorner_;
    report.cornerClosed = corner.closed && !reported;

    if (report.cornerClosed) {
        closedSession_ = session;
        closedCorner_ = corner.corner;
    }

    // A count of 0 is a new driving session, with no pass yet.
    const bool changed = hasPassCount_ && pass.count != passCount_ && pass.count > 0;
    hasPassCount_ = true;
    passCount_ = pass.count;
    report.passEnded = changed && t >= start_;

    if (report.passEnded) {
        lastPass_ = pass;
        lastPassEnd_ = t;
    }

    const bool endedInLastPass = corner.ended && corner.end > lastPassEnd_ - lastPass_.time
                                 && corner.end <= lastPassEnd_;
    report.passHasCorner = report.passEnded && endedInLastPass;

    if (endedInLastPass) {
        pass_ = lastPass_;
        passCornerEnd_ = corner.end;
    }

    // A lift can make an ended corner go on. Then the corner has no end, and gets a new one later.
    hasPass_ = corner.ended && corner.end == passCornerEnd_;

    return report;
}
