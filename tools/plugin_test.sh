#!/bin/bash
# The video plug-in through macOS's own video system, inside a test program. No sudo, nothing installed or shown. Result: build/plugin-test.txt
cd "$(dirname "$0")/.." || exit 1
x="$PWD/build/video-plugin/BladeVideo.bundle/Contents/MacOS/BladeVideo"; out=build/plugin-test${1:+-$1}.txt; bad=0
for f in "$x" build/plugin-check-here build/clip-640.bin build/clip-1080.bin; do [ -r "$f" ] || { echo "missing: $f"; exit 1; }; done
date > "$out"; sync
run() { BLADE_VIDEO_SAY=1 perl -e 'alarm 25; exec @ARGV' build/plugin-check-here "$@" 2>&1 | grep -E '^(BladeVideo|plugin-check)' | tee -a "$out"; code=${PIPESTATUS[0]}; sync; }
sum() { tail -1 "$out" | sed -n 's/.*sum //p'; }
clips=(build/clip-640.bin build/clip-1080.bin); [ "$1" = films ] && clips=(build/clips/*.bin)       # films: pieces of real films, other encoders
for clip in "${clips[@]}"; do
  echo "== $clip, macOS alone" | tee -a "$out"; run "$clip"; a=$(sum)
  echo "== $clip, with the plug-in" | tee -a "$out"; sync; run "$clip" "" "$x"; b=$(sum)
  if [ "$code" = 0 ] && [ -n "$a" ] && [ "$a" = "$b" ] && tail -7 "$out" | grep -qE '^BladeVideo: start [0-9x]+: 0 '; then echo "PASS: the chip decoded it, every pixel equal" | tee -a "$out"
    tail -3 "$out" | grep -q 'THE CHIP' || echo "NOTE: macOS does not call it hardware yet" | tee -a "$out"
  else echo "FAIL (code $code)" | tee -a "$out"; bad=1; [ "$1" = films ] && [ "$code" = 0 ] && continue; break; fi
done
[ $bad = 0 ] && echo "ALL PASS ${1:-clips} $(cat build/video-plugin/BladeVideo.bundle/Contents/MacOS/BladeVideo build/video-plugin/BladeVideo.bundle/Contents/Frameworks/*.dylib | shasum -a 256 | cut -c1-16)" | tee -a "$out"; sync
echo "DONE, tell Claude: done"
