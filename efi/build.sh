set -eu
umask 077
cd "$(dirname "$0")/.."
mkdir -p build/EFI/BOOT
p=build/EFI/BOOT/BOOTX64.EFI
clang -DBLADE_VISIBLE --target=x86_64-pc-windows-msvc -Wall -Wextra -Werror -O2 -ffreestanding -fshort-wchar -fno-stack-protector -mno-red-zone -c efi/main.c -o build/efi.obj
lld-link /timestamp:0 /nodefaultlib /machine:x64 /subsystem:efi_application /entry:efi_main /out:$p build/efi.obj
python3 tools/pe.py "$p"
llvm-readobj --file-headers --coff-imports "$p" > build/efi.headers
sha256sum "$p" > build/efi.sha256
PYTHONPATH=tools python3 -c "import install_survey; install_survey.stage()"
