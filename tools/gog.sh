#!/bin/bash
# Starts the Intel version of GOG Galaxy without OpenGL (macOS runs that on the processor here: slow, and parts of the window stay empty).
lib="$(cd "$(dirname "$0")/.." && pwd)/build/gog/gl/nogl.dylib"; app="/Applications/GOG Galaxy.app/Contents/MacOS/GOG Galaxy"
[ -s "$lib" ] && [ -x "$app" ] || { echo "STOPPED: GOG Galaxy or our small library is missing"; exit 1; }
pgrep -xq "GOG Galaxy" && { echo "GOG Galaxy is open already. Quit it first."; exit 1; }
DYLD_INSERT_LIBRARIES="$lib" nohup "$app" >/dev/null 2>&1 &
echo "GOG Galaxy is starting."
