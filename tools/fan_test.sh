#!/bin/bash
# Does the fan follow macOS? 25 seconds in the strongest mode, 25 in the normal one, then by temperature again.
#   sudo bash tools/fan_test.sh        only the numbers, for anyone:  bash tools/fan_test.sh --look        Result: build/fan-test.txt
cd "$(dirname "$0")/.." || exit 1
out=build/fan-test.txt
v() { sysctl -n "debug.blade_fan_$1" 2>/dev/null; }
[ -n "$(v heat)" ] || { echo "STOPPED: this kernel has no fan control yet"; exit 1; }
line() { echo "$(date +%T)  processor $(v heat) degrees, mode $(v mode), fan $(v rpm) turns a minute (-1: not told)"; }
if [ "${1:-}" = --look ]; then line; exit 0; fi
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
trap 'sysctl debug.blade_fan_held=0 >/dev/null' EXIT; trap 'exit 1' INT TERM
{ echo "before:"; line
  for m in 4 1; do
    [ $m = 4 ] && echo "STRONGEST mode for 25 seconds: listen to the fan" || echo "NORMAL mode for 25 seconds: listen to the fan"
    sysctl debug.blade_fan_held=$m >/dev/null; for i in 1 2 3 4 5; do sleep 5; line; done
  done; } 2>&1 | tee "$out"
[ -z "$SUDO_USER" ] || chown "$SUDO_USER" "$out"
echo "DONE. The fan follows the temperature again. Tell Claude: did it get louder in the first half?"
