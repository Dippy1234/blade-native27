#!/bin/bash
# Saves the laptop's whole start-up partition and makes a clean, ready EFI folder for this Surface from it.
#   sudo bash tools/save_efi.sh        Result: ~/Surface-EFI, and a zip on the BLADE stick's data part if that is plugged in.
# The laptop's start-up partition (disk0s1) is opened for reading only. Files of other systems there are copied, never opened or shown.
set -euo pipefail
stop() { echo; echo "STOPPED: $1"; exit 1; }
test="${BLADE_TEST:-}"; root="$(cd "$(dirname "$0")/.." && pwd)"; at=""; new=""
trap '[ -z "$at" ] || [ -n "$test" ] || { umount "$at"; rmdir "$at"; } 2>/dev/null || true; [ -z "$new" ] || rm -rf "$new"' EXIT
sum() { shasum -a 256 "$1" | cut -c1-64; }
if [ -n "$test" ]; then home="$test/home"; at="$test/main"; data="$test/data"
else
  [ "$(id -u)" -eq 0 ] && [ -n "${SUDO_USER:-}" ] || stop "run it with sudo"
  home="$(dscl . -read "/Users/$SUDO_USER" NFSHomeDirectory | awk '{print $2}')"; data="/Volumes/BLADE-DATA"
  [ "$(diskutil info -plist disk0s1 | plutil -extract Content raw -o - -)" = EFI ] || stop "disk0s1 is not the start-up partition"
  diskutil unmount disk0s1 >/dev/null 2>&1 || true
  at="$(mktemp -d /private/tmp/blade-efi.XXXXXX)"
  /sbin/mount_msdos -o rdonly,nobrowse /dev/disk0s1 "$at" || { rmdir "$at"; at=""; stop "the start-up partition does not open. Restart, and run this again."; }
fi
for f in BOOT/BOOTX64.EFI BLADE27/MAC.EFI BLADE27/FLAT.BIN; do [ -s "$at/EFI/$f" ] || stop "EFI/$f is missing on the laptop"; done
when="$(date +%Y%m%d-%H%M%S)"; all="$home/Surface-EFI"; mkdir -p "$all"; new="$(mktemp -d "$all/.new.XXXXXX")"
echo "1. Copying the whole start-up partition"
mkdir "$new/full"; cp -R "$at/EFI" "$new/full/EFI"; diff -rq "$at/EFI" "$new/full/EFI" >/dev/null || stop "the copy does not match. Run this again."
echo "2. Making the clean Surface EFI"
s="$new/surface"; mkdir -p "$s/EFI/BOOT" "$s/EFI/BLADE27"
for f in BOOT/BOOTX64.EFI BLADE27/MAC.EFI BLADE27/FLAT.BIN; do cp "$new/full/EFI/$f" "$s/EFI/$f"; done
name=unknown; e="$(sum "$s/EFI/BLADE27/MAC.EFI")"; k="$(sum "$s/EFI/BLADE27/FLAT.BIN")"
for j in "$root"/build/trial-26C91*/trial.json; do
  [ -f "$j" ] && [ "$(plutil -extract efi raw -o - "$j")" = "$e" ] && [ "$(plutil -extract flat raw -o - "$j")" = "$k" ] && name="$(plutil -extract kernel raw -o - "$j")"
done
(cd "$s" && find EFI -type f -exec shasum -a 256 {} + > SUMS)
cat > "$s/README.txt" <<T
Surface Laptop Studio: start-up files for macOS 27.3.1, saved $when
Kernel: $name

EFI/BOOT/BOOTX64.EFI     what the laptop starts first (the menu)
EFI/BLADE27/MAC.EFI      the loader
EFI/BLADE27/FLAT.BIN     the kernel with all drivers

It fits THIS laptop with THIS macOS installation only: the loader knows its disk. After a new installation of macOS it must be built again.
To put it back: copy the three files to the same places on the laptop's EFI partition, FLAT.BIN first and MAC.EFI last. SUMS holds
their SHA-256 checksums (shasum -a 256 -c SUMS).
Do not publish it: FLAT.BIN contains drivers that belong to Apple.
T
(cd "$s" && shasum -a 256 -c SUMS >/dev/null) || stop "the clean copy does not match"
full="$all/Full-copy-$when"; clean="$all/Surface-EFI-27.3.1-$when"
mv "$new/full" "$full"; mv "$s" "$clean"; rm -rf "$new"; new=""
if [ -z "$test" ]; then umount "$at"; rmdir "$at"; at=""; chown -R "$SUDO_UID:${SUDO_GID:-20}" "$all"; fi
echo "   Both copies on the laptop are complete and checked. The rest is an extra."
echo "3. A second copy on the stick"
# An empty folder of that name can be left behind on the laptop's own drive: only a mounted one counts. It is not
# opened from here: "diskutil mount" of it never came back (2026-12-23, 18 minutes).
if [ -n "$test" ]; then there=yes; else there="$(mount | grep " on $data (" || true)"; fi
if [ -n "$there" ] && [ -w "$data" ]; then
  zip="$data/Surface-EFI-$when.zip"
  if (cd "$all" && /usr/bin/zip -qry "$zip" "$(basename "$full")" "$(basename "$clean")") && sync && /usr/bin/unzip -tq "$zip" >/dev/null; then echo "   $zip"
  else rm -f "$zip"; echo "   not done (the stick's data part does not take it); the copy on the laptop is good"; fi
else echo "   left out: the data part of the stick is not open for writing"; fi
echo "DONE: $clean"
echo "      $full"
echo "      kernel $name"
