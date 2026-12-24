#!/bin/bash
# How many pictures really reach each screen while a window moves on it, and what WindowServer is busy with. A grey window moves by itself for about
# 25 seconds (tools/move_test.m), then the drivers' own counts go to build/smooth-look.txt and WindowServer's to build/smooth-sample.txt.
# Changes nothing. sudo only to read the kernel's log and to look at WindowServer.
[ "$(id -u)" = 0 ] || { echo "Run it with sudo."; exit 1; }
cd "$(dirname "$0")/.." || exit 1
who="$(stat -f %Su build)"; log=/private/var/db/blade-boot.log; out=build/smooth-look.txt; test=build/tools-bin/move-test
[ -r "$log" ] || { echo "STOPPED: no kernel log."; exit 1; }
move() { sudo -u "$who" perl -e 'alarm 45; exec @ARGV' "$test" "$@" 2>/dev/null </dev/null; }
before="$(wc -c < "$log")"
echo "A grey window moves on each screen. Do not touch the mouse for 40 seconds."
moved="$(move)"
sleep 6
{ date; echo "$moved"; tail -c +"$((before + 1))" "$log" | grep -aE 'displaypipe|blade-outside|blade-supply|blade-wsaa' | awk '
  /pictures shown since/ { n[$3]++; for (i = 1; i < NF; i++) if ($i ~ /^us$/) { t[$3] += $(i-1); if ($(i-1) > m[$3]) m[$3] = $(i-1) } next } { print }
  END { for (s in n) printf "outside screen %s %d pictures, %d us each, at most %d us\n", s, n[s], t[s] / n[s], m[s] }'; } > "$out"
rm -f build/smooth-sample.txt
move 1 > /dev/null &
sleep 2
perl -e 'alarm 40; exec @ARGV' /usr/bin/sample WindowServer 3 -mayDie -file build/smooth-sample.txt > /dev/null 2>&1 </dev/null
wait
chown "$who" "$out" build/smooth-sample.txt 2>/dev/null
echo "$moved"; [ -s build/smooth-sample.txt ] || echo "(WindowServer could not be looked into.)"
echo "Done. Tell Claude."
exit 0
