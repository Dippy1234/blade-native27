#!/bin/bash
# Starts Spotlight's helper ONCE with the method Apple's Intel files lack (spotlight/missing.m). Nothing is installed; gone after its next start.
# sudo bash tools/try_spotlight.sh
set -euo pipefail
[ "$(id -u)" = 0 ] && [ -n "${SUDO_UID:-}" ] || { echo "run it with sudo"; exit 1; }
lib="$(cd "$(dirname "$0")/.." && pwd)/build/spot/missing.dylib"; [ -s "$lib" ] || { echo "STOPPED: $lib is missing"; exit 1; }
job="gui/$SUDO_UID/com.apple.corespotlightd"
launchctl debug "$job" --environment "DYLD_INSERT_LIBRARIES=$lib"
launchctl kickstart "$job" >/dev/null 2>&1 & k=$!
sleep 8; kill $k 2>/dev/null || true
p=$(pgrep -u "$SUDO_UID" -x corespotlightd | head -1 || true)
[ -n "$p" ] || { echo "The helper did not start. Nothing was changed."; exit 1; }
if vmmap "$p" 2>/dev/null | grep -c missing.dylib >/dev/null; then echo "Ready. Now search for something with Spotlight."; else echo "The helper runs, but without the addition. Nothing was changed."; fi
