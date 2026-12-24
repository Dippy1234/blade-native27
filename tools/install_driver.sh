#!/bin/bash
# One file of our graphics driver, changed so that Safari's graphics program finds the GPU (gpu_payload.for_safari). No kernel, no restart.
#   sudo bash tools/install_driver.sh          sudo bash tools/install_driver.sh --undo
# Tries the new file on the chip first (3 small pictures). Running programs keep the old one until they are started again.
set -uo pipefail
stop() { echo; echo "STOPPED: $1"; exit 1; }
cd "$(dirname "$0")/.." || exit 1
test="${BLADE_TEST:-}"; at="$test/Library/GPUBundles/BladeMetal.bundle/Contents/Frameworks/libvulkan_intel.dylib"; new=build/driver/libvulkan_intel.dylib
keep="$test/Library/Application Support/BladeGPU/libvulkan_intel.before"
was=830c0a53f7d3625b2e7ed5cbb49e7493ea0aec66cdf2843cb510d6dcbffacba3
now=195b53219ca252850ee964cf53361c71accd3e4327f1ab276ee432aef5116140
sum() { shasum -a 256 "$1" 2>/dev/null | cut -c1-64; }
[ -n "$test" ] || [ "$(id -u)" -eq 0 ] || stop "run it with sudo"
put() { cp "$1" "$at.new" && { [ -n "$test" ] || chown root:wheel "$at.new"; } && chmod 755 "$at.new" && [ "$(sum "$at.new")" = "$2" ] && mv "$at.new" "$at" && sync; }     # whole or not at all
case "${1:-}" in
--undo) [ "$(sum "$at")" != "$was" ] || stop "the old file is in place already"; [ "$(sum "$keep")" = "$was" ] || stop "the kept file is missing or damaged"
  put "$keep" "$was" || stop "could not put it back"; echo "DONE: the old driver file is back. Quit Safari and open it again."; exit 0;;
"") ;; *) stop "unknown option $1";; esac
[ "$(sum "$at")" != "$now" ] || stop "it is installed already"
[ "$(sum "$at")" = "$was" ] || stop "the installed driver is not the one this was made for"
[ "$(sum "$new")" = "$now" ] || stop "the new file is damaged"
as() { if [ -n "$test" ]; then "$@"; else sudo -u "${SUDO_USER:?}" "$@"; fi; }
if [ -z "${BLADE_NO_CHIP:-}" ]; then
  said="$(as perl -e 'alarm 25; $ENV{DYLD_INSERT_LIBRARIES}=shift; exec {$ARGV[0]} @ARGV' "$PWD/build/list_engine.dylib" "$PWD/build/decode-check" run build/clip-640.bin "$PWD/$new" 3 2>&1)"
  grep -q 'PASS: 3 pictures, 0 wrong' <<<"$said" || { grep decode-check <<<"$said" | tail -3; stop "the new file failed on the chip; nothing was changed"; }
  echo "tried on the chip: fine"
fi
mkdir -p "$(dirname "$keep")" && cp "$at" "$keep" && [ "$(sum "$keep")" = "$was" ] || stop "could not keep the old file"
put "$new" "$now" || { rm -f "$at.new"; stop "could not put it in place; the old one is still there"; }
echo; echo "DONE: installed. Quit Safari (Command-Q) and open it again. To undo: sudo bash $PWD/tools/install_driver.sh --undo"
