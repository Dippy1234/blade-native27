#!/bin/bash
# When WindowServer works and when it waits, millisecond by millisecond, while a window moves on the laptop's screen. Changes nothing. About 20 seconds.
#   sudo bash tools/ws_timeline.sh        Result: build/ws-timeline.txt
[ "$(id -u)" = 0 ] || { echo "STOPPED: run it with sudo."; exit 1; }
cd "$(dirname "$0")/.." || exit 1
who="$(stat -f %Su build)"; out=build/ws-timeline.txt; test=build/tools-bin/move-test; log=/private/var/db/blade-boot.log
[ -x "$test" ] || { echo "STOPPED: $test is missing. Tell Claude."; exit 1; }
rm -f "$out"; from="$(wc -c < "$log")"
echo "A grey window moves on the laptop's screen. Please do not touch the mouse until it says DONE."
sudo -u "$who" perl -e 'alarm 45; exec @ARGV' "$test" 1 > build/ws-timeline-move.txt 2>/dev/null </dev/null & move=$!
sleep 2
perl -e 'alarm 60; exec @ARGV' /usr/sbin/spindump WindowServer 2 1 -onlyTarget -timeline -noBinary -aggregateCallTreesByThread -noProcessingWhileSampling -o "$out" > /dev/null 2>&1 </dev/null
wait "$move"; sleep 5
tail -c +"$((from + 1))" "$log" | grep -aE 'displaypipe|blade-panel' | cut -c1-230 >> build/ws-timeline-move.txt
chown "$who" "$out" build/ws-timeline-move.txt 2>/dev/null
grep 'moves a second' build/ws-timeline-move.txt; [ -s "$out" ] && echo "DONE. Tell Claude: done" || echo "The profiler gave nothing. Tell Claude."
