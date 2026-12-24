#!/bin/bash
# What the NVIDIA chip is doing. Changes nothing, no sudo.
if ! sysctl -n kern.bootargs | grep -q 'nvrtd3=1'; then echo "Switching off by itself is not part of this start."; fi
n=$(ioreg -w0 -r -c NVRM -d1 2>/dev/null </dev/null); [ -n "$n" ] || { echo "The NVIDIA driver is not there."; exit 1; }
ioreg -w0 -r -c NVRMDisplay -d1 2>/dev/null </dev/null | grep -q '"gpu-id"' || { echo "NVIDIA chip: not started yet since the restart."; exit 0; }
case "$(printf '%s' "$n" | sed -n 's/.*"nvrm-pm" = "\(.*\)".*/\1/p')" in
  running) echo "NVIDIA chip: ON"
    who=$(ioreg -w0 -r -c NVRM -l 2>/dev/null </dev/null | sed -n 's/.*"IOUserClientCreator" = "pid [0-9]*, \(.*\)".*/\1/p' | sort -u | paste -sd, - | sed 's/,/, /g')
    if [ -n "$who" ]; then echo "Open apps that use it: $who. Quit them (Command-Q), then wait a minute."; else echo "No app uses it. It should switch off within a minute."; fi;; suspended) echo "NVIDIA chip: OFF (asleep)";; lost*) echo "NVIDIA chip: LOST, it did not come back. Restart, and tell Claude.";; *) echo "NVIDIA chip: unknown";; esac
