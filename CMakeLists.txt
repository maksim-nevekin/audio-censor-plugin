# Audio Censor OBS Plugin
# Copyright (C) 2025 Audio Censor Plugin Contributors
# SPDX-License-Identifier: GPL-2.0-or-later

cmake_minimum_required(VERSION 3.16)

project(audio-censor-plugin LANGUAGES CXX VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(PLUGIN_SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src)
set(PLUGIN_DATA_DIR ${CMAKE_CURRENT_SOURCE_DIR}/data)
set(PLUGIN_RESOURCES_DIR ${CMAKE_CURRENT_SOURCE_DIR}/resources)

list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)

# OBS
find_package(OBS REQUIRED)

# Qt: try Qt6 first, then Qt5 (typical on Linux with OBS)
set(QT_FOUND FALSE)
find_package(Qt6 COMPONENTS Widgets QUIET)
if(Qt6_FOUND)
    set(QT_FOUND TRUE)
    set(QT_TARGET Qt6::Widgets)
endif()
if(NOT QT_FOUND)
    find_package(Qt5 COMPONENTS Widgets QUIET)
    if(Qt5_FOUND)
        set(QT_FOUND TRUE)
        set(QT_TARGET Qt5::Widgets)
    endif()
endif()
if(NOT QT_FOUND)
    message(FATAL_ERROR "Qt not found. Install qt6-base-dev or qtbase5-dev.")
endif()
message(STATUS "Using Qt: ${QT_TARGET}")

# Vosk (optional for build; plugin works without model at runtime)
find_package(Vosk QUIET)
if(VOSK_FOUND)
    set(VOSK_STUB_SOURCES "")
else()
    message(STATUS "Vosk not found. Building with stub (set VOSK_ROOT to link real Vosk).")
    set(VOSK_STUB_SOURCES ${PLUGIN_SRC_DIR}/vosk_stub.c)
    set(VOSK_DEFINITIONS AUDIO_CENSOR_NO_VOSK)
    set(VOSK_INCLUDE_DIR "${PLUGIN_SRC_DIR}")  # for vosk_stub.h
endif()

set(AUDIO_CENSOR_SOURCES
    ${PLUGIN_SRC_DIR}/main.cpp
    ${PLUGIN_SRC_DIR}/audio-censor-filter.cpp
    ${PLUGIN_SRC_DIR}/speech-recognizer.cpp
    ${PLUGIN_SRC_DIR}/word-list-manager.cpp
    ${PLUGIN_SRC_DIR}/settings-dialog.cpp
    ${VOSK_STUB_SOURCES}
)

set(AUDIO_CENSOR_HEADERS
    ${PLUGIN_SRC_DIR}/audio-censor-filter.h
    ${PLUGIN_SRC_DIR}/speech-recognizer.h
    ${PLUGIN_SRC_DIR}/word-list-manager.h
    ${PLUGIN_SRC_DIR}/settings-dialog.h
    ${PLUGIN_SRC_DIR}/version.h
)

if(WIN32)
    add_library(audio-censor-plugin MODULE ${AUDIO_CENSOR_SOURCES} ${AUDIO_CENSOR_HEADERS})
else()
    add_library(audio-censor-plugin SHARED ${AUDIO_CENSOR_SOURCES} ${AUDIO_CENSOR_HEADERS})
endif()

target_include_directories(audio-censor-plugin PRIVATE
    ${PLUGIN_SRC_DIR}
    $<$<BOOL:${VOSK_INCLUDE_DIR}>:${VOSK_INCLUDE_DIR}>
)
target_compile_definitions(audio-censor-plugin PRIVATE
    AUDIO_CENSOR_DATA_DIR="${PLUGIN_DATA_DIR}"
    $<$<BOOL:${VOSK_DEFINITIONS}>:${VOSK_DEFINITIONS}>
)

target_link_libraries(audio-censor-plugin PRIVATE
    OBS::libobs
    ${QT_TARGET}
    $<$<TARGET_EXISTS:Vosk::Vosk>:Vosk::Vosk>
)

if(MSVC)
    target_compile_options(audio-censor-plugin PRIVATE /W4 /permissive-)
else()
    target_compile_options(audio-censor-plugin PRIVATE -Wall -Wextra -Wpedantic)
endif()


# Install plugin binary
if(WIN32)
    install(TARGETS audio-censor-plugin
        RUNTIME DESTINATION obs-plugins
        LIBRARY DESTINATION obs-plugins
    )
elseif(APPLE)
    install(TARGETS audio-censor-plugin
        LIBRARY DESTINATION obs-plugins
    )
else()
    # Linux: support both system and user install
    install(TARGETS audio-censor-plugin
        LIBRARY DESTINATION obs-plugins
    )
endif()

# Install data (beep, banlist, etc.)
install(DIRECTORY ${PLUGIN_DATA_DIR}/
    DESTINATION share/obs/obs-plugins/audio-censor-plugin
    FILES_MATCHING PATTERN "*"
)

# Optional: install icon for Linux .desktop / packaging
if(EXISTS ${PLUGIN_RESOURCES_DIR}/icon.png)
    install(FILES ${PLUGIN_RESOURCES_DIR}/icon.png
        DESTINATION share/obs/obs-plugins/audio-censor-plugin
    )
endif()
