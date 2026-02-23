#!/bin/bash
# Build plugin and create release archive.
# Requires: cmake, make, libobs-dev, Qt5 or Qt6 (qtbase5-dev or qt6-base-dev), zip (optional).
set -e
cd "$(dirname "$0")/.."
ROOT="$PWD"
BUILD="${BUILD:-$ROOT/build}"
RELEASE="${RELEASE:-$ROOT/release}"

echo "=== Configuring ==="
mkdir -p "$BUILD"
cd "$BUILD"
set +e
cmake .. -DCMAKE_BUILD_TYPE=Release 2>&1 | tee /tmp/cmake.log
CMK=${PIPESTATUS[0]}
set -e
if [ "$CMK" -ne 0 ]; then
    if grep -q "Qt not found" /tmp/cmake.log; then
        echo ""
        echo ">>> Install Qt: sudo apt install -y qtbase5-dev"
        exit 1
    fi
    if grep -q "Could NOT find OBS" /tmp/cmake.log; then
        echo ""
        echo ">>> Install OBS dev: sudo apt install -y libobs-dev"
        exit 1
    fi
    echo "CMake failed. See output above."
    exit 1
fi

echo "=== Building ==="
make -j"$(nproc 2>/dev/null || echo 4)"

echo "=== Preparing release ==="
mkdir -p "$RELEASE/bin" "$RELEASE/data"
SO="libaudio-censor-plugin.so"
DLL="audio-censor-plugin.dll"
DYLIB="libaudio-censor-plugin.dylib"
if [ -f "$BUILD/$SO" ]; then
    cp "$BUILD/$SO" "$RELEASE/bin/"
elif [ -f "$BUILD/$DLL" ]; then
    cp "$BUILD/$DLL" "$RELEASE/bin/"
elif [ -f "$BUILD/$DYLIB" ]; then
    cp "$BUILD/$DYLIB" "$RELEASE/bin/"
else
    echo "No plugin binary found in $BUILD"
    exit 1
fi
cp "$ROOT/data/beep_default.wav" "$ROOT/data/banlist_twitch.txt" "$RELEASE/data/"
cp "$ROOT/README.md" "$RELEASE/README.txt"
cp "$ROOT/LICENSE" "$ROOT/INSTALL.txt" "$RELEASE/"

echo "=== Creating archive ==="
cd "$RELEASE"
if command -v zip >/dev/null 2>&1; then
    zip -r "$ROOT/AudioCensor-Plugin-1.0.0.zip" bin data README.txt LICENSE INSTALL.txt
    echo "Created $ROOT/AudioCensor-Plugin-1.0.0.zip"
else
    echo "zip not found. Install with: sudo apt install -y zip"
    echo "Release files are in $RELEASE/"
fi
