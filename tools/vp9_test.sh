#!/bin/bash
# The chip's VP9 decoder against Safari's own, on four small test clips; then H.264 again, whose code was touched. No sudo, nothing installed.
# One picture first. It stops at once if the chip does not answer. Result: build/vp9-test.txt
cd "$(dirname "$0")/.." || exit 1
lib="$PWD/build/video-plugin/libblade_video.dylib"; out=build/vp9-test.txt; c=build/clips-vp9; bad=0
for f in build/vp9-check build/decode-check.new build/clip-640.bin "$lib" $c/vp9-{hidden-640x368,640x368,322x242,1920x1080}.bin $c/ref-{640x368,322x242,1920x1080}.nv12; do [ -r "$f" ] || { echo "missing: $f"; exit 1; }; done
date > "$out"; sync
one() {
  echo "== $1" | tee -a "$out"; sync; shift
  perl -e 'alarm 40; exec {$ARGV[0]} @ARGV' "$@" 2>&1 | grep -E '^(vp9|decode)-check' | tee -a "$out"; code=${PIPESTATUS[0]}; sync
  grep -q PASS < <(tail -1 "$out") && return
  bad=1
  if [ "$code" -ge 128 ] || ! grep -q ' wrong' < <(tail -1 "$out"); then echo "STOPPED (code $code)" | tee -a "$out"; echo "DONE, tell Claude: done"; exit 1; fi
}
one "VP9, one picture" build/vp9-check $c/vp9-640x368.bin $c/ref-640x368.nv12 "$lib" 1
one "VP9 640x368" build/vp9-check $c/vp9-640x368.bin $c/ref-640x368.nv12 "$lib"
one "VP9 with hidden pictures" build/vp9-check $c/vp9-hidden-640x368.bin $c/ref-640x368.nv12 "$lib"
one "VP9 322x242" build/vp9-check $c/vp9-322x242.bin $c/ref-322x242.nv12 "$lib"
one "VP9 1920x1080" build/vp9-check $c/vp9-1920x1080.bin $c/ref-1920x1080.nv12 "$lib"
one "H.264 again" build/decode-check.new run build/clip-640.bin "$lib" 60
[ $bad = 0 ] && echo "ALL PASS" | tee -a "$out" || echo "NOT ALL RIGHT" | tee -a "$out"
sync; echo "DONE, tell Claude: done"
