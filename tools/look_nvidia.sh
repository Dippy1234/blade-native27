#!/bin/bash
# What the NVIDIA driver reports since the start. Only reads.      sudo bash tools/look_nvidia.sh       Result: build/nvidia-look.txt
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld
cd "$(dirname "$0")/.." || exit 1
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
out=build/nvidia-look.txt; log="${BLADE_LOG:-/private/var/db/blade-boot.log}"
{ echo "== $(date '+%F %T'), up since $(sysctl -n kern.boottime | sed 's/.*} //')"
  echo "== registry"; ioreg -l -w0 -r -c NVRM 2>/dev/null </dev/null | grep -E '"(nvrm|NVRM)[^"]*" =|\+-o NVRM' | cut -c1-220 | head -40
  ioreg -l -w0 2>/dev/null </dev/null | grep -E '"nvrm-(claimed|probe|bar1-placed|aspm)" =|"model" = <"NVIDIA' | cut -c1-160 | sort | uniq -c
  echo "== driver"; perl -e 'alarm 45; exec @ARGV' /usr/bin/log show --last boot --style compact --predicate 'process == "kernel" AND (eventMessage CONTAINS "NVRM" OR eventMessage CONTAINS "nvidia")' 2>/dev/null </dev/null | cut -c12-24,40-330 | head -120
  echo "== start-up log"; LC_ALL=C grep -aiE 'nvrm|nvidia' "$log" | cut -c1-260 | head -60
  before=/private/var/db/blade-boot.before.log; echo "== the start before (its last lines)"
  [ ! -s "$before" ] || { LC_ALL=C grep -aE 'NVRM|nvidia|panic|blade-gpu: HUNG' "$before" | cut -c1-260 | tail -60; echo "-- the very end"; tail -c 3000 "$before" | LC_ALL=C tr -cd '\11\12\15\40-\176' | tail -25 | cut -c1-260; }
  echo "== heat $(sysctl -n debug.blade_fan_heat) fan $(sysctl -n debug.blade_fan_rpm)"; } > "$out"
[ -z "$SUDO_USER" ] || chown "$SUDO_USER" "$out"; sync
if grep -q 'bar1: PLACED' "$out"; then echo "The memory window is placed."; elif grep -q 'NVRM' "$out"; then echo "The driver ran, but the window is not placed."; else echo "No word from the driver (is the chip on in the BIOS?)."; fi
echo "DONE, tell Claude: done"
