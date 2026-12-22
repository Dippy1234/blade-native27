#!/bin/bash
# Saves one minute of macOS's log, to see why mediaremoted and trustd keep a processor core busy. Changes nothing. Result: build/loop.logarchive
#   sudo bash tools/look_loop.sh      (while a video is playing)
cd "$(dirname "$0")/.." || exit 1
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
out=build/loop.logarchive; rm -rf "$out"
/usr/bin/log collect --last 1m --output "$PWD/$out" >/dev/null 2>&1 || { echo "STOPPED: the log could not be saved"; exit 1; }
chown -R "${SUDO_USER:?}" "$out"; sync; du -sh "$out" | cut -f1; echo "DONE, tell Claude: done"
