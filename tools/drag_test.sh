#!/bin/bash
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld    # quiets "open() failed due to 2"
# How much processor time macOS's screen process (WindowServer) uses while a window is dragged for 10 seconds. Only reads; no sudo.
# build/tools-bin/screen-mode is tools/screen_mode.c. Results are added to build/drag-test.txt.
cd "$(dirname "$0")/.."
used() { ps -axo time,comm 2>/dev/null | awk '/WindowServer$/{n=split($1,t,/[:]/); s=0; for(i=1;i<=n;i++) s=s*60+t[i]; print s; exit}'; }
size="$(build/tools-bin/screen-mode | sed -n 's/^now //p')"
echo "Screen: $size"; echo "Drag a window in circles from NOW until it says stop."
sleep 2; a="$(used)"; sleep 10; b="$(used)"; echo "Stop."
line="$(awk -v a="$a" -v b="$b" 'BEGIN{printf "%.0f%% of one core", (b-a)*10}')"
echo "The screen process used: $line"; echo "$(date '+%F %T')  $size  $line" >> build/drag-test.txt
