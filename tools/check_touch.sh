#!/bin/bash
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld    # quiets "open() failed due to 2"
# Is the Surface's screen a real touch screen now? Reads only; no sudo, no names or serial numbers.
yes_no() { if [ "$2" -gt 0 ]; then echo "  YES  $1"; else echo "  NO   $1"; fi; }
r="$(ioreg -w0 -r -c SurfaceTHC -l)"
echo "Surface touch screen:"
yes_no "the panel's own driver runs" "$(grep -c '"State" = "Receiving"' <<<"$r")"
yes_no "BladeTouch took it (not the fake trackpad)" "$(grep -c 'class BladeTouch,' <<<"$r")"
yes_no "Apple's touch driver is on it" "$(sed -n '/class BladeTouch,/,$p' <<<"$r" | grep -c 'class IOHIDEventDriver,')"
want="$(sed -n 's/.*"displayUUID" = "\([-0-9A-F]*\)".*/\1/p' <<<"$r" | head -1)"
yes_no "it is tied to a display" "$([ -n "$want" ] && echo 1 || echo 0)"
yes_no "fingers have arrived since start-up (touch the screen first)" "$(sed -n 's/.*"TouchReports" = \([0-9]*\).*/\1/p' <<<"$r" | head -1 | grep -c .)"
size="$(/usr/bin/log show --last 60m --style compact --predicate 'process == "WindowServer" AND eventMessage CONTAINS "BladeMetal: touch size"' 2>/dev/null | sed -n 's/.*BladeMetal: touch size/touch size/p' | tail -1)"
yes_no "macOS knows the screen's size for touch (${size:-nothing said in the last hour})" "$(grep -c 'in place' <<<"$size")"
echo "What macOS said about it (last 30 minutes):"
/usr/bin/log show --last 30m --style compact --predicate 'process == "WindowServer" AND (eventMessage CONTAINS "digitizer added" OR eventMessage CONTAINS "main display digitizer" OR eventMessage CONTAINS "digitizer event" OR eventMessage CONTAINS "digitizer service")' 2>/dev/null \
  | grep -v '^Timestamp' | sed -E 's/[0-9A-F]{8}-[0-9A-F-]{27}/(display)/g' | cut -c1-200 | sort -u -k5 | tail -8
