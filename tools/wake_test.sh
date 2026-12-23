#!/bin/bash
# Tells macOS once that somebody is here, which should wake the screen in its own books, and looks whether the changing-over state ends then.
# Nothing is installed or saved; a restart undoes it. About 25 seconds.    sudo bash tools/wake_test.sh     Result: build/wake-test.txt
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld
cd "$(dirname "$0")/.." || exit 1
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
out=build/wake-test.txt; log="${BLADE_LOG:-/private/var/db/blade-boot.log}"
look() { echo "== $1 $(date +%T)"
  for c in IODisplayWrangler XnuAppleIntelFramebuffer; do echo "$c $(ioreg -l -w0 -r -c $c | grep -m1 -o '"CurrentPowerState"=[0-9]*')"; done
  LC_ALL=C grep -a 'blade-wsaa:' "$log" | tail -8; }
look before > "$out"; sync
caffeinate -u -d -t 20 & c=$!
sleep 4; look "after 4 s" >> "$out"; sync
sleep 12; look "after 16 s" >> "$out"
wait $c; sleep 2; look "afterwards" >> "$out"
[ -z "$SUDO_USER" ] || chown "$SUDO_USER" "$out"; sync
cat "$out"; echo "DONE, tell Claude: done"
