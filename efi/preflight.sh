set -eu
umask 077
cd "$(dirname "$0")/.."
dir=build/preflight
if [ "${1:-}" = --collection ]; then dir=build/preflight-collection; fi
mkdir -p "$dir/EFI/BOOT"
out=$dir/EFI/BOOT/BOOTX64.EFI
python3 tools/preflight_range.py "$@" >$dir/range.h
clang -Isrc/xnu/pexpert -include $dir/range.h --target=x86_64-pc-windows-msvc -DBLADE_PREFLIGHT -DBLADE_VISIBLE -Wall -Wextra -Werror -O2 -ffreestanding -fshort-wchar -fno-stack-protector -mno-red-zone -c efi/main.c -o $dir/main.obj
lld-link /timestamp:0 /nodefaultlib /machine:x64 /subsystem:efi_application /entry:efi_main /out:$out $dir/main.obj
python3 tools/pe.py "$out"
sha256sum "$out"
