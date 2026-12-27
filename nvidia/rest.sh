#!/bin/bash
# After a restart the NVIDIA chip is on and idle until something has started it once; only then does its driver switch it off. So: a while after the login,
# start it once and let it fall asleep. If the laptop went down during that, the mark is still there and it is not tried again until --again.
me="$(cd "$(dirname "$0")" && pwd)"; mark="$me/trying"; log="$me/last.txt"
note() { echo "$(date '+%F %T') $1" >> "$log"; }
started() { ioreg -w0 -r -c NVRMDisplay -d1 2>/dev/null </dev/null | grep -q '"gpu-id"'; }
state() { ioreg -w0 -r -c NVRM -d1 2>/dev/null </dev/null | sed -n 's/.*"nvrm-pm" = "\(.*\)".*/\1/p' | head -1; }
: > "$log.new"; tail -40 "$log" 2>/dev/null >> "$log.new"; mv "$log.new" "$log"
if [ -e "$mark" ]; then note "not tried: the laptop stopped during the last try"; exit 0; fi
args=" $(sysctl -n kern.bootargs) "
case "$args" in *" blade-nv-auto=1 "*) ;; *) note "not tried: this start does not allow it"; exit 0;; esac
case "$args" in *" nvrtd3=1 "*) ;; *) note "not tried: this start cannot switch the chip off"; exit 0;; esac
ioreg -w0 -r -c NVRM -d1 2>/dev/null </dev/null | grep -q NVRM || { note "not tried: the driver is not there"; exit 0; }
sleep "${BLADE_WAIT:-60}"
if started; then note "started already by a program"; exit 0; fi
touch "$mark" && sync || exit 1
"$me/nvidia-start" 2 > "$me/start.out" 2>&1; note "asked for the start: $(tail -1 "$me/start.out")"
for i in $(seq 36); do sleep 5; s="$(state)"; [ "$s" = suspended ] && break; done
started && note "the chip was started, now: ${s:-unknown}" || note "the chip did not start"
rm -f "$mark"; sync
