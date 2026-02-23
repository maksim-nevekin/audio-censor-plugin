# FindVosk.cmake - Find Vosk speech recognition library
#
# Copyright (C) 2025 Audio Censor Plugin Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Sets:
#   VOSK_FOUND
#   VOSK_INCLUDE_DIR
#   VOSK_LIBRARY
#   VOSK_LIBRARIES (for compatibility)

include(FindPackageHandleStandardArgs)

find_path(VOSK_INCLUDE_DIR
    NAMES vosk_api.h
    HINTS
        ENV VOSK_ROOT
        ENV VOSK_DIR
    PATH_SUFFIXES include include/vosk
)

find_library(VOSK_LIBRARY
    NAMES vosk
    HINTS
        ENV VOSK_ROOT
        ENV VOSK_DIR
    PATH_SUFFIXES lib lib64 lib/x86_64-linux-gnu
)

if(VOSK_LIBRARY)
    set(VOSK_LIBRARIES ${VOSK_LIBRARY})
endif()

find_package_handle_standard_args(Vosk
    REQUIRED_VARS VOSK_LIBRARY VOSK_INCLUDE_DIR
)

if(VOSK_FOUND AND NOT TARGET Vosk::Vosk)
    add_library(Vosk::Vosk UNKNOWN IMPORTED)
    set_target_properties(Vosk::Vosk PROPERTIES
        IMPORTED_LOCATION "${VOSK_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${VOSK_INCLUDE_DIR}"
    )
endif()
