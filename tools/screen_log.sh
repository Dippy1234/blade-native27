#!/bin/bash
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld    # quiets "open() failed due to 2"
# What the screen driver said since start-up, for finding picture faults. Copies only the screen driver's own lines out of
# the kernel's boot log (rootprobe/darwin27/boot_log.inc), which only root can read; changes nothing.
#   sudo bash tools/screen_log.sh
[ "$(id -u)" -eq 0 ] || { echo "Run it with sudo"; exit 1; }
log="${BLADE_LOG:-/private/var/db/blade-boot.log}"
out="${BLADE_OUT:-$(cd "$(dirname "$0")/.." && pwd)/build/screen-log.txt}"
[ -r "$log" ] || { echo "ERROR: the driver's log is not there ($log)"; exit 1; }
LC_ALL=C grep -aE 'blade-gpu: |blade-video: |xnudisplaypipe:|XnuDisplay:|xnucpumetal:|blade-gpu-holds|blade-pipe:|blade-beat|blade-supply:|blade-flip:|blade-backlight:|Blade Native 27: (screen|input|lid)|blade-lid:|blade-picture:|blade-pointer:|blade-wsaa:|blade-color:' "$log" > "$out"
[ -z "$SUDO_USER" ] || chown "$SUDO_USER" "$out"
n=$(wc -l < "$out" | tr -d ' ')
[ "$n" -gt 0 ] || { echo "ERROR: no screen lines in the log"; exit 1; }
echo "DONE: $n lines saved"
