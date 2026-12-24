#!/bin/bash
# Starts Cyberpunk 2077 on the NVIDIA chip and keeps what it says in build/cyberpunk/. No sudo. The chip starts by itself (blade-nv-auto=1).
# start_cyberpunk.sh [1|2]   1, 2: trials for the blue icons (1: pictures get memory of their own; 2: also none placed in the game's own heaps)
cd "$(dirname "$0")/.." || exit 1
game="/Applications/Cyberpunk 2077/Cyberpunk2077.app/Contents/MacOS/Cyberpunk2077"; out=build/cyberpunk
[ -x "$game" ] || { echo "STOPPED: the game is not there"; exit 1; }
pgrep -xq Cyberpunk2077 && { echo "STOPPED: the game is open already"; exit 1; }
sysctl -n kern.bootargs | grep -q 'blade-nv-auto=1' || ioreg -w0 -r -c NVRMDisplay 2>/dev/null </dev/null | grep -q '"gpu-id"' || { echo "STOPPED: the NVIDIA chip is not running since the last restart. First: sudo bash $PWD/tools/start_nvidia.sh"; exit 1; }
defaults read -g BladeNvidiaApps 2>/dev/null | grep -q Cyberpunk2077 || { echo "STOPPED: Cyberpunk2077 is not in the NVIDIA list of Blade Select"; exit 1; }
# The game asks GOG Galaxy (port 9977 of this machine) who plays and whether Phantom Liberty is owned. Without it, saves made with Phantom Liberty are refused.
if ! nc -z 127.0.0.1 9977 2>/dev/null; then
  echo "Opening GOG Galaxy first. Leave it open while you play."; open -g -a "GOG Galaxy" || echo "NOTE: GOG Galaxy could not be opened"
  for i in $(seq 60); do nc -z 127.0.0.1 9977 2>/dev/null && break; sleep 1; done
  if nc -z 127.0.0.1 9977 2>/dev/null; then sleep 10; else echo "NOTE: GOG Galaxy does not answer. Saves with Phantom Liberty may not load."; fi
fi
mkdir -p "$out"; log="$out/$(date +%H%M%S).txt"; cd "$(dirname "$game")/../../.." || exit 1
new="${BLADE_TRY_TRANSLATOR:-$OLDPWD/build/new-translator}"      # room for 1 GB of translated code; the installed one (256 MB) is full before the menu, and the game crawls
if [ -s "$new/libhao.dylib" ] && [ -s "$new/libhao_identity.dylib" ]; then export DYLD_LIBRARY_PATH="$new"; fi
# The driver's profile for this game is for 8 GB cards; on 4 GB the memory ran out (nvRes 0x51), the chip faulted and the game crashed. What the processor writes stays in normal memory.
export NVMTL_PROCESS_ENV=1 NVK_LOCAL_MAP_SYSMEM=1 NVMTL_SHARED_VRAM=0 NVMTL_LOG_PATH="$OLDPWD/${log%.txt}.nvmtl.log"
case "${1:-}" in 1|2) export NVMTL_IMAGE_POOL=0 NVMTL_PRIVATE_POOL=0;; esac
[ "${1:-}" != 2 ] || export NVMTL_NO_HEAPTEX_PLACE=1 NVMTL_NO_HEAP_ALIAS=1
nohup "$game" > "$OLDPWD/$log" 2>&1 &
echo "Cyberpunk is starting on the NVIDIA chip. The first start can take several minutes."
