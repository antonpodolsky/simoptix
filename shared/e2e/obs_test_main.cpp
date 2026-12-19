// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The main function of the tests that run OBS: the local files test, the auto sync test, the performance
// overlay test and the coach test.
#include <gtest/gtest.h>

#include <cstdio>

#include "shared/e2e/child_processes.h"

int wmain(int argc, wchar_t** argv) {
    testing::InitGoogleTest(&argc, argv);

    if (!GTEST_FLAG_GET(list_tests) && !EndChildrenWithThisProcess()) {
        printf("warning: a run stopped midway may leave OBS or the fake game running\n");
    }

    return RUN_ALL_TESTS();
}
