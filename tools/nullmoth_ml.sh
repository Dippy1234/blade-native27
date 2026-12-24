#!/bin/bash
# Machine learning (Metal Performance Shaders Graph) with NullMoth's driver on the NVIDIA chip, each step's answer beside the Intel chip's. No sudo, nothing is installed.
# The chip must be running (sudo bash tools/start_nvidia.sh). usage: bash tools/nullmoth_ml.sh        report: build/nullmoth-ml.txt
cd "$(dirname "$0")/.." || exit 1
R=$PWD; B=$R/build/nullmoth-metal/NVMTL.bundle; O=$R/build/nullmoth-ml.txt; T=$R/build/nullmoth-metal/ml
[ "$(id -u)" != 0 ] || { echo "STOPPED: please run it without sudo"; exit 1; }
[ -n "${BLADE_DRY:-}" ] || [ "$(sysctl -n debug.nvrm_isr_count 2>/dev/null || echo 0)" -gt 0 ] || { echo "STOPPED: the NVIDIA chip is not running. Start it first:"; echo "sudo bash $R/tools/start_nvidia.sh"; exit 1; }
exec 2>/dev/null     # the shell reports every program that ends by itself; the result says so too
rm -rf "$T"; mkdir -p "$T/cache" "$T/tmp"; from=$(date '+%Y-%m-%d %H:%M:%S'); echo "== $from" > "$O"; bad=0 good=0
nv() { local log=$1; shift
  TMPDIR=$T/tmp/ NVMTL_ENABLE=1 NVMTL_LINK_DUMP=$T/$log NVMTL_AIR_DUMP=$T/$log NVMTL_ICD_LIB=${BLADE_DRY:-$B/Contents/MacOS/libvulkan_nouveau.dylib} NVMTL_LOG_PATH=$T/$log.log MESA_SHADER_CACHE_DIR=$T/cache NEWP=$B \
    perl -e 'alarm 70; $ENV{DYLD_INSERT_LIBRARIES}=shift; exec {$ARGV[0]} @ARGV' "$R/build/photo-booth-work/swap.dylib" "$@" > "$T/$log.txt" 2>&1; }
result() {   # name, 1 when right, words
  if [ "$2" = 1 ]; then good=$((good + 1)); echo "right  $3" | tee -a "$O"; else bad=$((bad + 1)); echo "WRONG  $3" | tee -a "$O"; fi; }
for i in $(seq 0 51); do [ -z "${BLADE_DRY:-}" ] || break; perl -e 'alarm 40; exec {$ARGV[0]} @ARGV' build/mps-ops $i run > "$T/intel$i.txt" 2>&1; done &      # the Intel chip's answers meanwhile
for i in 0 1 3 4 5 7 2 6; do [ $bad -lt 12 ] || break
  nv conv$i build/mps-conv run $i; c=$?; l=$(grep -E '^conv: (right|WRONG)' "$T/conv$i.txt" | tail -1)
  case "$l" in *right*) result conv$i 1 "convolution $i";; *) result conv$i 0 "convolution $i: ${l:-no answer} (code $c)";; esac; done
wait
for i in $(seq 0 12) $(seq 15 32) $(seq 35 51) 14 34 13 33; do [ $bad -lt 12 ] || { echo "Twelve wrong: the rest was not tried." | tee -a "$O"; break; }
  nv op$i build/mps-ops $i run; c=$?; a=$(grep -oE 'answer .*' "$T/op$i.txt"); b=$(grep -oE 'answer .*' "$T/intel$i.txt" 2>/dev/null); n=$(grep -ohE '^ops: [^:]*:' "$T/intel$i.txt" "$T/op$i.txt" 2>/dev/null | head -1 | cut -c6- | tr -d :)
  if perl -e '($x,$y)=@ARGV; @x=split / /,$x; @y=split / /,$y; exit 1 if @x!=5 || @y!=5 || $x[1]!=$y[1]; $m=abs($y[3])*0.01+1e-3; exit 1 if abs($x[2]-$y[2])>$m || abs($x[3]-$y[3])>$m || abs($x[4]-$y[4])>13*$m; exit($x[3]==$x[3] ? 0 : 1)' "$a" "$b"; then result op$i 1 "$n"
  else result op$i 0 "$n: NVIDIA ${a:-no answer} (code $c), Intel ${b:-no answer}"; fi; done
echo "$good right, $bad wrong" | tee -a "$O"
{ for f in $(grep -lE 'FAULT|nvrm: .*fault|assert|WRONG|FAILED' "$T"/conv*.txt "$T"/op*.txt 2>/dev/null); do echo "== $(basename "$f")"; grep -vE 'metal2vulkan:|^MESA' "$f" | cut -c1-500 | tail -12; done
  echo "== kernel"; perl -e 'alarm 25; exec {$ARGV[0]} @ARGV' /usr/bin/log show --start "$from" --style compact --predicate 'process == "kernel" AND eventMessage CONTAINS "NVRM"' 2>/dev/null </dev/null | grep -iE 'xid|error|fault|fail' | cut -c12-260 | tail -30; } >> "$O"
sync; echo; echo "Finished. The report is in $O"
