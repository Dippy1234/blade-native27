#!/bin/bash
# The chip decodes H.264 in Safari and in macOS's shared video helper: our graphics driver offers the decoder there. No kernel, no restart.
#   sudo bash tools/install_safari_video.sh          sudo bash tools/install_safari_video.sh --undo
# First the decoder runs on the chip under Safari's rules, on eight clips, against macOS's own. Then five files go in place, and Metal is tried;
# if that fails the old driver comes back by itself. Running programs keep what they have until they start again. Result: build/safari-video.txt
set -uo pipefail
cd "$(dirname "$0")/.." || exit 1
log=build/safari-video.txt
stop() { echo; echo "STOPPED: $1" | tee -a "$log"; sync; exit 1; }
test="${BLADE_TEST:-}"; c="$test/Library/GPUBundles/BladeMetal.bundle/Contents"; at="$c/MacOS/BladeMetal"; from=build/driver/video; more="libblade_adapter.dylib libblade_system.dylib libblade_video.dylib BladeVideo.dylib"
keep="$test/Library/Application Support/BladeGPU/BladeMetal.before"
was=08a09247d44321f775c35d83385fdbfc023a79111bcb9db873636d483762c1b1
list='64f2783889d6f435e4ddf85065cab55c6a57de60af1d9a44a5f1b64fef0b8c06  BladeMetal
a90e40c8f07eaf739cc357e46f78e7810b1937df8bb32599cc2725e93bf993cc  BladeVideo.dylib
8eaa8c3e307b100183f2e56e61055984c8c6d73cc0d8e48115071372c07d5b8a  libblade_adapter.dylib
17001c81fb6e2c32d20fbc2fd1b6b05371202016b7c85cbae7252e12c172114b  libblade_system.dylib
153fd7e962198d133435e55831d3927447cf405e7a5680a51f8f2603a9d65e86  libblade_video.dylib'
sum() { shasum -a 256 "$1" 2>/dev/null | cut -c1-64; }
[ -n "$test" ] || [ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
want() { awk -v n="$1" '$2==n{print $1}' <<<"$list"; }
put() { rm -f "$2.new"; cp "$1" "$2.new" && { [ -n "$test" ] || chown root:wheel "$2.new"; } && chmod 755 "$2.new" && [ "$(sum "$2.new")" = "$3" ] && mv "$2.new" "$2"; }     # a new file, never over the old one
as() { if [ -n "$test" ]; then "$@"; else sudo -u "${SUDO_USER:?}" "$@"; fi; }
helper() { [ -n "$test" ] || killall VTDecoderXPCService 2>/dev/null; true; }
back() { [ "$(sum "$keep")" = "$was" ] && put "$keep" "$at" "$was" && for f in $more; do rm -f "$c/Frameworks/$f"; done; sync; helper; }
case "${1:-}" in
--undo) [ "$(sum "$at")" != "$was" ] || stop "it is not installed"; back; [ "$(sum "$at")" = "$was" ] || stop "could not put the old driver back"
  echo "DONE: removed. Quit Safari and open it again."; exit 0;;
"") ;; *) stop "unknown option $1";; esac
date > "$log"; [ -n "$test" ] || chown "$SUDO_USER" "$log"
[ "$(sum "$at")" != "$(want BladeMetal)" ] || stop "it is installed already"
[ "$(sum "$at")" = "$was" ] || stop "the installed driver is not the one this was made for"
for f in BladeMetal $more; do [ "$(sum "$from/$f")" = "$(want "$f")" ] || stop "$f is damaged"; done
if [ -z "${BLADE_NO_CHIP:-}" ]; then
  run() { as env -u DYLD_INSERT_LIBRARIES BLADE_VIDEO_SAY=1 BLADE_BUILD="$PWD/build" ${box:+BLADE_BOX="$PWD/build/safari_box.dylib"} perl -e 'alarm 25; exec {$ARGV[0]} @ARGV' "$PWD/build/plugin-check-here" "$@" 2>&1 | grep -E '^(BladeVideo|plugin-check|safari_box)'; }
  for clip in build/clip-640.bin build/clip-1080.bin build/clips/*.bin; do
    box=; a="$(run "$clip")"; box=1; b="$(run "$clip" "" "$PWD/build/video-plugin/BladeVideo.dylib")"; echo "== $clip"$'\n'"$b" >> "$log"; sync
    x="$(sed -n 's/.*sum //p' <<<"$a")"; y="$(sed -n 's/.*sum //p' <<<"$b")"
    grep -q 'THE CHIP' <<<"$b" && grep -q "under Safari's rules" <<<"$b" && [ -n "$x" ] && [ "$x" = "$y" ] || stop "$(basename "$clip") was not right; nothing was changed"
    echo "$(basename "$clip"): the chip, every pixel equal" | tee -a "$log"
  done
fi
mkdir -p "$(dirname "$keep")"; cp "$at" "$keep"; [ "$(sum "$keep")" = "$was" ] || stop "could not keep the old driver"
for f in $more; do put "$from/$f" "$c/Frameworks/$f" "$(want "$f")" || { back; stop "could not copy $f; all is as before"; }; done
put "$from/BladeMetal" "$at" "$(want BladeMetal)" || { back; stop "could not put the driver in place; all is as before"; }
sync; helper
if [ -z "${BLADE_NO_CHIP:-}" ]; then
  m="$(as perl -e 'alarm 60; exec {$ARGV[0]} @ARGV' "/Library/Application Support/BladeGPU/metal-check" 2>&1)"; code=$?; tail -8 <<<"$m" >> "$log"
  [ $code = 0 ] && ! grep -q FAIL <<<"$m" || { back; stop "the graphics check failed; the old driver is back"; }
  echo "graphics check: fine" | tee -a "$log"
fi
sync; echo; echo "DONE: installed. Quit Safari (Command-Q) and open it again. To undo: sudo bash $PWD/tools/install_safari_video.sh --undo" | tee -a "$log"
