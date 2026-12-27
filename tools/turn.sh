#!/bin/bash
# Turning the laptop's screen (light/kext/motion.inc). No sudo.
#   bash tools/turn.sh            what the sensor and the driver say
#   bash tools/turn.sh watch      20 s of readings, in any shape of the laptop
#   bash tools/turn.sh on|off     turn by itself, or not
#   bash tools/turn.sh 0|90|180|270   turn now
#   bash tools/turn.sh try        90 for 12 seconds, then upright again by itself
#   bash tools/turn.sh map N      how the sensor sits (0 to 7)
cd "$(dirname "$0")/.." || exit 1
set_() { [ -x build/tools-bin/blade-turn ] || { echo "build/tools-bin/blade-turn is missing: build it from tools/turn.m"; exit 1; }; build/tools-bin/blade-turn "$@"; }
show() { ioreg -rc BladeLight -d1 -w0 | grep -oE '"Blade(Motion|Turn|Shape)[A-Za-z]*" = .*' | sort; ioreg -rc XnuAppleIntelFramebuffer -d1 -w0 | grep -oE '"IOFB(Transform|ProbeOptions)" = .*'; }
case "${1:-show}" in
	show) show;;
	watch) set_ BladeMotionWatch true || exit 1; trap 'set_ BladeMotionWatch false' EXIT
		for i in $(seq 20); do sleep 1; show | grep -E '"Blade(Motion|MotionWay|Shape)"' | tr '\n' ' '; echo; done;;
	on) set_ BladeTurnAuto true && echo "The screen turns by itself.";;
	off) set_ BladeTurnAuto false && echo "The screen stays as it is.";;
	0|90|180|270) set_ BladeTurn "$1";;
	try) echo "Turned for 12 seconds, then upright again by itself."; trap 'set_ BladeTurn 0' EXIT; trap '' HUP; set_ BladeTurn 90; sleep 12;;
	map) set_ BladeTurnMap "$2" && show;;
	*) grep '^#   ' "$0" | cut -c5-; exit 1;;
esac
