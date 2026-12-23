#!/bin/bash
# Why the screen process (WindowServer) works so hard at the size that is on now. Only looks; about 15 seconds.
#   sudo bash tools/look_speed.sh        Results: build/speed-sample.txt, build/speed-log.txt
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld    # quiets "open() failed due to 2"
cd "$(dirname "$0")/.." || exit 1
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
w="$(pgrep -x WindowServer | head -1)"; log="${BLADE_LOG:-/private/var/db/blade-boot.log}"
[ -n "$w" ] && [ -r "$log" ] || { echo "STOPPED: the screen process or the driver's log is missing"; exit 1; }
echo "Please do not touch anything for 15 seconds."
{ build/tools-bin/screen-mode | head -1
  echo "== states"; LC_ALL=C grep -a 'blade-wsaa:' "$log" | tail -40
  echo "== last lines"; LC_ALL=C grep -aE 'blade-pipe:|blade-flip:|blade-beat|BladeScreenSize|blade-color:' "$log" | tail -60; } > build/speed-log.txt 2>&1
sample "$w" 4 2 -mayDie -file build/speed-sample.txt >/dev/null 2>&1
[ -z "$SUDO_USER" ] || chown "$SUDO_USER" build/speed-log.txt build/speed-sample.txt
[ -s build/speed-sample.txt ] || { echo "STOPPED: no recording was made"; exit 1; }
echo "DONE, tell Claude: done"
