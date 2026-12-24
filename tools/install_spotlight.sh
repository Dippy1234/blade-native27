#!/bin/bash
# One small file that gives Spotlight's helpers the method Apple's Intel files lack (spotlight/missing.m). Our kernel loads it into these two programs alone.
#   sudo bash tools/install_spotlight.sh          sudo bash tools/install_spotlight.sh --undo          bash tools/install_spotlight.sh --check
stop() { echo; echo "STOPPED: $1"; exit 1; }
cd "$(dirname "$0")/.." || exit 1
R=$PWD; T=${BLADE_TEST:-}; at="$T/Library/Application Support/BladeGPU/SpotlightMissing.dylib"; new=$R/build/spotlight/SpotlightMissing.dylib; now=$(cat "$R/build/spotlight/sha256" 2>/dev/null)
sum() { shasum -a 256 "$1" 2>/dev/null | cut -c1-64; }
if [ "${1:-}" = --check ]; then
  [ "$(sum "$at")" = "$now" ] && echo "the file is there" || echo "the file is not there"
  for p in $(pgrep -x 'corespotlightd|managedcorespotlightd'); do ps -o etime=,comm= -p "$p" | awk '{n=split($2,a,"/"); print a[n]" runs for "$1}'; done
  echo "crash reports of the last hour: $(find ~/Library/Logs/DiagnosticReports -name '*corespotlightd*.ips' -mmin -60 2>/dev/null | wc -l | tr -d ' ')"; exit 0
fi
[ -n "$T" ] || [ "$(id -u)" -eq 0 ] || stop "run it with sudo"
case "${1:-}" in
--undo) rm -f "$at"; echo "DONE: the file is gone. Spotlight's helpers start as Apple made them."; exit 0;;
"") ;; *) stop "unknown word $1";; esac
[ ${#now} = 64 ] && [ "$(sum "$new")" = "$now" ] || stop "the new file is damaged"
mkdir -p "$(dirname "$at")" && cp "$new" "$at.new" && { [ -n "$T" ] || chown root:wheel "$at.new"; } && chmod 755 "$at.new" && [ "$(sum "$at.new")" = "$now" ] && mv "$at.new" "$at" && sync || { rm -f "$at.new"; stop "could not put the file in place"; }
echo "DONE: the file is in place. To undo: sudo bash $R/tools/install_spotlight.sh --undo"
