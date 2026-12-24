#!/bin/bash
# Starts the NVIDIA chip by hand, once, in two steps. Needs a kernel with the driver and the chip switched on in the BIOS. A restart undoes it.
#   sudo bash tools/start_nvidia.sh [1]        1: only the first step. Result: build/nvidia-start.txt
# Writes on the disk: the chip's four firmware files into /Library/NullMoth/nvfw/nvidia/620.70.06 (where the driver looks), nothing else.
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld
cd "$(dirname "$0")/.." || exit 1
stop() { echo "STOPPED: $1"; exit 1; }
[ "$(id -u)" -eq 0 ] || stop "run it with sudo"
from=private/nvidia-package/firmware; to=/Library/NullMoth/nvfw/nvidia/620.70.06; out=build/nvidia-start.txt; begin="$(date '+%Y-%m-%d %H:%M:%S')"
ioreg -w0 -r -c NVRM 2>/dev/null </dev/null | grep -q NVRM || stop "the NVIDIA driver is not running. Is the chip on in the BIOS?"
want() { case "$1" in gsp_tu10x.bin) echo 92af243e48c22325568ce24ef2edf5fa257b9bacc10a18fd38342cddeaf83fd8;; gsp_ga10x.bin) echo 26a32926507e19e8c92911ed6a9b7981c9699c7a10bb78cc76b4f4abcbff84b6;;
  ucodes_tu10x.bin) echo db482009e834e26e901bfdf1f3428d1ab54b59b645ea9b987d0f6f14f4567a4f;; ucodes_ga10x.bin) echo b8f3d94d33cc284da4e0b758f069271818694b2ce8b50769d6a14b46df5d3cbf;; esac; }
sum() { shasum -a 256 "$1" | cut -c1-64; }
running() { ioreg -w0 -r -c NVRMDisplay 2>/dev/null </dev/null | grep -q '"gpu-id"'; }      # the driver makes this only after "PASS 2 REACHED"; the system log may be empty
running && { echo "THE NVIDIA CHIP IS RUNNING already."; exit 0; }
mkdir -p "$to" && chown -R root:wheel /Library/NullMoth && chmod -R go-w /Library/NullMoth || stop "the folder for the firmware cannot be made"
for f in gsp_ga10x.bin ucodes_ga10x.bin gsp_tu10x.bin ucodes_tu10x.bin; do
  [ -f "$to/$f" ] && [ "$(sum "$to/$f")" = "$(want $f)" ] && continue
  [ "$(sum "$from/$f")" = "$(want $f)" ] || stop "$f is missing or not NVIDIA's"
  cp "$from/$f" "$to/$f" && chown root:wheel "$to/$f" && chmod 644 "$to/$f" && [ "$(sum "$to/$f")" = "$(want $f)" ] || stop "$f was not copied"
done
look() { perl -e 'alarm 30; exec @ARGV' /usr/bin/log show --start "$begin" --style compact --predicate 'process == "kernel" AND (eventMessage CONTAINS "NVRM" OR eventMessage CONTAINS "nvidia" OR eventMessage CONTAINS "nvkms")' 2>/dev/null </dev/null | cut -c12-24,40-400 | awk '{k=substr($0,14)} k!=last{print} {last=k}'; }
finish() { [ -z "$SUDO_USER" ] || chown "$SUDO_USER" "$out"; sync; }
echo "== $begin firmware in place" > "$out"; finish
for step in 1 2; do
  echo "Step $step of 2 ..."; echo "== asking for step $step at $(date +%T)" >> "$out"; finish; sleep 1
  build/nvidia-start $step 2>&1 | tee -a "$out"; ok=${PIPESTATUS[0]}; sleep 1; finish
  [ "$ok" = 0 ] || break; [ "${1:-}" != 1 ] || break
done
{ echo "== driver"; look | tail -400; echo "== registry"; ioreg -l -w0 2>/dev/null </dev/null | grep -E '"(nvrm-|VRAM,)[^"]*" =' | cut -c1-220 | sed 's/^[ |]*//' | sort -u
  echo "== heat $(sysctl -n debug.blade_fan_heat) fan $(sysctl -n debug.blade_fan_rpm) interrupts $(sysctl -n debug.nvrm_isr_count 2>/dev/null)"; } >> "$out"; finish
if running; then echo "PASS 2 REACHED (the driver's own mark)" >> "$out"; echo "THE NVIDIA CHIP IS RUNNING."; elif [ "${1:-}" = 1 ] && grep -q 'step 1: done (0)' "$out"; then echo "Step 1 worked."; else echo "It did not start; the reason is in the report."; fi
echo "DONE, tell Claude: done"
