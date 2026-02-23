# FindOBS.cmake - Find OBS Studio libobs and headers
#
# Copyright (C) 2025 Audio Censor Plugin Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Variables (can be set by user):
#   OBS_BUILD_DIR - root of OBS source build directory
#   OBS_INCLUDE_DIR - override include path
#   OBS_LIBRARY - override library path
#
# Sets: OBS_FOUND, OBS_INCLUDE_DIR, OBS_LIBRARY
# Creates target OBS::libobs

include(FindPackageHandleStandardArgs)

find_path(OBS_INCLUDE_DIR
    NAMES obs.h
    HINTS
        ${OBS_BUILD_DIR}
        ENV OBS_BUILD_DIR
    PATH_SUFFIXES libobs libobs/include include/obs
    PATHS /usr/include /usr/local/include
)

find_library(OBS_LIBRARY
    NAMES obs
    HINTS
        ${OBS_BUILD_DIR}
        ENV OBS_BUILD_DIR
    PATH_SUFFIXES lib build/lib libobs build/libobs
    PATHS /usr/lib /usr/lib/x86_64-linux-gnu /usr/local/lib
)

find_package_handle_standard_args(OBS
    REQUIRED_VARS OBS_LIBRARY OBS_INCLUDE_DIR
)

if(OBS_FOUND AND NOT TARGET OBS::libobs)
    add_library(OBS::libobs UNKNOWN IMPORTED)
    set_target_properties(OBS::libobs PROPERTIES
        IMPORTED_LOCATION "${OBS_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${OBS_INCLUDE_DIR}"
    )
endif()
