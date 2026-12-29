#!/bin/bash
# Builds the Audio Unit and VST3 on a Mac and installs them for the current user.
# Needs Xcode (or its command line tools) and CMake: https://cmake.org/download or "brew install cmake"
set -e
cd "$(dirname "$0")"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Esco_All --parallel
PLUGINS="$HOME/Library/Audio/Plug-Ins"
OUT="build/Esco_artefacts/Release"
mkdir -p "$PLUGINS/Components" "$PLUGINS/VST3"
ditto "$OUT/AU/wavRely Esco.component" "$PLUGINS/Components/wavRely Esco.component"
ditto "$OUT/VST3/wavRely Esco.vst3" "$PLUGINS/VST3/wavRely Esco.vst3"
codesign --force --deep --sign - "$PLUGINS/Components/wavRely Esco.component" "$PLUGINS/VST3/wavRely Esco.vst3"
killall -9 AudioComponentRegistrar 2>/dev/null || true
echo "Installed. Restart your DAW and rescan plugins."
