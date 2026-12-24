#!/bin/bash
# Where WindowServer's processor time goes while a window moves: macOS's own profiler looks 1000 times a second from inside the kernel, once for the
# laptop's screen and once for an outside one. Changes nothing. Under two minutes. sudo only because WindowServer belongs to the system.
#   sudo bash tools/ws_profile.sh        Result: build/ws-profile-1.txt, build/ws-profile-2.txt, build/ws-profile.txt
[ "$(id -u)" = 0 ] || { echo "STOPPED: run it with sudo."; exit 1; }
cd "$(dirname "$0")/.." || exit 1
who="$(stat -f %Su build)"; test=build/tools-bin/move-test; all=build/ws-profile.txt
[ -x "$test" ] || { echo "STOPPED: $test is missing. Tell Claude."; exit 1; }
rm -f "$all"; date > "$all"; bad=0
echo "A grey window moves on the laptop's screen, then on a monitor. Please do not touch the mouse until it says DONE."
for n in 1 2; do
  out="build/ws-profile-$n.txt"; rm -f "$out"
  sudo -u "$who" perl -e 'alarm 45; exec @ARGV' "$test" "$n" > "build/ws-move-$n.txt" 2>/dev/null </dev/null & move=$!
  sleep $((n * 5 - 4))                # each screen gets five seconds, the first after one
  perl -e 'alarm 60; exec @ARGV' /usr/sbin/spindump WindowServer 4 1 -onlyTarget -noBinary -aggregateCallTreesByThread -noProcessingWhileSampling -o "$out" > "build/ws-spin-$n.txt" 2>&1 </dev/null
  wait "$move"
  { echo "== screen $n"; cat "build/ws-move-$n.txt"; tail -3 "build/ws-spin-$n.txt"; ls -l "$out" 2>&1; } >> "$all"
  [ -s "$out" ] || bad=1
done
chown "$who" build/ws-profile*.txt build/ws-move-*.txt build/ws-spin-*.txt 2>/dev/null
grep 'moves a second' "$all"
[ $bad = 0 ] && echo "DONE. Tell Claude: done" || echo "DONE, but the profiler gave nothing for one screen. Tell Claude: done"
