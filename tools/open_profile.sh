#!/bin/bash
# Where WindowServer's processor time goes while apps open: macOS's own profiler looks 1000 times a second. Changes nothing, about a minute. sudo only because
# WindowServer belongs to the system.   sudo bash tools/open_profile.sh      Result: build/open-profile-NAME.txt, build/open-profile.txt
[ "$(id -u)" = 0 ] || { echo "STOPPED: run it with sudo."; exit 1; }
cd "$(dirname "$0")/.." || exit 1
who="$(stat -f %Su build)"; [ "$who" != root ] || { echo "STOPPED: the folder belongs to root"; exit 1; }
all=build/open-profile.txt; rm -f "$all" build/open-profile-*.txt; bad=0
me() { sudo -u "$who" perl -e 'alarm 20; exec @ARGV' "$@" >/dev/null 2>&1 </dev/null; }
used() { ps -Ao time=,comm= | awk '/\/WindowServer$/{n=split($1,x,":");s=0;for(i=1;i<=n;i++)s=s*60+x[i];print s}'; }
echo "Two apps and Mission Control open by themselves. Please do not touch the mouse until it says DONE."
for a in "System Settings" "Maps" "Mission Control"; do
  n="$(echo "$a" | tr -d ' ')"; out="build/open-profile-$n.txt"
  was=0; [ "$a" = "Mission Control" ] || { ! pgrep -xq "$a" || was=1; }
  [ $was = 0 ] || { echo "$a is open already: left out" | tee -a "$all"; continue; }
  u=$(used); ( sleep 1; me open -a "$a"; [ "$a" != "Mission Control" ] || { sleep 2; me open -a "$a"; } ) &
  perl -e 'alarm 45; exec @ARGV' /usr/sbin/spindump WindowServer 5 1 -onlyTarget -noBinary -aggregateCallTreesByThread -noProcessingWhileSampling -o "$out" > build/open-spin.txt 2>&1 </dev/null
  wait; echo "$a: WindowServer used $(echo "$(used) - $u" | bc) s, with the profiler's own work" | tee -a "$all"
  [ -s "$out" ] || { bad=1; tail -3 build/open-spin.txt >> "$all"; }
  [ "$a" = "Mission Control" ] || me osascript -e "tell application \"$a\" to quit"
  sleep 2
done
chown "$who" build/open-profile*.txt build/open-spin.txt 2>/dev/null
[ $bad = 0 ] && echo "DONE. Tell Claude: done" || echo "DONE, but the profiler gave nothing for one of them. Tell Claude: done"
