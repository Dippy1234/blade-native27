#!/bin/bash
# One small file that stops macOS's sound helper (audiomxd) from asking for Bluetooth thousands of times a second before the login (audio/wait.m).
# Our kernel loads it into this one program alone, from the next start on.
#   sudo bash tools/install_audio_wait.sh          sudo bash tools/install_audio_wait.sh --undo          bash tools/install_audio_wait.sh --check
stop() { echo; echo "STOPPED: $1"; exit 1; }
cd "$(dirname "$0")/.." || exit 1
R=$PWD; T=${BLADE_TEST:-}; at="$T/Library/Application Support/BladeGPU/AudioWait.dylib"; new=$R/build/audio/AudioWait.dylib; now=$(cat "$R/build/audio/sha256" 2>/dev/null)
sum() { shasum -a 256 "$1" 2>/dev/null | cut -c1-64; }
if [ "${1:-}" = --check ]; then
  [ "$(sum "$at")" = "$now" ] && echo "the file is there" || echo "the file is not there"
  ps -Ao time=,etime=,comm= | awk '$3 ~ /\/(audiomxd|configd)$/ {n=split($3,a,"/"); print a[n]" used "$1" of processor time in "$2}'; exit 0
fi
[ -n "$T" ] || [ "$(id -u)" -eq 0 ] || stop "run it with sudo"
case "${1:-}" in
--undo) rm -f "$at"; echo "DONE: the file is gone. The sound helper starts as Apple made it, from the next start on."; exit 0;;
"") ;; *) stop "unknown word $1";; esac
[ ${#now} = 64 ] && [ "$(sum "$new")" = "$now" ] || stop "the new file is damaged"
mkdir -p "$(dirname "$at")" && cp "$new" "$at.new" && { [ -n "$T" ] || chown root:wheel "$at.new"; } && chmod 755 "$at.new" && [ "$(sum "$at.new")" = "$now" ] && mv "$at.new" "$at" && sync || { rm -f "$at.new"; stop "could not put the file in place"; }
echo "DONE: the file is in place. To undo: sudo bash $R/tools/install_audio_wait.sh --undo"
