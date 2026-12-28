#!/bin/bash
# The events of macOS's own picture making (handed in, shown, next wake-up, not ready) while a window moves, in three settings. About 30 seconds.
# Installs nothing; picture size and switch are put back at the end.
#   sudo bash tools/ws_events.sh        Result: build/ws-events-{1200,early,1600}.txt
[ "$(id -u)" = 0 ] || { echo "STOPPED: run it with sudo."; exit 1; }
cd "$(dirname "$0")/.." || exit 1
who="$(stat -f %Su build)"; move=build/tools-bin/move-test; size=build/tools-bin/set-size; good=1
[ -x "$move" ] && [ -x "$size" ] || { echo "STOPPED: a test program is missing. Tell Claude."; exit 1; }
as() { sudo -u "$who" perl -e 'alarm 20; exec @ARGV' "$@" </dev/null 2>/dev/null; }
was="$(as "$size" now | awk 'NR==1{print $1}')"; early="$(sysctl -n debug.blade_early_done)"
case "$was" in ''|*[!0-9]*) echo "STOPPED: the picture size could not be read. Nothing was changed."; exit 1;; esac
back() { trap - EXIT INT TERM; [ -n "$early" ] && sysctl debug.blade_early_done="$early" >/dev/null; as "$size" "$was" "$((was * 2))" >/dev/null; }
trap back EXIT; trap 'back; exit 1' INT TERM
echo "A grey window moves, and the picture changes its size once. Please do not touch the mouse until it says DONE."
one() {   # name, width, early
  local out="build/ws-events-$1.txt"
  rm -f "$out" "$out.err"
  as "$size" "$2" "$(($2 * 2))" >/dev/null; sysctl debug.blade_early_done="$3" >/dev/null; sleep 2
  as "$move" 1 > "build/ws-events-$1-move.txt" & local m=$!
  sleep 1.5
  perl -e 'alarm 12; exec @ARGV' /usr/bin/ktrace trace -T 2 -f C0x31 -b 64 > "$out" 2> "$out.err" </dev/null
  wait "$m"
  chown "$who" "$out" "$out.err" "build/ws-events-$1-move.txt" 2>/dev/null
  local n; n="$(wc -l < "$out" | tr -d ' ')"; echo "$1: $n events"; [ "$n" -gt 200 ] || { good=0; head -3 "$out.err"; }
}
one 1200 1200 0
one early 1200 1000
one 1600 1600 0
back
[ "$good" = 1 ] && echo "DONE. Tell Claude: done" || echo "The recorder gave too little. Paste this to Claude."
