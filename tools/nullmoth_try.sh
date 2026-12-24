#!/bin/bash
# NullMoth's Metal driver on the NVIDIA chip, for the test programs alone. No sudo, nothing is installed, the screen stays with the Intel chip.
# The chip must be running (sudo bash tools/start_nvidia.sh). usage: bash tools/nullmoth_try.sh [window]        window: a real window, and the mesh shader that hung once, repeated. report: build/nullmoth-try.txt
cd "$(dirname "$0")/.." || exit 1
R=$PWD; B=$R/build/nullmoth-metal/NVMTL.bundle; O=$R/build/nullmoth-try.txt; T=$R/build/nullmoth-metal/try; C="/Library/Application Support/BladeGPU/metal-check"
[ "$(id -u)" != 0 ] || { echo "STOPPED: please run it without sudo"; exit 1; }
for f in "$B/Contents/MacOS/BladeMetal" "$B/Contents/MacOS/libvulkan_nouveau.dylib" build/metal-more build/metal-classic build/metal-window build/photo-booth-work/swap.dylib "$C"; do [ -f "$f" ] || { echo "STOPPED: $f is missing"; exit 1; }; done
[ -n "${BLADE_DRY:-}" ] || [ "$(sysctl -n debug.nvrm_isr_count 2>/dev/null || echo 0)" -gt 0 ] || { echo "STOPPED: the NVIDIA chip is not running. Start it first:"; echo "sudo bash $R/tools/start_nvidia.sh"; exit 1; }
rm -rf "$T"; mkdir -p "$T/cache"; from=$(date '+%Y-%m-%d %H:%M:%S')
echo "== $from heat $(sysctl -n debug.blade_fan_heat 2>/dev/null)" > "$O"
try() {   # name of the log, program, words
  local log=$1; shift
  NVRM_FLUSH_TIMEOUT_MS=8000 NVMTL_ENABLE=1 NVMTL_TILE_SHADING=1 NVMTL_ICD_LIB=${BLADE_DRY:-$B/Contents/MacOS/libvulkan_nouveau.dylib} NVMTL_LOG_PATH=$T/$log.log MESA_SHADER_CACHE_DIR=$T/cache NEWP=$B \
    perl -e 'alarm 25; $ENV{DYLD_INSERT_LIBRARIES}=shift; exec {$ARGV[0]} @ARGV' "$R/build/photo-booth-work/swap.dylib" "$@" > "$T/$log.txt" 2>&1
  local c=$?
  grep -E '^(more|classic|metal-check|window)' "$T/$log.txt" | tee -a "$O"
  [ $c -le 1 ] || echo "$log: THE PROGRAM ENDED BY ITSELF (code $c)" | tee -a "$O"
  return $c
}
again() {   # one test five times; no further once it hung
  local n=$1 good=0; shift
  for i in 1 2 3 4 5; do try $n$i "$@" > /dev/null; c=$?; [ $c -le 1 ] || { echo "$n: number $i of 5 HUNG OR CRASHED (code $c)" | tee -a "$O"; return; }; grep -qE 'mesh shaders?: right' "$T/$n$i.txt" && good=$((good + 1)); done
  echo "$n: right $good of 5 times" | tee -a "$O"
}
if [ "${1:-}" = window ]; then
  echo "== 1. a window for three seconds (a turning triangle)"; try window build/metal-window
  echo "== 2. the mesh shader of today's last run"; again mesh-new build/metal-more mesh2
  echo "== 3. the mesh shader that hung"; again mesh-old build/metal-classic run
elif echo "== 1. one small calculation"; try compute build/metal-more compute; then
  echo "== 2. the new features"; for k in parallel tess table rays icompute idraw mesh1; do try $k build/metal-more $k; done
  echo "== 3. tile, indirect draws, memory"; try classic build/metal-classic run nomesh
  echo "== 4. the general test"; try check "$C"
  echo "== 5. the one that hung last time (it is stopped after 25 seconds at most)"; try mesh2 build/metal-more mesh2
else echo "The small calculation failed, so the rest was not tried." | tee -a "$O"; fi
{ echo "== heat $(sysctl -n debug.blade_fan_heat 2>/dev/null)"; for f in "$T"/*.log; do echo "== $(basename "$f")"; tail -60 "$f" | cut -c1-300; done
  echo "== other words"; cat "$T"/*.txt | grep -vE '^(more|classic|metal-check|window)' | sort | uniq -c | sort -rn | head -30 | cut -c1-300
  echo "== kernel"; perl -e 'alarm 25; exec {$ARGV[0]} @ARGV' /usr/bin/log show --start "$from" --style compact --predicate 'process == "kernel" AND eventMessage CONTAINS "NVRM"' 2>/dev/null </dev/null | grep -iE 'xid|error|fault|fail' | cut -c12-260 | tail -30; } >> "$O"
sync; echo; echo "Finished. The report is in $O"
