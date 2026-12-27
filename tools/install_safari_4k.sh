#!/bin/bash
# One small file that lets Safari offer YouTube above 1080p on this laptop (video/plugin/Safari4K.m). Our kernel loads it into Safari alone.
#   sudo bash tools/install_safari_4k.sh          sudo bash tools/install_safari_4k.sh --undo          bash tools/install_safari_4k.sh --check
stop() { echo; echo "STOPPED: $1"; exit 1; }
cd "$(dirname "$0")/.." || exit 1
R=$PWD; T=${BLADE_TEST:-}; at="$T/Library/Application Support/BladeGPU/Safari4K.dylib"; new=$R/build/safari-4k/Safari4K.dylib; now=$(cat "$R/build/safari-4k/sha256" 2>/dev/null)
sum() { shasum -a 256 "$1" 2>/dev/null | cut -c1-64; }
if [ "${1:-}" = --check ]; then
  [ "$(sum "$at")" = "$now" ] && echo "the file is there" || echo "the file is not there"
  p=$(pgrep -x Safari | head -1); [ -z "$p" ] && echo "Safari is not open" || { vmmap "$p" 2>/dev/null | grep -q Safari4K && echo "Safari has it" || echo "Safari does not have it"; }; exit 0
fi
[ -n "$T" ] || [ "$(id -u)" -eq 0 ] || stop "run it with sudo"
case "${1:-}" in
--undo) rm -f "$at"; echo "DONE: the file is gone. Quit Safari and open it again."; exit 0;;
"") ;; *) stop "unknown word $1";; esac
[ ${#now} = 64 ] && [ "$(sum "$new")" = "$now" ] || stop "the new file is damaged"
mkdir -p "$(dirname "$at")" && cp "$new" "$at.new" && { [ -n "$T" ] || chown root:wheel "$at.new"; } && chmod 755 "$at.new" && [ "$(sum "$at.new")" = "$now" ] && mv "$at.new" "$at" && sync || { rm -f "$at.new"; stop "could not put the file in place"; }
echo "DONE: the file is in place. To undo: sudo bash $R/tools/install_safari_4k.sh --undo"
