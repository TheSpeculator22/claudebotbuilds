#!/bin/bash
# Builds Kinetic Panner on macOS, installs it for Logic, and runs Apple's AU validation.
# Usage: open Terminal, cd into this folder, run:  bash build-mac.sh
set -euo pipefail
cd "$(dirname "$0")"

if ! xcode-select -p >/dev/null 2>&1; then
    echo "Apple's Command Line Tools are needed. A window will appear: click Install,"
    echo "wait for it to finish, then run this script again."
    xcode-select --install || true
    exit 1
fi

CMAKE=cmake
CTEST=ctest
if ! command -v cmake >/dev/null 2>&1; then
    echo "Installing CMake (user-local, via pip)..."
    python3 -m pip install --user --quiet cmake
    CMAKE="$(python3 -m site --user-base)/bin/cmake"
    CTEST="$(python3 -m site --user-base)/bin/ctest"
fi

"$CMAKE" -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="$(uname -m)"
"$CMAKE" --build build --config Release --parallel
"$CTEST" --test-dir build -C Release --output-on-failure

# Make macOS rescan Audio Units, then validate the way Logic does.
killall -9 AudioComponentRegistrar 2>/dev/null || true
echo
echo "Running Apple's AU validation..."
auval -v aufx Kpan Audt | tail -n 5

echo
echo "Done. Installed to ~/Library/Audio/Plug-Ins/Components/Kinetic Panner.component"
echo "In Logic: Audio FX slot > Audio Units > Audio Tools > Kinetic Panner."
echo "If it doesn't show, open Logic > Settings > Plug-in Manager and click Reset & Rescan Selection."
