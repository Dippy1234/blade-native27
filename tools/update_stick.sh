#!/bin/bash
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld    # quiets "open() failed due to 2"
# Update the BLADE USB stick's start-up partition. The internal drive is only read, never written.
#   sudo bash tools/update_stick.sh            the laptop's present start-up files go to the stick: the way back
#   sudo bash tools/update_stick.sh --new      the new kernel from build/surface-ready-<build> goes to the stick instead
#   bash tools/update_stick.sh --check         look only: no sudo, no changes
# The stick's previous MAC.EFI and FLAT.BIN stay on it in EFI/BLADE27/OLD. Recovery and the picker are not touched.
set -euo pipefail
stop() { echo "STOPPED: $1"; exit 1; }
root="$(cd "$(dirname "$0")/.." && pwd)"
build="$(sw_vers -buildVersion)"
ready="$root/build/surface-ready-$build"
[ -f "$ready/FLAT.BIN" ] && [ -f "$ready/MAC.EFI" ] || stop "no install files for macOS $build"
sum() { shasum -a 256 "$1" | cut -c1-64; }
efi="$(sed -n 's/^EFI_SHA="\(.*\)"/\1/p' "$ready/install-to-efi.sh")"
flat="$(sed -n 's/^FLAT_SHA="\(.*\)"/\1/p' "$ready/install-to-efi.sh")"
new_flat="$flat"
[ "$(sum "$ready/MAC.EFI")" = "$efi" ] && [ "$(sum "$ready/FLAT.BIN")" = "$flat" ] || stop "the install files are damaged"

# Spotlight and the like can hold a fresh partition for a few seconds.
let_go() {
  local i
  for i in 1 2 3 4 5 6 7 8; do
    umount "$1" 2>/dev/null && return 0
    sleep 2
  done
  diskutil unmount "$1" >/dev/null 2>&1 && return 0
  stop "the stick is still in use. Close any window that shows it, then run this again. Do not pull it out yet."
}
field() { plutil -extract "$2" raw -o - - <<<"$1" 2>/dev/null || true; }
found=""
for d in $(diskutil list external physical | awk '/^\/dev\/disk/{print $1}'); do
  whole="$(diskutil info -plist "$d")"
  [ "$(field "$whole" Internal)" = false ] && [ "$(field "$whole" BusProtocol)" = USB ] || continue
  [ "$(field "$whole" Size)" = 64160400896 ] && [ "$(field "$whole" MediaName)" = "Flash Drive FIT" ] || continue
  part="$(diskutil info -plist "${d}s1")"
  [ "$(field "$part" Size)" = 1073741824 ] && [ "$(field "$part" PartitionMapPartitionOffset)" = 1048576 ] || continue
  diskutil list "$d" | grep -q 'EFI BLADE-EFI' || continue
  [ -z "$found" ] || stop "two BLADE sticks are plugged in"
  found="$d"
done
[ -n "$found" ] || stop "the BLADE stick was not found"
echo "Stick: $found (64 GB Flash Drive FIT), start-up partition ${found}s1"
[ "${1:-}" != --new ] || stop "the stick has a menu now. Use: sudo bash $root/tools/usb_menu.sh"
if [ "${1:-}" = --new ]; then echo "Goes on it: the NEW kernel for macOS $build"; else echo "Goes on it: the laptop's present start-up files (macOS $build)"; fi
if [ "${1:-}" = --check ]; then echo "Check only: nothing was changed."; exit 0; fi
[ "$(id -u)" -eq 0 ] || stop "run it with sudo"

