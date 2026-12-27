#!/bin/bash
# Safari may use VP9 again (YouTube above 1080p): the same decoder, which now also makes macOS say that the chip does it. No kernel, no restart.
#   sudo bash tools/install_4k.sh          sudo bash tools/install_4k.sh --undo
# First the new file decodes six clips on the chip under Safari's rules, every pixel compared; only then is it put in place. Result: build/install-4k.txt
set -uo pipefail
cd "$(dirname "$0")/.." || exit 1
new=84da40085194f723ea9126229b1924fec24a8aeb7b7f1916624346e846bcfd0a
old=a90e40c8f07eaf739cc357e46f78e7810b1937df8bb32599cc2725e93bf993cc
log=build/install-4k.txt; from="$PWD/build/video-plugin-4k/BladeVideo.dylib"
stop() { echo; echo "STOPPED: $1" | tee -a "$log"; sync; exit 1; }
test="${BLADE_TEST:-}"; f="$test/Library/GPUBundles/BladeMetal.bundle/Contents/Frameworks/BladeVideo.dylib"; keep="$test/Library/Application Support/BladeGPU/BladeVideo.before-4k"
[ -n "$test" ] || [ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
sum() { shasum -a 256 "$1" 2>/dev/null | cut -c1-64; }
put() { rm -f "$2.new"; cp "$1" "$2.new" && { [ -n "$test" ] || chown root:wheel "$2.new"; } && chmod 755 "$2.new" && [ "$(sum "$2.new")" = "$3" ] && mv "$2.new" "$2"; }     # a new file, never over the old one
helper() { [ -n "$test" ] || killall VTDecoderXPCService 2>/dev/null; true; }
case "${1:-}" in
--undo) [ "$(sum "$f")" = "$new" ] || stop "it is not installed"; [ "$(sum "$keep")" = "$old" ] || stop "the old file is missing"
  put "$keep" "$f" "$old" || stop "could not put the old file back"; sync; helper; echo "DONE: removed; YouTube stops at 1080p again. Quit Safari (Command-Q) and open it again."; exit 0;;
"") ;; *) stop "unknown option $1";; esac
date > "$log"; [ -n "$test" ] || chown "$SUDO_USER" "$log"
[ "$(sum "$f")" != "$new" ] || stop "it is installed already"
[ "$(sum "$f")" = "$old" ] || stop "the installed file is not the one this was made for"
[ "$(sum "$from")" = "$new" ] || stop "the new file is damaged"
run() { sudo -u "${SUDO_USER:?}" env -u DYLD_INSERT_LIBRARIES BLADE_VIDEO_SAY=1 BLADE_BUILD="$PWD/build" BLADE_BOX="$box" perl -e 'alarm 40; exec {$ARGV[0]} @ARGV' "$@" 2>&1 | grep -E '^(BladeVideo|vp9-plugin-check|plugin-check|safari_box)'; }
if [ -z "${BLADE_NO_CHIP:-}" ]; then
  lib="$PWD/build/video-plugin-4k/BladeVideo.dylib"; [ "$(sum "$lib")" = "$new" ] || stop "the file to test is another one"
  box="$PWD/build/safari_box.dylib"
  for n in 640x368 hidden-640x368 322x242 1920x1080; do
    s="$(run "$PWD/build/vp9-plugin-check" build/clips-vp9/vp9-$n.bin build/clips-vp9/ref-${n#hidden-}.nv12 "$lib" other)"; echo "== VP9 $n"$'\n'"$s" >> "$log"; sync
    grep -q "under Safari's rules" <<<"$s" && grep -q '^vp9-plugin-check: PASS' <<<"$s" || stop "VP9 $n was not right; nothing was changed"
    echo "VP9 $n: the chip, every pixel equal" | tee -a "$log"
  done
  for clip in build/clip-640.bin build/clip-1080.bin; do
    a="$(box= ; sudo -u "$SUDO_USER" env -u DYLD_INSERT_LIBRARIES perl -e 'alarm 25; exec {$ARGV[0]} @ARGV' "$PWD/build/plugin-check-here" "$clip" 2>&1 | grep '^plugin-check')"; b="$(run "$PWD/build/plugin-check-here" "$clip" "" "$lib")"; echo "== $clip"$'\n'"$b" >> "$log"; sync
    x="$(sed -n 's/.*sum //p' <<<"$a")"; y="$(sed -n 's/.*sum //p' <<<"$b")"
    grep -q 'THE CHIP' <<<"$b" && [ -n "$x" ] && [ "$x" = "$y" ] || stop "H.264 $(basename "$clip") was not right; nothing was changed"
    echo "H.264 $(basename "$clip" .bin): the chip, every pixel equal" | tee -a "$log"
  done
fi
put "$f" "$keep" "$old" || stop "could not keep the old file; nothing was changed"
put "$from" "$f" "$new" || stop "could not put the new file in place; the old one is still there"
sync; helper
echo; echo "DONE: installed. Quit Safari (Command-Q) and open it again. To undo: sudo bash $PWD/tools/install_4k.sh --undo" | tee -a "$log"
