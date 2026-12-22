#!/bin/bash
# Lets macOS's shared video helper use the chip for H.264: copies BladeVideo.bundle to /Library/Video/Plug-Ins. No restart.
#   sudo bash tools/install_video.sh            sudo bash tools/install_video.sh --remove
# Installs only what tools/plugin_test.sh films has passed, then checks through macOS; if that fails the plug-in is taken out again.
set -uo pipefail
stop() { echo; echo "STOPPED: $1"; exit 1; }
cd "$(dirname "$0")/.." || exit 1
test="${BLADE_TEST:-}"; to="$test/Library/Video/Plug-Ins"; mine="$to/BladeVideo.bundle"; from=build/video-plugin/BladeVideo.bundle; log=build/install-video.txt
[ -n "$test" ] || [ "$(id -u)" -eq 0 ] || stop "run it with sudo"
user="${SUDO_USER:-$(id -un)}"
fresh() { [ -n "$test" ] || killall VTDecoderXPCService 2>/dev/null; sleep 1; }      # macOS starts this helper again when a program needs it
out() { rm -rf "$mine" "$mine.new"; fresh; }
case "${1:-}" in
--remove) [ -d "$mine" ] || stop "it is not installed"; out; sync; echo "DONE: removed. macOS uses its own decoder again."; exit 0;;
"") ;; *) stop "unknown option $1";; esac
sum="$(cat $from/Contents/MacOS/BladeVideo $from/Contents/Frameworks/*.dylib | shasum -a 256 | cut -c1-16)"
grep -qx "ALL PASS films $sum" build/plugin-test-films.txt 2>/dev/null || stop "first this must end with ALL PASS:  bash tools/plugin_test.sh films"
codesign --verify --deep --strict "$from" || stop "the plug-in is damaged"
[ -d "$to" ] || stop "$to is missing"
rm -rf "$mine.new"; cp -R "$from" "$mine.new" || stop "could not copy"
[ -n "$test" ] || chown -R root:wheel "$mine.new"; chmod -R go-w,a+rX "$mine.new"; rm -rf "$mine"; mv "$mine.new" "$mine" || stop "could not put it in place"
sync; fresh; date > "$log"
as() { if [ -n "$test" ]; then "$@"; else sudo -u "$user" "$@"; fi; }
line() { as perl -e 'alarm 25; exec @ARGV' build/plugin-check build/clip-640.bin 2>&1 | grep '^plugin-check' | tee -a "$log"; }
got="$(line)"; echo "$got"; chown "$user" "$log" 2>/dev/null
if grep -q 'a91bd1ae4592b13d' <<<"$got" && grep -q 'THE CHIP' <<<"$got"; then echo; echo "DONE: installed. macOS decodes H.264 on the chip. To undo: sudo bash $PWD/tools/install_video.sh --remove"
else out; echo "taken out again" >> "$log"; sync; echo; echo "NOT USED: macOS did not take the chip, so the plug-in was removed again. Tell Claude: not used"; exit 1; fi
sync
