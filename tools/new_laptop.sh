#!/bin/bash
# Is this laptop the right one, and what does a build still need? Only looks: no sudo, nothing is written, downloaded or sent.
#   bash tools/new_laptop.sh
cd "$(dirname "$0")/.." || exit 1
missing=0; wrong=0
ok() { echo "  ok       $1"; }
no() { echo "  MISSING  $1"; missing=$((missing + 1)); }
bad() { echo "  OTHER    $1"; wrong=$((wrong + 1)); }
have() { if [ -e "$1" ]; then ok "$2"; else no "$2   ($1)"; fi; }     # have PATH TEXT
if [ "$(uname -s)" != Darwin ]; then echo "Run this in macOS on the Surface (Intel macOS 26 under OpenCore is enough)."; exit 1; fi
echo "The laptop (known to work: Surface Laptop Studio 2021, i7-11370H, Iris Xe):"
cpu="$(sysctl -n machdep.cpu.brand_string 2>/dev/null)"
case "$cpu" in *i7-11370H*) ok "processor $cpu";; *i5-11300H*) bad "processor $cpu: the same family, never tried";; *) bad "processor $cpu: another chip, never tried";; esac
pci="$(ioreg -w0 -r -c IOPCIDevice -d1 2>/dev/null)"
chip() { if grep -q "\"device-id\" = <$1>" <<<"$pci"; then ok "$2"; else bad "$2 was not seen"; fi; }
chip 499a0000 "graphics 8086:9A49"; chip d0a00000 "touch controller 8086:A0D0"; chip a8a00000 "keyboard's serial line 8086:A0A8"; chip 23270000 "Wi-Fi AX200 8086:2723"
echo "macOS:"
v="$(sw_vers -productVersion) ($(sw_vers -buildVersion))"; case "$v" in *26C91*) ok "$v";; *) bad "$v: the present kernel is made for 27.3.1 (26C91)";; esac
echo "Tools:"
export PATH="$HOME/.local/blade-toolchain/bin:$PATH"
for t in clang ld llvm-nm llvm-objdump git; do p="$(command -v $t)"; case "$p" in "") no "$t";; /usr/bin/*) no "$t of its own (only Apple's stand-in was found)";; *) ok "$t";; esac; done
have "$HOME/.local/share/uv/python/cpython-3.12.16-macos-x86_64-none/bin/python3.12" "Python 3.12"
have "$HOME/xnu86-kit/gpu-build/bin/mac-clang" "mac-clang (a small starter for clang, see CLAUDE.md)"
have "$HOME/w/dvm/toolchains/sdks/MacOSX26.1.sdk" "Apple's macOS 26.1 SDK"
echo "Sources and Apple's files, from your own copies:"
have src/xnu/osfmk "XNU source"
have "$HOME/w/xnulinux-publish/x86/kcgen/kcgen.py" "kcgen.py (outside/xnulinux)"
have "$HOME/xnulinux/x86/kexts/build.py" "build.py (outside/xnulinux)"
have "$HOME/w/kdk-x86-kexts-25G342/System/Library/Extensions" "Intel drivers of Apple's Kernel Debug Kit 25G342"
have "$HOME/w/dvm/out/x12377/build/xnu/x86-obj" "the prepared Intel XNU build folder"
have private/src-hid/IOHIDFamily "Apple's IOHIDFamily source"
have private/surface/EFI/OC/Kexts/BigSurface-SLS1.kext "BigSurface"
have private/surface/EFI/OC/Kexts/SurfaceTHC050.kext "SurfaceTHC 0.5.0"
echo "Made on each laptop for itself:"
have build/27.3.1/out/usr/lib/hao "hao's output for 27.3.1"
have build/new-translator/libhao.dylib "our build of hao"
have build/system-26B131-group-5moi1w0g/system.json "facts about the first macOS image"
have build/new-system/result.json "the installed macOS's volumes"
have build/surface-install/result.txt "the internal drive's layout"
have build/display-firmware/tgl_dmc_ver2_12.bin "Intel's display firmware (only for deep rest)"
echo
echo "$missing missing, $wrong different from the laptop it was made on. CLAUDE.md says what each one is."
[ "$missing" = 0 ] && [ "$wrong" = 0 ] && echo "Everything a build needs is here. That is not a promise that it starts."
exit 0
