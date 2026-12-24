#!/bin/bash
# Starts Frostpunk with our probe (build/frost/probe.dylib), which saves the steps of a few pictures into build/frost/shots, and closes it after 100 s. No sudo.
cd "$(dirname "$0")/.." || exit 1
app=/Applications/Frostpunk.app/Contents/MacOS/Frostpunk; out=$PWD/build/frost/shots
[ -x "$app" ] && [ -s build/frost/probe.dylib ] || { echo "STOPPED: the game or the probe is missing"; exit 1; }
pgrep -xq Frostpunk && { echo "STOPPED: quit Frostpunk first (Cmd+Q)"; exit 1; }
mkdir -p "$out" && rm -f "$out"/f*.ppm "$out"/log.txt
FP_OUT=$out FP_AT=${1:-60,300,1000,2000} DYLD_INSERT_LIBRARIES=$PWD/build/frost/probe.dylib "$app" > "$out/game.txt" 2>&1 & game=$!
echo "The game starts and closes by itself after about 100 seconds. Leave it alone meanwhile."
for i in $(seq 100); do sleep 1; kill -0 $game 2>/dev/null || break; done
kill $game 2>/dev/null; sleep 3; kill -9 $game 2>/dev/null
echo "DONE: $(ls "$out"/f*.ppm 2>/dev/null | wc -l | tr -d ' ') pictures saved."
