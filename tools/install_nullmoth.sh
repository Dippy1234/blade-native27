#!/bin/bash
# NullMoth's Metal driver (GPL 3, a bundle of its own) for the applications on the NVIDIA list, and our Metal driver that opens it for them. No kernel, no restart.
#   sudo bash tools/install_nullmoth.sh          sudo bash tools/install_nullmoth.sh --undo
# Tries both first, on the Intel chip and on the NVIDIA chip, which must be running; nothing is changed when something fails.
was=d2cc2f20741ddfc62e608700357dcc9fd5a59060e1b4eaa7d86dcbe4b4489b6f
now=49bf3e9eb77fdf74ed82ff3d038772d5ed857e4fe70fba2482e522174470d00a
list=b303176c9b0bc72e5357f4b4a50b779e18fddd7c51c0e81fd4e893a8453385ff      # build/nullmoth-install/SUMS: every file of NullMoth's bundle, made by tools/nullmoth_pack.sh
stop() { echo; echo "STOPPED: $1"; exit 1; }
cd "$(dirname "$0")/.." || exit 1
R=$PWD; T=${BLADE_TEST:-}; G=$T/Library/GPUBundles; at=$G/BladeMetal.bundle/Contents/MacOS/BladeMetal; keep="$T/Library/Application Support/BladeGPU/BladeMetal.before-nullmoth"; new=$R/build/nullmoth-install; out=$R/build/nullmoth-install.txt
sum() { shasum -a 256 "$1" 2>/dev/null | cut -c1-64; }
[ -n "$T" ] || [ "$(id -u)" -eq 0 ] || stop "run it with sudo"
own() { [ -n "$T" ] || chown -R root:wheel "$1"; }
put() { cp "$1" "$2.new" && own "$2.new" && chmod 755 "$2.new" && [ "$(sum "$2.new")" = "$3" ] && mv "$2.new" "$2" && sync; }     # whole or not at all
# whole BUNDLE [part]: every file as in the list, and none besides; "part" leaves out the texts in Resources
whole() { [ "$(sum "$new/SUMS")" = "$list" ] || return 1; local want have
  want=$(if [ "${2:-}" = part ]; then grep '  Contents/MacOS/' "$new/SUMS"; else cat "$new/SUMS"; fi)
  have=$(cd "$1" 2>/dev/null && find Contents ${2:+-path 'Contents/MacOS/*'} -type f | LC_ALL=C sort | tr '\n' '\0' | xargs -0 shasum -a 256); [ -n "$have" ] && [ "$want" = "$have" ]; }
case "${1:-}" in
--undo) if [ "$(sum "$at")" = "$was" ]; then [ -e "$G/NVMTL.bundle" ] || stop "it is not installed"       # an installation cut off half way
  else [ "$(sum "$at")" = "$now" ] || stop "it is not installed"; [ "$(sum "$keep")" = "$was" ] || stop "the kept file is missing or damaged"
    put "$keep" "$at" "$was" || stop "could not put it back"; fi
  rm -rf "$G/NVMTL.bundle" "$G/NVMTL.bundle.new" "$G/NVMTL.bundle.old"; echo "DONE: the driver of before is back. Open programs again to use it."; exit 0;;
