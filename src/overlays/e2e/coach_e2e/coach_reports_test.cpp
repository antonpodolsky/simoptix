// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The part of the coach scripts test that checks what the Coach Overlay reports
// (src\overlays\coach\coach_reports.h) in cases that the corner scripts don't have. Each test makes the
// corner data itself.
#include <gtest/gtest.h>

#include "overlays/coach/coach_reports.h"

namespace {

    constexpr float kPassS = 7;  // seconds through a zone

    // The corner `number`, which goes on: it has no end yet. `passCount`: the zone passes so far.
    CornerData OpenCorner(unsigned number, unsigned passCount) {
        CornerData corner = {};
        corner.corner = number;
        corner.pass.count = passCount;
        corner.pass.time = kPassS;

        return corner;
    }

    // The corner `number`, which ended at the moment `end`, and whose verdict is final.
    CornerData ClosedCorner(unsigned number, double end, unsigned passCount) {
        CornerData corner = OpenCorner(number, passCount);
        corner.ended = true;
        corner.closed = true;
        corner.end = end;

        return corner;
    }

    TEST(CoachReportsTest, ShouldReportCornerOnce_WhenReadAgainAfterDemo) {
        CoachReports reports;
        const CornerData corner = ClosedCorner(5, 8, 1);

        EXPECT_TRUE(reports.Read(10, 1, corner).cornerClosed);
        reports.StartAt(20);
        EXPECT_FALSE(reports.Read(20, 1, corner).cornerClosed);
    }

    TEST(CoachReportsTest, ShouldReportCornerOnce_WhenNextCornerIsDropped) {
        CoachReports reports;
        EXPECT_TRUE(reports.Read(10, 1, ClosedCorner(4, 8, 1)).cornerClosed);
        EXPECT_FALSE(reports.Read(15, 1, OpenCorner(5, 1)).cornerClosed);

        EXPECT_FALSE(reports.Read(20, 1, ClosedCorner(4, 8, 1)).cornerClosed);
    }

    TEST(CoachReportsTest, ShouldReportCorner_WhenNewSessionHasSameNumber) {
        CoachReports reports;
        EXPECT_TRUE(reports.Read(10, 1, ClosedCorner(5, 8, 1)).cornerClosed);

        EXPECT_TRUE(reports.Read(100, 2, ClosedCorner(5, 98, 1)).cornerClosed);
    }

    TEST(CoachReportsTest, ShouldReportOnlyPassAfterShownMoment_WhenShownAgain) {
        CoachReports reports;
        (void)reports.Read(5, 1, OpenCorner(5, 0));

        // With an output delay, OBS shows the overlay again at a moment of the game that is before now.
        reports.StartAt(19.5);
        (void)reports.Read(9, 1, OpenCorner(5, 0));
        EXPECT_FALSE(reports.Read(10, 1, ClosedCorner(5, 8, 1)).passEnded);

        const CoachReport next = reports.Read(19.6, 1, ClosedCorner(6, 18, 2));
        EXPECT_TRUE(next.passEnded);
        EXPECT_TRUE(next.passHasCorner);
    }

    TEST(CoachReportsTest, ShouldForgetPass_WhenSessionRestartsWhileHidden) {
        CoachReports reports;
        (void)reports.Read(5, 1, OpenCorner(5, 0));  // before the pass, so that the pass is new
        (void)reports.Read(10, 1, ClosedCorner(5, 8, 1));
        ASSERT_NE(reports.VerdictPass(), nullptr);

        reports.StartAt(100);
        (void)reports.Read(100, 2, ClosedCorner(5, 88, 1));

        EXPECT_EQ(reports.VerdictPass(), nullptr);
    }

    TEST(CoachReportsTest, ShouldHavePass_WhenCornerEndIsKnownAfterZone) {
        CoachReports reports;
        (void)reports.Read(5, 1, OpenCorner(5, 0));
        EXPECT_FALSE(reports.Read(10, 1, OpenCorner(5, 1)).passHasCorner);
        ASSERT_EQ(reports.VerdictPass(), nullptr);

        // The corner ended in the zone, at 9.6 s.
        EXPECT_FALSE(reports.Read(10.2, 1, ClosedCorner(5, 9.6, 1)).passEnded);

        EXPECT_NE(reports.VerdictPass(), nullptr);
    }

    TEST(CoachReportsTest, ShouldForgetPass_WhenCornerGoesOnAfterZone) {
        CoachReports reports;
        (void)reports.Read(5, 1, OpenCorner(5, 0));
        (void)reports.Read(10, 1, ClosedCorner(5, 8, 1));
        ASSERT_NE(reports.VerdictPass(), nullptr);

        // A lift makes the corner go on, and it ends again in the next zone.
        (void)reports.Read(11, 1, OpenCorner(5, 1));
        EXPECT_EQ(reports.VerdictPass(), nullptr);
        (void)reports.Read(15, 1, ClosedCorner(5, 14, 1));
        EXPECT_EQ(reports.VerdictPass(), nullptr);
    }

}
