#!/bin/bash
# What sleep this laptop can do. Tells macOS once that somebody is here, which should wake the screen in macOS's own books; if that works, puts the
# screen to sleep for 10 seconds and wakes it again by itself. Nothing is installed or saved; a restart undoes it. About 45 seconds.
#   sudo bash tools/wake_test.sh          Result: build/wake-test.txt
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld
cd "$(dirname "$0")/.." || exit 1
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
out=build/wake-test.txt; log="${BLADE_LOG:-/private/var/db/blade-boot.log}"
state() { ioreg -l -w0 -r -c "$1" 2>/dev/null </dev/null | grep -m1 -o '"CurrentPowerState"=[0-9]*' | grep -o '[0-9]*$'; }
look() { { echo "== $1 $(date +%T)"
  for c in IODisplayWrangler XnuAppleIntelFramebuffer AppleBacklightDisplay; do echo "$c $(state $c)"; done
  LC_ALL=C grep -a 'blade-wsaa:' "$log" | tail -8; } >> "$out"; sync; }
{ echo "== firmware"; LC_ALL=C grep -aiE 'sleep states|system sleep refused|ACPI.*S[0345]|FADT|hibernat' "$log" | sort | uniq -c | sort -rn | head -12 | cut -c1-200
  ioreg -l -w0 2>/dev/null </dev/null | grep -oiE '"(IOSleepSupported|AppleClamshellState|AppleClamshellCausesSleep)" = [A-Za-z]+|PNP0C0D|PNP0D80|INT33A1' | sort | uniq -c; } > "$out"; sync
look before
caffeinate -u -d -t 12 & c=$!
sleep 4; look "somebody is here, after 4 s"
on=$(state IODisplayWrangler)
wait $c; sleep 1; look afterwards
if [ "${on:-0}" -ge 3 ]; then
  echo "The screen may go dark now. It comes back by itself after 10 seconds."; sleep 3
  pmset displaysleepnow; sleep 5; look "screen asleep"; sleep 5
  caffeinate -u -d -t 6; look "screen awake again"
else echo "macOS still holds the screen for asleep: the second part is left out" | tee -a "$out"; fi
{ echo "== refusals"; LC_ALL=C grep -a 'system sleep refused' "$log" | tail -4 | cut -c1-160; } >> "$out"
[ -z "$SUDO_USER" ] || chown "$SUDO_USER" "$out"; sync
echo "DONE, tell Claude: done"