"") ;; *) stop "unknown word $1";; esac
[ "$(sum "$new/BladeMetal")" = "$now" ] && whole "$new/NVMTL.bundle" || stop "the new files are damaged"
if [ "$(sum "$at")" = "$now" ]; then ! whole "$G/NVMTL.bundle" || stop "it is installed already"; [ "$(sum "$keep")" = "$was" ] || stop "the kept file is missing or damaged"; echo "An earlier version is installed: this one takes its place."
else [ "$(sum "$at")" = "$was" ] || stop "the installed driver is not the one this was made for"; fi
if [ -z "$T" ]; then
  B=$R/build/nv-plugin/BladeMetal.bundle; C="/Library/Application Support/BladeGPU/metal-check"
  [ "$(sum "$B/Contents/MacOS/BladeMetal")" = "$now" ] && whole "$R/build/nv-plugin/NVMTL.bundle" part || stop "the copies for the trial are not the new drivers"
  [ "$(sysctl -n debug.nvrm_isr_count 2>/dev/null || echo 0)" -gt 0 ] || stop "the NVIDIA chip is not running. Start it first: sudo bash $R/tools/start_nvidia.sh"
  sudo -u "${SUDO_USER:?}" mkdir -p "$R/build/nvidia-metal/cache-j"; sudo -u "$SUDO_USER" sh -c ": > '$out'"
  # one program with the new drivers in place of the installed ones; on the NVIDIA chip with "nvidia"
  try() { local on=(); [ "$1" = nvidia ] && on=(BLADE_NVIDIA=1); shift
    said=$(sudo -u "$SUDO_USER" env "NEWP=$B" "XNU_CPU_METAL_CACHE_DIR=$R/build/nvidia-metal/cache-j" ${on[@]+"${on[@]}"} perl -e 'alarm 110; $ENV{DYLD_INSERT_LIBRARIES}=shift; exec {$ARGV[0]} @ARGV' "$R/build/photo-booth-work/swap.dylib" "$@" 2>&1); code=$?
    printf '== %s (code %s)\n%s\n' "$*" "$code" "$said" >> "$out"; }
  need() { [ "$code" = 0 ] && grep -qE "$1" <<<"$said" || { grep -E '^(more|classic|conv|metal-check)|assert' <<<"$said" | tail -5; stop "$2 failed; nothing was changed. The report is in $out"; }; echo "$2: passed"; }
  try intel "$C"; need 'RESULT: ALL PASS' "Intel chip, general test"
  try intel "$R/build/mps-conv" run; need 'conv: finished' "Intel chip, machine learning"
  for k in compute parallel tess table rays icompute idraw mesh1 mesh2; do try nvidia "$R/build/metal-more" $k; grep -q 'driver NVMTLDevice, chip "NVIDIA' <<<"$said" || { grep '^more' <<<"$said" | head -3; stop "NullMoth's driver did not open (another one answered); nothing was changed. The report is in $out"; }
    need 'ALL RIGHT' "NVIDIA chip, $k"; done
  mine() { grep -q 'driver NVMTLDevice' <<<"$said" || stop "NullMoth's driver did not open for $1 (another one answered); nothing was changed. The report is in $out"; }
  try nvidia "$R/build/metal-classic" run; mine "the shader test"; need 'ALL RIGHT' "NVIDIA chip, tile and mesh shaders, indirect draws, memory"
  try nvidia "$C"; need 'RESULT: ALL PASS' "NVIDIA chip, general test with Metal 4"
  echo "machine learning on the NVIDIA chip: the first time takes up to two minutes..."
  try nvidia "$R/build/mps-conv" run; mine "machine learning"; need 'conv: finished' "NVIDIA chip, machine learning"
  for k in 0 17 40 42 46 48; do try nvidia "$R/build/mps-ops" $k run; mine "machine learning step $k"; need 'answer [0-9]' "NVIDIA chip, machine learning step $k"; done
fi
[ "$(sum "$at")" = "$now" ] || { mkdir -p "$(dirname "$keep")" && cp "$at" "$keep" && [ "$(sum "$keep")" = "$was" ]; } || stop "could not keep the old driver"
half="$G/NVMTL.bundle.new"; old="$G/NVMTL.bundle.old"; rm -rf "$half" "$old"
cp -R "$new/NVMTL.bundle" "$half" && own "$half" && chmod -R go-w "$half" && whole "$half" && sync || { rm -rf "$half"; stop "could not copy NullMoth's driver; nothing was changed"; }
[ ! -e "$G/NVMTL.bundle" ] || mv "$G/NVMTL.bundle" "$old" || stop "could not move the earlier version; nothing was changed"
[ -z "${BLADE_CUT:-}" ] || exit 9                                    # for the rehearsal: power gone here
mv "$half" "$G/NVMTL.bundle" || { [ ! -e "$old" ] || mv "$old" "$G/NVMTL.bundle"; stop "could not put NullMoth's driver in place; the one before is still used"; }
[ "$(sum "$at")" = "$now" ] || put "$new/BladeMetal" "$at" "$now" || { rm -f "$at.new"; rm -rf "$G/NVMTL.bundle"; stop "could not put our driver in place; the old one is still there"; }
rm -rf "$old"; sync
echo; echo "DONE: installed. To undo: sudo bash $R/tools/install_nullmoth.sh --undo"
