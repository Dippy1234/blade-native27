#!/bin/bash
# Copies the kernel's messages about the NVIDIA chip's power (nothing else) to build/nvidia-power.txt. Changes nothing.   sudo bash tools/nvidia_power_log.sh
set -euo pipefail
[ "$(id -u)" = 0 ] || { echo "Run it with sudo"; exit 1; }
root="$(cd "$(dirname "$0")/.." && pwd)"; out="$root/build/nvidia-power.txt"; tmp="$(mktemp /private/tmp/blade-nv.XXXXXX)"
{ grep -aE 'RTD3|rtd3|NVRM-xnu: (sleep|wake)[ :]|NVRM-xnu: (pcie|aspm|link)|ACPI (Error|Exception|Warning)' /private/var/db/blade-boot.log || true; } | tail -400 > "$tmp"
[ -L "$out" ] && rm "$out"; cp "$tmp" "$out"; rm "$tmp"; chown "$(stat -f %u:%g "$root/build")" "$out"
echo "DONE: $(wc -l < "$out" | tr -d ' ') lines. Tell Claude."
