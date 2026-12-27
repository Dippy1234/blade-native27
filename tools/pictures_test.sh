#!/bin/bash
# How many pictures a second really reach the laptop's screen while a window moves: every direction, then every sharp size upright. No sudo, about
# 70 s; the screen turns and changes size meanwhile, and is put back at the end. Needs the kernel's own count (BladePictures, since 803ph4v6).
cd "$(dirname "$0")/.." || exit 1
B=build/tools-bin
"$B/turn-time" pictures 0.2 >/dev/null || { echo "This kernel does not count its pictures."; exit 1; }
back() { "$B/blade-turn" BladeTurn 0 >/dev/null; sleep 2; "$B/set-size" "$first" $((first * 2)) >/dev/null 2>&1; }
first="$("$B/set-size" now)"; trap back EXIT
look() { "$B/move-test" 1 > /tmp/blade-move.$$ 2>/dev/null & sleep 1; printf '%-22s ' "$1"; "$B/turn-time" pictures 3; wait $!; sed 's/^/    macOS: /' /tmp/blade-move.$$; rm -f /tmp/blade-move.$$; }
for way in 0 90 180 270; do "$B/blade-turn" BladeTurn "$way" >/dev/null; sleep 3; look "turned $way, $("$B/set-size" now) wide"; done
"$B/blade-turn" BladeTurn 0 >/dev/null; sleep 3
for w in 1200 1440 1600 1800 1920; do "$B/set-size" "$w" $((w * 2)) >/dev/null 2>&1 || { echo "$w: not offered"; continue; }; sleep 1; look "upright, $w wide"; done
