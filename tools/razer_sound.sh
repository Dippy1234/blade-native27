#!/bin/bash
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld    # quiets "open() failed due to 2"
# Copies the drivers (Kexts) and ACPI files of the owner's Razer OpenCore stick to private/razer-efi, to read how its sound works.
#   sudo bash tools/razer_sound.sh
# The stick is read directly (tools/fat_read.py), never written: macOS may be stuck opening it. config.plist is never opened or copied: it holds serial numbers.
set -euo pipefail
stop() { echo "STOPPED: $1"; exit 1; }
[ "$(id -u)" -eq 0 ] || stop "run it with sudo"
root="$(cd "$(dirname "$0")/.." && pwd)"; to="$root/private/razer-efi"
part="$(diskutil list external physical | awk '/ OCUSB /{print $NF; exit}')"
[ -n "$part" ] || stop "the Razer stick (OCUSB) was not found. Plug it in, wait 20 seconds, and run this again."
[ ! -e "$to" ] || stop "$to is there already. Tell Claude."
new="$(mktemp -d "$root/private/razer-new.XXXXXX")"
echo "Reading /dev/r$part directly (macOS itself cannot open it just now)"
ok=yes
"$(eval echo "~${SUDO_USER:-$(id -un)}")/.local/share/uv/python/cpython-3.12.16-macos-x86_64-none/bin/python3.12" -I "$root/tools/fat_read.py" "/dev/r$part" "$new" || ok=no
[ -z "${SUDO_UID:-}" ] || chown -R "$SUDO_UID:${SUDO_GID:-20}" "$new"
[ "$ok" = yes ] || stop "the files could not be read. Send Claude the lines above."
mv "$new" "$to"
echo "DONE: the stick was only read."
