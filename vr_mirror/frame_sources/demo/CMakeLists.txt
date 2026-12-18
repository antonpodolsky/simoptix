# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# The demo frame source's .cpp files, as a source list for the hosts (demo_frame_source). Each host
# compiles them with its own options.

add_library(demo_frame_source INTERFACE)

target_sources(
    demo_frame_source
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/recorded_lap.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/demo_source.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/demo_video.cpp"
)
