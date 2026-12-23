#!/bin/bash
# Watches the lid switch and the screen for 40 seconds while you close and open the lid. Changes nothing; needs no password.
#   bash tools/lid_test.sh        Result: build/lid-test.txt
cd "$(dirname "$0")/.." || exit 1
out=build/lid-test.txt
lid() { ioreg -l -w0 -r -c BladeLid 2>/dev/null </dev/null | grep -m1 -oE '"LidOpen" = (Yes|No)' | grep -oE 'Yes|No'; }
state() { ioreg -l -w0 -r -c IODisplayWrangler 2>/dev/null </dev/null | grep -m1 -o '"CurrentPowerState"=[0-9]*' | grep -o '[0-9]*$'; }
[ -n "$(lid)" ] || { echo "STOPPED: the lid switch gives no answer, or this version is not running yet. Tell Claude."; exit 1; }
echo "== $(date '+%F %T') lid open: $(lid), screen $(state)" > "$out"
echo "Now close the lid, wait 10 seconds, and open it again. Do not press a key. You have 40 seconds."
last=""; end=$((SECONDS + 40))
while [ $SECONDS -lt $end ]; do
  now="lid open: $(lid), screen $(state)"
  [ "$now" = "$last" ] || { echo "$(date +%T) $now" >> "$out"; last=$now; sync; }
  sleep 0.5
done
cat "$out"
grep -q 'open: No' "$out" && echo "The lid switch works." || echo "The lid was never seen closed."
echo "DONE, tell Claude: done"