at="$(mktemp -d /private/tmp/blade-stick.XXXXXX)"
own="$(mktemp -d /private/tmp/blade-own.XXXXXX)"; keep="$(mktemp -d /private/tmp/blade-keep.XXXXXX)"
trap 'sync; umount "$at" 2>/dev/null || true; umount "$own" 2>/dev/null || true; rm -f "$keep/MAC.EFI" "$keep/FLAT.BIN"; rmdir "$at" "$own" "$keep" 2>/dev/null || true' EXIT
if [ "${1:-}" != --new ]; then
  echo "0. Reading the laptop's present start-up files"
  inside="$(diskutil info -plist disk0s1)"
  [ "$(field "$inside" Internal)" = true ] && [ "$(field "$inside" Content)" = EFI ] || stop "disk0s1 is not the laptop's own start-up partition"
  diskutil unmount disk0s1 >/dev/null 2>&1 || true
  mount -t msdos -o rdonly /dev/disk0s1 "$own"
  ready="$keep"
  for f in MAC.EFI FLAT.BIN; do
    [ -s "$own/EFI/BLADE27/$f" ] || stop "$f is missing on the laptop's start-up partition"
    cp "$own/EFI/BLADE27/$f" "$keep/$f"
  done
  efi="$(sum "$own/EFI/BLADE27/MAC.EFI")"; flat="$(sum "$own/EFI/BLADE27/FLAT.BIN")"
  umount "$own"
  [ "$(sum "$keep/MAC.EFI")" = "$efi" ] && [ "$(sum "$keep/FLAT.BIN")" = "$flat" ] || stop "the laptop's files did not read the same twice"
  [ "$flat" != "$new_flat" ] || stop "the laptop already has the new kernel, so this would not be a way back. The stick was not changed."
  grep -aq "<string>$build</string>" "$keep/FLAT.BIN" || stop "the laptop's kernel is not for macOS $build"
fi
diskutil unmount "${found}s2" >/dev/null 2>&1 || true       # macOS must not write to the stick's Recovery
diskutil unmount "${found}s1" >/dev/null 2>&1 || true
echo "1. Checking the start-up partition"
fsck_msdos -y "${found}s1"
mount -t msdos -o nobrowse "${found}s1" "$at"
to="$at/EFI/BLADE27"
[ -f "$to/MAC.EFI" ] && [ -f "$to/FLAT.BIN" ] && [ -f "$to/RECOVERY.EFI" ] && [ -f "$at/EFI/BOOT/BOOTX64.EFI" ] || stop "this partition does not look like the BLADE stick's"
rm -f "$to/MAC.NEW" "$to/FLAT.NEW"
room="$(df -k "$at" | awk 'NR==2{print $4}')"
[ "$room" -gt 250000 ] || stop "not enough room on the start-up partition ($room KB free)"
echo "2. Copying the kernel next to the one on the stick"
cp "$ready/MAC.EFI" "$to/MAC.NEW"; cp "$ready/FLAT.BIN" "$to/FLAT.NEW"
sync
[ "$(sum "$to/MAC.NEW")" = "$efi" ] && [ "$(sum "$to/FLAT.NEW")" = "$flat" ] || { rm -f "$to/MAC.NEW" "$to/FLAT.NEW"; stop "the copy does not match; the stick still has its previous kernel"; }
echo "3. Keeping the stick's previous kernel in EFI/BLADE27/OLD and switching over"
mkdir -p "$to/OLD"
if [ -f "$to/OLD/MAC.EFI" ] && [ -f "$to/OLD/FLAT.BIN" ]; then
  echo "   (an older one is already kept there; it stays)"; rm -f "$to/MAC.EFI" "$to/FLAT.BIN"
else
  mv -f "$to/MAC.EFI" "$to/OLD/MAC.EFI"; mv -f "$to/FLAT.BIN" "$to/OLD/FLAT.BIN"
fi
mv "$to/MAC.NEW" "$to/MAC.EFI"; mv "$to/FLAT.NEW" "$to/FLAT.BIN"
sync; let_go "$at"
echo "4. Reading it back from the stick"
mount -t msdos -o rdonly,nobrowse "${found}s1" "$at"
[ "$(sum "$to/MAC.EFI")" = "$efi" ] && [ "$(sum "$to/FLAT.BIN")" = "$flat" ] || stop "the stick does not hold the right files. Do not start from it."
let_go "$at"
if [ "${1:-}" = --new ]; then echo "DONE: the stick has the NEW kernel. The laptop's own drive was not changed."
else echo "DONE: the stick has the kernel the laptop uses now. This is your way back."; fi
