#!/bin/bash
# Starts one application with its graphics on the NVIDIA chip. Everything else stays on the Intel chip, and so does this application the next time it is opened as usual.
# The chip must be running (tools/start_nvidia.sh). usage: bash tools/nvidia_app.sh "/Applications/Name.app"        report: build/nvidia-app.txt
cd "$(dirname "$0")/.." || exit 1
R=$PWD; L=$R/build/nvk/good/libvulkan_nouveau.dylib; O=$R/build/nvidia-app.txt; A=$1; C=$HOME/Library/Caches/blade-nvidia
[ "$(id -u)" != 0 ] || { echo "STOPPED: please run it without sudo"; exit 1; }
[ -d "$A" ] || { echo "STOPPED: no such application: $A"; exit 1; }
[ -f "$L" ] || { echo "STOPPED: $L is missing"; exit 1; }
n=$(sysctl -n debug.nvrm_isr_count 2>/dev/null || echo 0)
[ "$n" -gt 0 ] || { echo "STOPPED: the NVIDIA chip is not running. Start it first:"; echo "sudo bash $R/tools/start_nvidia.sh"; exit 1; }
E=$(/usr/bin/plutil -extract CFBundleExecutable raw "$A/Contents/Info.plist") || exit 1
if pgrep -xf "$A/Contents/MacOS/$E.*" >/dev/null; then echo "STOPPED: $E is already open. Please quit it first."; exit 1; fi
mkdir -p "$C"; from=$(date '+%Y-%m-%d %H:%M:%S'); : > "$O.said"
echo "== $from $A, interrupts $n heat $(sysctl -n debug.blade_fan_heat)" > "$O"
/usr/bin/open -n --env "XNU_CPU_METAL_DRIVER=$L" --env "XNU_CPU_METAL_CACHE_DIR=$C" --stdout "$O.said" --stderr "$O.said" "$A" || { echo "STOPPED: it did not open"; exit 1; }
echo "$E is starting. Looking for 30 seconds whether it uses the NVIDIA chip..."
used=
for i in $(seq 15); do
  sleep 2; p=$(pgrep -f "$A/Contents/" | tr '\n' ' ')
  [ -z "$used" ] && grep -q '^nvrm' "$O.said" && { used=1; echo "YES: $E draws with the NVIDIA chip."; }
done
[ -n "$p" ] || echo "$E is not running any more."
[ -n "$used" ] || echo "Not so far: it has not asked for Metal yet, or it cannot use the chip. The report shows which."
{ echo "used: ${used:-no}, processes: $p, interrupts $(sysctl -n debug.nvrm_isr_count) heat $(sysctl -n debug.blade_fan_heat)"; echo "== said"; head -c 20000 "$O.said"; echo "== log"
  perl -e 'alarm 25; exec {$ARGV[0]} @ARGV' /usr/bin/log show --start "$from" --style compact --predicate 'eventMessage CONTAINS "XnuCpuMetal" OR (process == "kernel" AND (eventMessage CONTAINS "NVRM" OR eventMessage CONTAINS "Sandbox"))' 2>/dev/null </dev/null \
    | grep -vE '>nv_|pages ok|map fd' | cut -c12-280 | tail -80; } >> "$O"
echo "The report is in $O (what the application says later is in $O.said)"
