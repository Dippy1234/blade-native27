#!/bin/bash
# The first calculation on the NVIDIA chip (no screen, no window, no sudo). The chip must be running: tools/start_nvidia.sh first.
# usage: bash tools/nvidia_compute.sh [list]        report: build/nvidia-compute.txt
cd "$(dirname "$0")/.." || exit 1
L=build/nvk/out/libvulkan_nouveau.dylib; O=build/nvidia-compute.txt
for f in $L build/nvidia-compute build/nvidia-compute.spv; do [ -f $f ] || { echo "STOPPED: $f is missing"; exit 1; }; done
[ "$(id -u)" != 0 ] || { echo "STOPPED: please run it without sudo"; exit 1; }
n=$(sysctl -n debug.nvrm_isr_count 2>/dev/null || echo 0)
[ "$n" -gt 0 ] || { echo "STOPPED: the NVIDIA chip is not running. Start it first:"; echo "sudo bash $PWD/tools/start_nvidia.sh"; exit 1; }
from=$(date '+%Y-%m-%d %H:%M:%S')
echo "== $from interrupts $n heat $(sysctl -n debug.blade_fan_heat) $1" | tee $O
./build/nvidia-compute $L build/nvidia-compute.spv $1 2>&1 | tee -a $O
echo "== ended with ${PIPESTATUS[0]}, interrupts $(sysctl -n debug.nvrm_isr_count) heat $(sysctl -n debug.blade_fan_heat)" | tee -a $O
echo "== driver" >> $O
perl -e 'alarm 25; exec @ARGV' /usr/bin/log show --start "$from" --style compact --predicate 'process == "kernel" AND eventMessage CONTAINS "NVRM"' 2>/dev/null </dev/null | cut -c12-300 | tail -150 >> $O
sync
grep -q 'CALCULATES CORRECTLY' $O && echo "The report is in $PWD/$O"
exit 0
