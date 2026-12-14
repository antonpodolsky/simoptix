# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# The Pimax frame source's .cpp files, as a source list for the hosts (pimax_frame_source). Each host
# compiles them with its own options. The layout check is in check\.

add_library(pimax_frame_source INTERFACE)

target_sources(
    pimax_frame_source
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/pimax_source.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/pvr_session.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/pvr_mirror.cpp"
)
