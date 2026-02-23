#!/bin/bash
# Audio Censor OBS Plugin - macOS package script
# Copyright (C) 2025 Audio Censor Plugin Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Usage: ./package.sh [build_dir]
# Build dir defaults to ../../build. Creates a .pkg or copies to a folder for DMG.

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="${1:-$SCRIPT_DIR/../../build}"
PLUGIN_NAME="audio-censor-plugin"
DEST="$HOME/Library/Application Support/obs-studio/plugins/$PLUGIN_NAME"

echo "Build dir: $BUILD_DIR"
echo "Destination: $DEST"

mkdir -p "$DEST/bin"
mkdir -p "$DEST/data"

# Copy plugin binary (macOS may use .so or .dylib)
if [ -f "$BUILD_DIR/lib${PLUGIN_NAME}.dylib" ]; then
  cp "$BUILD_DIR/lib${PLUGIN_NAME}.dylib" "$DEST/bin/"
elif [ -f "$BUILD_DIR/${PLUGIN_NAME}.dylib" ]; then
  cp "$BUILD_DIR/${PLUGIN_NAME}.dylib" "$DEST/bin/"
else
  echo "Error: plugin library not found in $BUILD_DIR"
  exit 1
fi

cp "$SCRIPT_DIR/../../data/beep_default.wav" "$DEST/data/"
cp "$SCRIPT_DIR/../../data/banlist_twitch.txt" "$DEST/data/"
cp "$SCRIPT_DIR/../../README.md" "$DEST/"
cp "$SCRIPT_DIR/../../LICENSE" "$DEST/"

echo "Installed to: $DEST"
echo "Restart OBS to load the plugin."
echo ""
echo "To create a .pkg (optional):"
echo "  pkgbuild --root \"$DEST\" --identifier com.obs.audio-censor --version 1.0.0 AudioCensorPlugin.pkg"
