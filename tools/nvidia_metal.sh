#!/bin/bash
# Metal on the NVIDIA chip, for the test programs alone: our own Metal driver with NVK in place of Intel's Vulkan. No screen, no sudo, nothing is installed.
# The chip must be running (tools/start_nvidia.sh). usage: bash tools/nvidia_metal.sh        report: build/nvidia-metal.txt
cd "$(dirname "$0")/.." || exit 1
R=$PWD; L=$R/build/nvk/good/libvulkan_nouveau.dylib; O=build/nvidia-metal.txt; T=build/nvidia-metal; C="/Library/Application Support/BladeGPU/metal-check"
[ "$(id -u)" != 0 ] || { echo "STOPPED: please run it without sudo"; exit 1; }
for f in "$L" build/metal-race "$C"; do [ -f "$f" ] || { echo "STOPPED: $f is missing"; exit 1; }; done
n=$(sysctl -n debug.nvrm_isr_count 2>/dev/null || echo 0)
[ "$n" -gt 0 ] || { echo "STOPPED: the NVIDIA chip is not running. Start it first:"; echo "sudo bash $R/tools/start_nvidia.sh"; exit 1; }
rm -rf $T; mkdir -p $T/cache
from=$(date '+%Y-%m-%d %H:%M:%S')
say() { echo "$@" | tee -a $O; }
: > $O; say "== $from interrupts $n heat $(sysctl -n debug.blade_fan_heat)"
nv() { XNU_CPU_METAL_DRIVER=$L XNU_CPU_METAL_CACHE_DIR=$R/$T/cache "$@"; }
say "== 1. Metal's small test on the NVIDIA chip"
nv perl -e 'alarm 60; exec {$ARGV[0]} @ARGV' "$C" 2>&1 | tee -a $O; a=${PIPESTATUS[0]}
grep -q 'RESULT: ALL PASS' $O || a=1
say "== 2. the heavy picture on the Intel chip"
perl -e 'alarm 55; exec {$ARGV[0]} @ARGV' build/metal-race $T/intel.raw 2>&1 | tee -a $O
say "== 3. the heavy picture on the NVIDIA chip"
nv perl -e 'alarm 55; exec {$ARGV[0]} @ARGV' build/metal-race $T/nvidia.raw 2>&1 | tee -a $O; b=${PIPESTATUS[0]}
grep -q 'driven by NVIDIA' $O || b=1
if cmp -s $T/intel.raw $T/nvidia.raw; then say "== both chips drew the same picture, bit for bit"; else say "== the pictures differ (or one is missing)"; fi
say "== small test ended with $a, heavy one with $b; interrupts $(sysctl -n debug.nvrm_isr_count) heat $(sysctl -n debug.blade_fan_heat)"
echo "== driver" >> $O
perl -e 'alarm 25; exec {$ARGV[0]} @ARGV' /usr/bin/log show --start "$from" --style compact --predicate '(process == "kernel" AND eventMessage CONTAINS "NVRM") OR eventMessage CONTAINS "XnuCpuMetal"' 2>/dev/null </dev/null \
  | grep -vE '>nv_|pages ok|bound to|map fd|client fd' | cut -c12-300 | tail -120 >> $O
sync; [ "$a$b" = 00 ] && echo "METAL WORKS ON THE NVIDIA CHIP"
echo "The report is in $R/$O"
