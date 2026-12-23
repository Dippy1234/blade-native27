#!/bin/bash
# What the laptop takes from the battery with the lid open and closed. Changes nothing, needs no password. About 2.5 minutes; longer than a
# minute because the battery reports a slow average.     bash tools/power_test.sh      Result: build/power-test.txt
cd "$(dirname "$0")/.." || exit 1
out=build/power-test.txt
lid() { ioreg -l -w0 -r -c BladeLid 2>/dev/null </dev/null | grep -m1 -oE '"LidOpen" = (Yes|No)' | grep -oE 'Yes|No'; }
# The current is a 64-bit number below zero: pack and unpack keep all of it. Subtracting 2^64 in perl did not (steps of 2048 mA: the wrong
# "24 watts" of 2026-12-23).
now() { ioreg -l -w0 -r -c BladeBattery 2>/dev/null </dev/null | perl -ne '$a=unpack("q",pack("Q",$1)) if /"InstantAmperage" = (\d+)/; $v=$1 if /"Voltage" = (\d+)/; $e=$1 if /"ExternalConnected" = (\w+)/;
  $c=$1 if /"AppleRawCurrentCapacity" = (\d+)/; END{ printf "%s %d %d\n",$e,-$a*$v/1000,$c }'; }
heat() { sysctl -n debug.blade_fan_heat debug.blade_fan_rpm 2>/dev/null | tr '\n' ' '; }
read -r plug mw left <<< "$(now)"
[ "$plug" = No ] || { echo "STOPPED: take the charger out, wait 10 seconds, then run this again."; exit 1; }
echo "== $(date '+%F %T') milliwatts, lid open, degrees, fan, charge; rest $(sysctl -n debug.blade_idle debug.blade_gpu_rest 2>/dev/null | tr "\n" " ")" > "$out"
echo "Leave the laptop alone for 60 seconds. Then close the lid when told, wait 80 seconds, and open it."
part() { local end=$((SECONDS + $2)); while [ $SECONDS -lt $end ]; do read -r plug mw left <<< "$(now)"; echo "$1 $(date +%T) $mw $(lid) $(heat)$left mAh" >> "$out"; sleep 5; done; sync; }
part open 60
printf '\a'; echo "NOW close the lid. Open it again after 80 seconds."
part closed 90
sum() { awk -v p="$1" -v l="$2" '$1==p && $4==l {v[n++]=$3} END{ s=0; k=0; for(i=int(n/2);i<n;i++){s+=v[i];k++} if(k) printf "%.1f watts (%d readings)\n", s/k/1000, k; else print "no readings" }' "$out"; }
{ echo "lid open:   $(sum open Yes)"; echo "lid closed: $(sum closed No)"; } | tee -a "$out"
echo "DONE, tell Claude: done"
