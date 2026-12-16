set -eu
umask 077
cd "$(dirname "$0")/.."
mkdir -p build/preflight/EFI/BOOT
out=build/preflight/EFI/BOOT/BOOTX64.EFI
python3 tools/preflight_range.py >build/preflight/range.h
clang -include build/preflight/range.h --target=x86_64-pc-windows-msvc -DBLADE_PREFLIGHT -Wall -Wextra -Werror -O2 -ffreestanding -fshort-wchar -fno-stack-protector -mno-red-zone -c efi/main.c -o build/preflight/main.obj
lld-link /timestamp:0 /nodefaultlib /machine:x64 /subsystem:efi_application /entry:efi_main /out:$out build/preflight/main.obj
python3 tools/pe.py "$out"
sha256sum "$out"
