#!/bin/bash
# How many pictures a second really reach the laptop's screen while a window moves: every direction, then every sharp size upright. No sudo, about
# 70 s (with "switches" at the end: the two ways of overlapping instead); the screen turns and changes size meanwhile, and is put back at the end. Needs the kernel's own count (BladePictures, since 803ph4v6).
cd "$(dirname "$0")/.." || exit 1
B=build/tools-bin
"$B/turn-time" pictures 0.2 >/dev/null || { echo "This kernel does not count its pictures."; exit 1; }
back() { "$B/blade-turn" BladeTurn 0 >/dev/null; sleep 2; "$B/set-size" "$first" $((first * 2)) >/dev/null 2>&1; }
first="$("$B/set-size" now)"; trap back EXIT
look() { "$B/move-test" 1 > /tmp/blade-move.$$ 2>/dev/null & sleep 1; printf '%-22s ' "$1"; "$B/turn-time" pictures 3; wait $!; sed 's/^/    macOS: /' /tmp/blade-move.$$; rm -f /tmp/blade-move.$$; }
together() { if [ "$1" = 1 ]; then rm -f /var/tmp/blade-apart; else touch /var/tmp/blade-apart; fi; }
early() { sysctl debug.blade_early_done="$1" >/dev/null 2>&1 || echo "    (early $1: this kernel does not let me)"; }
if [ "${1:-}" = switches ]; then        # the two ways of overlapping, off and on, about 60 s; as at the start again at the end
	trap 'early 0; together 1; back' EXIT
	early 0; together 0; "$B/set-size" 1200 2400 >/dev/null 2>&1; sleep 1
	for e in 0 500 1000; do early $e; look "1200, early $e"; done
	"$B/set-size" 1600 3200 >/dev/null 2>&1; sleep 1; early 0; look "1600, neither"; together 1; look "1600, together"; early 500; look "1600, both"
	early 0; together 0; "$B/set-size" 1200 2400 >/dev/null 2>&1; "$B/blade-turn" BladeTurn 90 >/dev/null; sleep 3; look "90, neither"; together 1; look "90, together"; early 500; look "90, both"
	exit 0
fi
for way in 0 90 180 270; do "$B/blade-turn" BladeTurn "$way" >/dev/null; sleep 3; look "turned $way, $("$B/set-size" now) wide"; done
"$B/blade-turn" BladeTurn 0 >/dev/null; sleep 3
for w in 1200 1440 1600 1800 1920; do "$B/set-size" "$w" $((w * 2)) >/dev/null 2>&1 || { echo "$w: not offered"; continue; }; sleep 1; look "upright, $w wide"; done
