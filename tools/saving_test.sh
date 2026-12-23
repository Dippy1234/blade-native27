#!/bin/bash
# What the two kinds of rest save on battery: off, on, off, on, 25 seconds each, by the battery's own meter. Afterwards both are as before.
#   sudo bash tools/saving_test.sh       Result: build/saving-test.txt. Under two minutes: the order is repeated so that a busy moment shows.
cd "$(dirname "$0")/.." || exit 1
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
sysctl -n debug.blade_gpu_rest >/dev/null 2>&1 || { echo "STOPPED: this version is not running yet."; exit 1; }
# The current is a 64-bit number below zero: pack and unpack keep all of it. Subtracting 2^64 in perl did not (steps of 2048 mA: the wrong
# "24 watts" of 2026-12-23).
now() { ioreg -l -w0 -r -c BladeBattery 2>/dev/null </dev/null | perl -ne '$a=unpack("q",pack("Q",$1)) if /"InstantAmperage" = (\d+)/; $v=$1 if /"Voltage" = (\d+)/; $e=$1 if /"ExternalConnected" = (\w+)/;
  $c=$1 if /"AppleRawCurrentCapacity" = (\d+)/; END{ printf "%s %d %d\n",$e,-$a*$v/1000,$c }'; }
out=build/saving-test.txt; i=$(sysctl -n debug.blade_idle); g=$(sysctl -n debug.blade_gpu_rest)
back() { sysctl debug.blade_idle="$i" debug.blade_gpu_rest="$g" >/dev/null; }
trap back EXIT; trap 'exit 1' INT TERM HUP
read -r plug mw left <<< "$(now)"
[ "$plug" = No ] || { echo "STOPPED: take the charger out, wait 10 seconds, then run this again."; exit 1; }
echo "== $(date '+%F %T') milliwatts on battery, $left mAh left" > "$out"
echo "Leave the laptop alone until it says DONE."
part() { sysctl debug.blade_idle="$2" debug.blade_gpu_rest="$3" >/dev/null; sleep 10       # the meter needs a moment
  local n; for n in 1 2 3; do sleep 5; read -r plug mw left <<< "$(now)"; echo "$1 $(date +%T) $mw" >> "$out"; done; sync; }
part off 0 0; part on 4 1; part off 0 0; part on 4 1
back
for k in off on; do awk -v k=$k '$1==k{s+=$3;n++;if(!lo||$3<lo)lo=$3;if($3>hi)hi=$3} END{printf "both %s: %.1f W (from %.1f to %.1f)\n",k,s/n/1000,lo/1000,hi/1000}' "$out"; done > "$out.sum"
cat "$out.sum" | tee -a "$out"; rm -f "$out.sum"
[ -z "$SUDO_USER" ] || chown "$SUDO_USER" "$out"; sync
echo "DONE, tell Claude: done"
