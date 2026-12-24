#!/bin/bash
# Our Metal driver with the list of applications for the NVIDIA chip and with joined shaders, and NVK beside it. No kernel, no restart: programs have it when they are opened again.
#   sudo bash tools/install_nvidia_metal.sh          sudo bash tools/install_nvidia_metal.sh --undo
# Tries the new driver first, on the Intel chip and (when it runs) on the NVIDIA chip; nothing is changed when that fails.
was=59e36854e240bf7c24a977617c48b1dedd7bf105dd56b01ec8b30586dc2b089a
now=d2cc2f20741ddfc62e608700357dcc9fd5a59060e1b4eaa7d86dcbe4b4489b6f
mid="82a3df305961dc50546140f5ef92d254812948cb11731a8b98583174f6cd4461 c8e1910840ee2a649e792d7798f214c420f304fc39e765f4cba3fcce22aa7001"   # the versions before, of 17:44 and 17:51
lib=ef8ba6467748900e5de56d5f6d7ac51e71f8d2595441b9dbfae89bed89516a91
stop() { echo; echo "STOPPED: $1"; exit 1; }
cd "$(dirname "$0")/.." || exit 1
R=$PWD; B="${BLADE_TEST:-}/Library/GPUBundles/BladeMetal.bundle/Contents"; at=$B/MacOS/BladeMetal; nv=$B/Frameworks/libvulkan_nouveau.dylib; keep="${BLADE_TEST:-}/Library/Application Support/BladeGPU/BladeMetal.before-nvidia"; new=$R/build/nvidia-metal-install
sum() { shasum -a 256 "$1" 2>/dev/null | cut -c1-64; }
[ -n "${BLADE_TEST:-}" ] || [ "$(id -u)" -eq 0 ] || stop "run it with sudo"
put() { cp "$1" "$2.new" && { [ -n "${BLADE_TEST:-}" ] || chown root:wheel "$2.new"; } && chmod 755 "$2.new" && [ "$(sum "$2.new")" = "$3" ] && mv "$2.new" "$2" && sync; }     # whole or not at all
case "${1:-}" in
--undo) [ "$(sum "$at")" != "$was" ] || stop "the old driver is in place already"; [[ " $now $mid " == *" $(sum "$at") "* ]] || stop "a newer driver is installed. Undo that one first (sudo bash tools/install_nullmoth.sh --undo)"; [ "$(sum "$keep")" = "$was" ] || stop "the kept file is missing or damaged"
  put "$keep" "$at" "$was" || stop "could not put it back"; rm -f "$nv"; echo "DONE: the driver of before is back. Open programs again to use it."; exit 0;;
"") ;; *) stop "unknown word $1";; esac
[ "$(sum "$at")" != "$now" ] || stop "it is installed already"
[ "$(sum "$at")" = "$was" ] || { [[ " $mid " == *" $(sum "$at") "* ]] && [ "$(sum "$keep")" = "$was" ]; } || stop "the installed driver is not the one this was made for"
[ "$(sum "$new/BladeMetal")" = "$now" ] && [ "$(sum "$new/libvulkan_nouveau.dylib")" = "$lib" ] || stop "the new files are damaged"
as() { if [ -n "${BLADE_TEST:-}" ]; then "$@"; else sudo -u "${SUDO_USER:?}" "$@"; fi; }
# the new driver in place of the installed one, for one program
# The features with pixels to compare: memory of a program's own must be right; one of the others may fail (it did not work before either) and is named
classic() { said=$(try "$1" "$R/build/metal-classic" "$2" run); grep '^classic:' <<<"$said"; [ "$(grep -c 'own memory.*: right' <<<"$said")" = 2 ] && grep -qE 'ALL RIGHT|SOMETHING FAILED' <<<"$said" ||
  { grep -vE 'degrade|^MESA' <<<"$said" | tail -4; stop "the feature test did not pass on the $3 chip; nothing was changed"; }; }
try() { as env "NEWP=$R/build/nv-plugin/BladeMetal.bundle" "XNU_CPU_METAL_CACHE_DIR=$R/build/nvidia-metal/cache-$1" ${3:+"XNU_CPU_METAL_DRIVER=$3"} \
  perl -e 'alarm 50; $ENV{DYLD_INSERT_LIBRARIES}=shift; exec {$ARGV[0]} @ARGV' "$R/build/photo-booth-work/swap.dylib" "$2" ${4:+"$4"} 2>&1; }
if [ -z "${BLADE_NO_CHIP:-}" ]; then
  [ "$(sum build/nv-plugin/BladeMetal.bundle/Contents/MacOS/BladeMetal)" = "$now" ] || stop "the copy for the trial is not the new driver"
  as mkdir -p build/nvidia-metal/cache-i build/nvidia-metal/cache-n
  C="${BLADE_TEST:-}/Library/Application Support/BladeGPU/metal-check"
  said=$(try i "$C"); grep -q 'RESULT: ALL PASS' <<<"$said" || { grep metal-check <<<"$said" | tail -4; stop "the new driver failed on the Intel chip; nothing was changed"; }; echo "Intel chip: all tests passed"
  said=$(try i "$R/build/metal-stitch"); grep -q 'pipeline: yes' <<<"$said" || stop "joined shaders failed; nothing was changed"; echo "joined shaders: passed"
  said=$(try i "$R/build/mps-conv" "" run); grep -q "conv: finished" <<<"$said" || { grep -E "conv:|assert" <<<"$said" | tail -3; stop "machine learning failed on the Intel chip; nothing was changed"; }; echo "machine learning on the Intel chip: right answers"
  classic i "" Intel
  if [ "$(sysctl -n debug.nvrm_isr_count 2>/dev/null || echo 0)" -gt 0 ]; then
    said=$(try n "$C" "$new/libvulkan_nouveau.dylib"); grep -q 'RESULT: ALL PASS' <<<"$said" || { grep metal-check <<<"$said" | tail -4; stop "the new driver failed on the NVIDIA chip; nothing was changed"; }; echo "NVIDIA chip: all tests passed"
    said=$(try n "$R/build/mps-conv" "$new/libvulkan_nouveau.dylib" run); grep -q "conv: finished" <<<"$said" || { grep -E "conv:|assert" <<<"$said" | tail -3; stop "machine learning failed on the NVIDIA chip; nothing was changed"; }; echo "machine learning on the NVIDIA chip: right answers"
    classic n "$new/libvulkan_nouveau.dylib" NVIDIA
  else echo "NVIDIA chip: not running, not tested"; fi
fi
[ "$(sum "$keep")" = "$was" ] || { mkdir -p "$(dirname "$keep")" && cp "$at" "$keep" && [ "$(sum "$keep")" = "$was" ]; } || stop "could not keep the old driver"
put "$new/libvulkan_nouveau.dylib" "$nv" "$lib" || { rm -f "$nv.new"; stop "could not put NVIDIA's part in place; the old driver is still there"; }
put "$new/BladeMetal" "$at" "$now" || { rm -f "$at.new" "$nv"; stop "could not put the driver in place; the old one is still there"; }
echo; echo "DONE: installed. To undo: sudo bash $R/tools/install_nvidia_metal.sh --undo"
