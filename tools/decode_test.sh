#!/bin/bash
# The chip's H.264 decoder against macOS's own, on two small test clips. No sudo. Nothing is shown on the screen or installed.
# One picture first; each later step runs only if the one before did not fail in the driver. Result: build/decode-test.txt
cd "$(dirname "$0")/.." || exit 1
lib=/Library/GPUBundles/BladeMetal.bundle/Contents/Frameworks/libvulkan_intel.dylib
out=build/decode-test.txt
for f in build/decode-check build/list_engine.dylib build/clip-640.bin build/clip-1080.bin "$lib"; do [ -r "$f" ] || { echo "missing: $f"; exit 1; }; done
date > "$out"; sync
one() {
  echo "== $1, $2 pictures" | tee -a "$out"; sync
  # set by perl itself: macOS drops the setting when a program of its own (perl, env) is started with it
  perl -e 'alarm 25; $ENV{DYLD_INSERT_LIBRARIES}=shift; exec {$ARGV[0]} @ARGV' "$PWD/build/list_engine.dylib" "$PWD/build/decode-check" run "$1" "$lib" "$2" 2>&1 | grep -vE '^(MESA|metal2vulkan):' | tee -a "$out"
  code=${PIPESTATUS[0]}; sync
  if [ "$code" -ge 128 ] || tail -3 "$out" | grep -qE 'FAIL: |does not start'; then echo "STOPPED (code $code)" | tee -a "$out"; echo "DONE, tell Claude: done"; exit 1; fi
}
one build/clip-640.bin 1
one build/clip-640.bin 60
one build/clip-1080.bin 40
echo "DONE, tell Claude: done"
