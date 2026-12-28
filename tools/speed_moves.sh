#!/bin/bash
# How many pictures a second a moving window gets at different highest processor speeds. About 45 seconds. Installs nothing; the automatic speed is put back.
#   sudo bash tools/speed_moves.sh        Result: build/speed-moves.txt
[ "$(id -u)" = 0 ] || { echo "STOPPED: run it with sudo."; exit 1; }
cd "$(dirname "$0")/.." || exit 1
who="$(stat -f %Su build)"; B=build/tools-bin; out=build/speed-moves.txt
[ -x $B/move-test ] && [ -x $B/turn-time ] || { echo "STOPPED: a test program is missing. Tell Claude."; exit 1; }
was="$(sysctl -n debug.blade_speed)"; auto="$(sysctl -n debug.blade_speed_auto)"
[ "${was:-0}" -gt 0 ] || { echo "STOPPED: this kernel cannot set the speed."; exit 1; }
back() { trap - EXIT INT TERM; sysctl debug.blade_speed="$was" >/dev/null; sysctl debug.blade_speed_auto="$auto" >/dev/null; }
trap back EXIT; trap 'back; exit 1' INT TERM
used() { ps -axo time,comm | awk -v n="/$1\$" '$0 ~ n {split($1,t,":"); print t[1]*60+t[2]; exit}'; }
rm -f "$out"; echo "A grey window moves. Please do not touch the mouse until it says DONE."
good=0
for s in 33128 38128 43128 48128 48032 33128; do
  sysctl debug.blade_speed=$s >/dev/null 2>&1 || { echo "$s: not offered by this processor" | tee -a "$out"; continue; }
  sudo -u "$who" perl -e 'alarm 20; exec @ARGV' $B/move-test 1 >/dev/null 2>&1 </dev/null & m=$!
  sleep 1.6; a=$(used WindowManager); b=$(used WindowServer)
  n="$(sudo -u "$who" $B/turn-time pictures 3 </dev/null 2>/dev/null | awk '{print $1}')"
  c=$(used WindowManager); d=$(used WindowServer); wait $m
  echo "up to ${s:0:2} (x100 MHz), thrift ${s:2}: $n pictures a second, WindowManager $(echo "($c-$a)*100/3" | bc)%, WindowServer $(echo "($d-$b)*100/3" | bc)%" | tee -a "$out"
  case "$n" in ''|0) ;; *) good=$((good+1));; esac
done
back; chown "$who" "$out"
[ "$good" -ge 3 ] && [ "$(sysctl -n debug.blade_speed_auto)" = "$auto" ] && echo "DONE. Tell Claude: done" || echo "Not complete. Paste this to Claude."
