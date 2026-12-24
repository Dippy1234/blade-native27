#!/bin/bash
# Our Metal driver alone (one file), for the running system: it starts the NVIDIA chip by itself for the apps in Blade Select, and it tells games what
# their shaders take (Frostpunk's picture). The step before it (old games' light) is kept as BladeMetal.before-auto. No kernel, no restart: programs use it when they are opened again.
#   sudo bash tools/install_metal.sh          sudo bash tools/install_metal.sh --undo
# Tries it first; nothing is changed when something fails.
was=46f9a4bd41448fbb71ed38d726707cabb83b408111438ab273cf7494dc82ade2
now=ff7187247357e0a9f636183dfb00e7a0caeaece95e4e7736468d0681779d6e7c
stop() { echo; echo "STOPPED: $1"; exit 1; }
cd "$(dirname "$0")/.." || exit 1
R=$PWD; T=${BLADE_TEST:-}; at=$T/Library/GPUBundles/BladeMetal.bundle/Contents/MacOS/BladeMetal; keep="$T/Library/Application Support/BladeGPU/BladeMetal.before-auto"; new=$R/build/auto-plugin
sum() { shasum -a 256 "$1" 2>/dev/null | cut -c1-64; }
[ -n "$T" ] || [ "$(id -u)" -eq 0 ] || stop "run it with sudo"
put() { cp "$1" "$2.new" && { [ -n "$T" ] || chown root:wheel "$2.new"; } && chmod 755 "$2.new" && [ "$(sum "$2.new")" = "$3" ] && mv "$2.new" "$2" && sync; }      # whole or not at all
case "${1:-}" in
--undo) [ "$(sum "$at")" = "$now" ] || stop "it is not installed"; [ "$(sum "$keep")" = "$was" ] || stop "the kept file is missing or damaged"
  put "$keep" "$at" "$was" || stop "could not put it back"; echo "DONE: the driver of before is back. Open programs again to use it."; exit 0;;
"") ;; *) stop "unknown word $1";; esac
[ "$(sum "$at")" != "$now" ] || stop "it is installed already"
[ "$(sum "$at")" = "$was" ] || stop "the installed driver is not the one this was made for"
[ "$(sum "$new/BladeMetal")" = "$now" ] && [ "$(sum "$new/BladeMetal.bundle/Contents/MacOS/BladeMetal")" = "$now" ] || stop "the new files are damaged"
if [ -z "$T" ]; then
  try() { said=$(sudo -u "${SUDO_USER:?}" env "NEWP=$new/BladeMetal.bundle" "XNU_CPU_METAL_CACHE_DIR=$new/cache" perl -e 'alarm 40; $ENV{DYLD_INSERT_LIBRARIES}=shift; exec {$ARGV[0]} @ARGV' "$R/build/photo-booth-work/swap.dylib" "$@" 2>&1); code=$?; }
  try "$new/queue-check"; [ "$code" = 0 ] && ! grep -q 'queue NONE' <<<"$said" && grep -q '^queue XcmQueue' <<<"$said" || stop "the queue test failed; nothing was changed"
  for k in 2 3 13; do try "$new/gl-cases" $k; [ "$code" = 0 ] && grep -q 'dot 255,128,0' <<<"$said" || stop "OpenGL test $k failed; nothing was changed"; done
  game=/Applications/Frostpunk.app/Contents/Resources/MetalCompiled                 # compiles the shaders that failed; nothing is drawn
  if [ -d "$game" ]; then
    list=(); while IFS= read -r f; do list+=("$f"); done < <(grep -rla 'memcpy.p0i8.p3i8' "$game"); [ ${#list[@]} -gt 0 ] || stop "the game's shaders are not there"
    try "$new/shader-check" "${list[@]}"; [ "$code" = 0 ] && grep -q ": ${#list[@]} pipelines made, 0 refused" <<<"$said" || stop "the shader test failed; nothing was changed"
  fi
  echo "tests: passed"
fi
mkdir -p "$(dirname "$keep")" && cp "$at" "$keep" && [ "$(sum "$keep")" = "$was" ] || stop "could not keep the old driver"
put "$new/BladeMetal" "$at" "$now" || { rm -f "$at.new"; stop "could not put the driver in place; the old one is still there"; }
echo; echo "DONE: installed. To undo: sudo bash $R/tools/install_metal.sh --undo"
