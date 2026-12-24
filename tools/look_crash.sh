#!/bin/bash
# After a crash: copies what our own start-up logs say about it. Only looks. A few seconds.
#   sudo bash tools/look_crash.sh        Result: build/crash-look.txt
cd "$(dirname "$0")/.." || exit 1
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
out=build/crash-look.txt; u="${SUDO_USER:?}"
{ date; uptime
  for f in /private/var/db/blade-boot.before.log /private/var/db/blade-boot.log; do
    echo "== $f"; ls -l "$f"
    grep -aniE 'panic|crash|watchdog|not responding|stuck|WindowServer|BladeMetal|blade-thunder|blade-outside|blade-light: (ON|off)|displaypipe|VENDOR_BUG|out of (memory|graphics)|assert' "$f" | grep -avE 'blade-first|blade-exit' | cut -c1-260 | tail -150
    echo "-- last lines"; grep -avE 'blade-first|blade-frames|blade-exit|IO80211|corecapture|skywalk|AppleKeyStore' "$f" | tail -150 | cut -c1-300
  done
  echo "== reports"; ls -lt /Library/Logs/DiagnosticReports | head -12
} > "$out" 2>&1
full=build/crash-screen.txt; [ -L "$full" ] && rm "$full"
grep -anE 'blade-(outside|beat|gpu|light|thunder|frames)|displaypipe|XnuDisplay|BladeMetal|WindowServer|loginwindow|SecurityAgent|IOFB|IOG|VENDOR_BUG|panic|watchdog|spin' /private/var/db/blade-boot.before.log | cut -c1-320 | tail -6000 > "$full"
now=build/crash-screen-now.txt; [ -L "$now" ] && rm "$now"        # the same of the start that runs
grep -anE 'blade-(outside|beat|gpu|light|thunder|frames|wsaa)|displaypipe|XnuDisplay|BladeMetal|WindowServer|loginwindow|IOFB|IOG|VENDOR_BUG|panic|watchdog|spin' /private/var/db/blade-boot.log | cut -c1-320 | tail -8000 > "$now"
chown "$u" "$now"
chown "$u" "$out" "$full"; echo "DONE, tell Claude: done"
