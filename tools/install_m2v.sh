#!/bin/bash
# Our graphics translator alone (one file, libxnu_m2v.dylib), built from source with "opening the next drawing step does not wait".
# No kernel. The desktop takes it at the next restart; programs opened after it take it at once.
#   sudo bash tools/install_m2v.sh          sudo bash tools/install_m2v.sh --undo          bash tools/install_m2v.sh --check
# Tries it first; nothing is changed when something fails.
was=03f8475e8b65b8dac18be97c9014ec54cc3a425d9b0b925045d974231b6897a7
stop() { echo; echo "STOPPED: $1"; exit 1; }
cd "$(dirname "$0")/.." || exit 1
R=$PWD; T=${BLADE_TEST:-}; at=$T/Library/GPUBundles/BladeMetal.bundle/Contents/Frameworks/libxnu_m2v.dylib; keep="$T/Library/Application Support/BladeGPU/libxnu_m2v.before-async"; new=$R/build/new-m2v
sum() { shasum -a 256 "$1" 2>/dev/null | cut -c1-64; }
now=$(cat "$new/sha256" 2>/dev/null); [ ${#now} = 64 ] || stop "there is no tested build to install"
if [ "${1:-}" = --check ]; then
  case "$(sum "$at")" in "$now") echo "the new translator is installed";; "$was") echo "the old translator is installed";; *) echo "another file is installed";; esac; exit 0
fi
[ -n "$T" ] || [ "$(id -u)" -eq 0 ] || stop "run it with sudo"
put() { cp "$1" "$2.new" && { [ -n "$T" ] || chown root:wheel "$2.new"; } && chmod 755 "$2.new" && [ "$(sum "$2.new")" = "$3" ] && mv "$2.new" "$2" && sync; }      # whole or not at all
case "${1:-}" in
--undo) [ "$(sum "$at")" != "$was" ] || stop "the old translator is there already"; [ "$(sum "$keep")" = "$was" ] || stop "the kept file is missing or damaged"
  put "$keep" "$at" "$was" || { rm -f "$at.new"; stop "could not put it back"; }; echo; echo "DONE: the old translator is back. Restart from the Apple menu."; exit 0;;
"") ;; *) stop "unknown word $1";; esac
[ "$(sum "$at")" != "$now" ] || stop "it is installed already"
[ "$(sum "$at")" = "$was" ] || stop "the installed translator is not the one this was made for"
[ "$(sum "$new/libxnu_m2v.dylib")" = "$now" ] || stop "the new file is damaged"
if [ -z "$T" ]; then
  try() { said=$(sudo -u "${SUDO_USER:?}" env "NEWM=$new" perl -e 'alarm 40; $ENV{DYLD_LIBRARY_PATH}=$ENV{NEWM}; exec {$ARGV[0]} @ARGV' "$@" 2>&1); code=$?; }
  try "$R/build/atcall/depth-bounds"; [ "$code" = 0 ] && grep -q '^all right' <<<"$said" || stop "the drawing test failed; nothing was changed"
  try "$R/build/auto-plugin/queue-check"; [ "$code" = 0 ] && ! grep -q 'queue NONE' <<<"$said" && grep -q '^queue XcmQueue' <<<"$said" || stop "the queue test failed; nothing was changed"
  try "$R/build/atcall/ca-cost" 300; [ "$code" = 0 ] && grep -q 'processor time' <<<"$said" || stop "the desktop drawing test failed; nothing was changed"
  echo "tests: passed"
fi
mkdir -p "$(dirname "$keep")" && cp "$at" "$keep" && [ "$(sum "$keep")" = "$was" ] || stop "could not keep the old translator"
put "$new/libxnu_m2v.dylib" "$at" "$now" || { rm -f "$at.new"; stop "could not put it in place; the old one is still there"; }
echo; echo "DONE: installed. Now restart from the Apple menu. To undo: sudo bash $R/tools/install_m2v.sh --undo"
