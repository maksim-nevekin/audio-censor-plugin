# Installer helper for Linux packaging
# Copyright (C) 2025 Audio Censor Plugin Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# This file can be used as a sub-project or referenced for install paths.
# Standard locations:
#   System: /usr/lib/obs-plugins/  (or /usr/lib/x86_64-linux-gnu/obs-plugins/)
#   User:   ~/.config/obs-studio/plugins/
#
# From project root, after building:
#   cd build && make install
# will use the main CMakeLists.txt install() rules.
#
# For a dedicated install prefix (e.g. user local):
#   cmake .. -DCMAKE_INSTALL_PREFIX=$HOME/.local
#   make install

cmake_minimum_required(VERSION 3.16)
project(audio-censor-install NONE)

# No build; document install only
message(STATUS "Linux install: use 'make install' from the main build directory.")
message(STATUS "  System: sudo make install  -> typically /usr/local/lib/obs-plugins")
message(STATUS "  User:   cmake .. -DCMAKE_INSTALL_PREFIX=\$HOME/.local && make install")
