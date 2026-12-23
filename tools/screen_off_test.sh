#!/bin/bash
# Puts the screen to sleep once, to see that it goes dark and that a key or a touch wakes it. If nobody wakes it, it wakes by itself after 40 seconds.
#   sudo bash tools/screen_off_test.sh        Result: build/screen-off-test.txt. Nothing is saved or installed.
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld
cd "$(dirname "$0")/.." || exit 1
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
out=build/screen-off-test.txt; log="${BLADE_LOG:-/private/var/db/blade-boot.log}"
state() { ioreg -l -w0 -r -c IODisplayWrangler 2>/dev/null </dev/null | grep -m1 -o '"CurrentPowerState"=[0-9]*' | grep -o '[0-9]*$'; }
said() { LC_ALL=C grep -aE 'blade-backlight: (ready|screen)|Blade Native 27: (screen|input)' "$log" | tail -"$1" | cut -c1-200; }
# The kernel's own line about input is only in macOS's log, not in the start-up log file: ask the screen's power for its count instead.
input() { ioreg -l -w0 -r -c IODisplayWrangler 2>/dev/null </dev/null | grep -m1 -o '"ActivityTickles"=[0-9]*' | grep -o '[0-9]*$'; }
[ "$(input)" -ge 5 ] 2>/dev/null || { echo "STOPPED: only $(input) key presses or touches have reached the screen's power since the start. Type a little and try again; if it stays so, tell Claude."; exit 1; }
# If this script is stopped halfway, the light still comes back.
( sleep 50; caffeinate -u -t 2 ) </dev/null >/dev/null 2>&1 &
{ echo "== $(date '+%F %T') before: $(state), input seen $(input) times"; said 4; } > "$out"; sync
echo "In 5 seconds the screen goes dark. Count to five, then press a key."
sleep 5; pmset displaysleepnow; at=$SECONDS; sleep 2
echo "asleep: $(state)" >> "$out"; how="a key or a touch"
while [ "$(state)" -lt 4 ]; do
  if [ $((SECONDS - at)) -ge 40 ]; then how="itself (nobody or nothing woke it)"; caffeinate -u -t 2; break; fi
  sleep 0.5
done
{ echo "woken after $((SECONDS - at)) s by $how: $(state), input seen $(input) times"; said 8; } >> "$out"
[ -z "$SUDO_USER" ] || chown "$SUDO_USER" "$out"; sync
tail -n +1 "$out" | grep woken; echo "DONE, tell Claude: done"
