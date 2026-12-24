#!/bin/bash
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld    # quiets "open() failed due to 2"
# Copies the kernel this laptop starts with (MAC.EFI + FLAT.BIN on disk0s1) to the BLADE USB stick, as the first choice of its menu.
#   sudo bash tools/backup_efi.sh
# The laptop's drive is only read. The stick's start-up files are saved to build/stick-backup-... first. The 27.2.1 entries (TEST, MODEL) go:
# that macOS is no longer on the drive. NEW.EFI (an older 27.3.1 kernel) and Recovery stay.
set -euo pipefail
stop() { echo; echo "STOPPED: $1"; exit 1; }
root="$(cd "$(dirname "$0")/.." && pwd)"; test="${BLADE_TEST:-}"; build="${test:+$test/build}"; build="${build:-$root/build}"; safe="$build/stick-safe"
sum() { shasum -a 256 "$1" | cut -c1-64; }
field() { plutil -extract "$2" raw -o - - <<<"$1" 2>/dev/null || true; }
info() { diskutil info -plist "$1" 2>/dev/null || true; }
at=""
let_go() { [ -n "$at" ] || return 0; sync; if [ -z "$test" ]; then for i in 1 2 3 4 5 6 7 8; do umount "$at" 2>/dev/null && break; sleep 1; done; rmdir "$at" 2>/dev/null || stop "a start-up partition is still in use. Run this again."; fi; at=""; }
trap '[ -z "$at" ] || [ -n "$test" ] || { sync; umount "$at"; rmdir "$at"; } 2>/dev/null || true' EXIT
open_part() {                                                   # open_part DEVICE rdonly|rw PRETEND-FOLDER
  if [ -n "$test" ]; then at="$test/$3"; return; fi
  at="$(mktemp -d /private/tmp/blade-efi.XXXXXX)"; local how=nobrowse; [ "$2" = rw ] || how=rdonly,nobrowse
  /sbin/mount_msdos -o "$how" "$1" "$at" || { rmdir "$at"; at=""; stop "$1 does not open. Restart, and run this again."; }
}
stick=""
[ -s "$safe/BOOTX64.EFI" ] || stop "the menu file is missing (build/stick-safe)"
if [ -z "$test" ]; then
  [ "$(id -u)" -eq 0 ] || stop "run it with sudo"
  part="$(info disk0s1)"; [ "$(field "$(info disk0)" Internal)" = true ] && [ "$(field "$part" Content)" = EFI ] && [ "$(field "$part" ParentWholeDisk)" = disk0 ] || stop "the laptop's start-up partition is not where it should be"
  for d in $(diskutil list external physical | awk '/^\/dev\/disk/{print $1}'); do
    whole="$(info "$d")"; one="$(info "${d}s1")"
    [ "$(field "$whole" Internal)" = false ] && [ "$(field "$whole" Size)" = 64160400896 ] && [ "$(field "$whole" MediaName)" = "Flash Drive FIT" ] && [ "$(field "$one" Size)" = 1073741824 ] || continue
    [ -z "$stick" ] || stop "two BLADE sticks are plugged in"; stick="${d#/dev/}s1"
  done
  [ -n "$stick" ] || stop "the BLADE stick was not found. Plug it in, wait 20 seconds, and run this again."
  echo "Stick: $stick"
  for p in disk0s1 "$stick"; do diskutil unmount "$p" >/dev/null 2>&1 || true; done
fi
new="$(mktemp -d "$build/stick-new.XXXXXX")"
echo "1. Reading the laptop's start-up files (only read)"
open_part /dev/disk0s1 rdonly main
for f in MAC.EFI FLAT.BIN; do
  cp "$at/EFI/BLADE27/$f" "$new/$f" || stop "$f could not be read"
  s="$(sum "$new/$f")"; [ "$s" = "$(sum "$at/EFI/BLADE27/$f")" ] || stop "$f was not read the same twice"
  echo "$s  $f" >> "$new/SUMS"
done
cp "$at/EFI/BOOT/BOOTX64.EFI" "$new/menu" || stop "the start-up menu could not be read"
let_go
name=""; e="$(awk '$2=="MAC.EFI"{print $1}' "$new/SUMS")"; k="$(awk '$2=="FLAT.BIN"{print $1}' "$new/SUMS")"
for j in "$build"/trial-26C91*/trial.json; do
  if [ "$(plutil -extract efi raw -o - "$j" 2>/dev/null || true)" = "$e" ] && [ "$(plutil -extract flat raw -o - "$j" 2>/dev/null || true)" = "$k" ]; then name="$(plutil -extract kernel raw -o - "$j")"; menu="$(plutil -extract menu raw -o - "$j" 2>/dev/null || true)"; break; fi
done
[ -n "$name" ] || stop "the laptop's kernel is not one of the 27.3.1 kernels built here. The stick was not changed."
# Only a kernel that has really started goes to the stick: the one running now carries its own number (kern.uuid), and it must be the one on the drive.
runs="${BLADE_TEST_UUID:-}"; [ -n "$test" ] || runs="$(sysctl -n kern.uuid)"
[ -n "$runs" ] && /usr/bin/perl -e '$u=shift; $u=~s/-//g; length($u)==32 or exit 1; open F,"<:raw",shift or exit 1; local $/; $d=<F>; exit(index($d,pack("H*",$u))>=0?0:1)' "$runs" "$new/FLAT.BIN" ||
  stop "the kernel on the laptop's drive is not the one running now, so nobody knows yet that it starts. Restart without the stick first, then run this again. The stick was not changed."
echo "   $name, running now"
# The laptop's own menu when it came with this kernel (it has Diagnose Mode), else the one the stick had.
if [ "$(sum "$new/menu")" = "${menu:-none}" ]; then mv "$new/menu" "$new/BOOTX64.EFI"; else rm -f "$new/menu"; cp "$safe/BOOTX64.EFI" "$new/"; fi
echo "$(sum "$new/BOOTX64.EFI")  BOOTX64.EFI" >> "$new/SUMS"
echo "2. Saving the stick's present start-up files"
[ -n "$test" ] || ! mount | grep -q "^/dev/$stick on " || stop "the stick is in use. Close its window, and run this again. Nothing was changed."
[ -n "$test" ] || fsck_msdos -n "/dev/$stick" >/dev/null || stop "the stick has a fault. Nothing was changed. Tell Claude."
open_part "/dev/$stick" rw stick; to="$at/EFI/BLADE27"; first="$at/EFI/BOOT/BOOTX64.EFI"
[ -f "$to/RECOVERY.EFI" ] && [ -f "$to/RECOVERY.BIN" ] && [ -f "$first" ] || stop "this does not look like the BLADE stick"
back="$build/stick-backup-$(date +%Y%m%d-%H%M%S)-$$"; mkdir "$back"; cp -R "$at/EFI" "$back/EFI"
diff -rq "$at/EFI" "$back/EFI" >/dev/null || stop "the backup does not match. The stick was not changed."
touch "$back/COMPLETE"
echo "3. Copying to the stick (a few minutes; do not pull it out)"
rm -f "$to"/*.PUT "$at/EFI/BOOT/BOOTX64.PUT" "$to/TEST.EFI" "$to/TEST.BIN" "$to/MODEL.EFI"
# The loader is away while its kernel changes, so the menu never offers half of it.
if [ ! -f "$to/FLAT.BIN" ] || [ ! -f "$to/MAC.EFI" ] || [ "$(sum "$to/FLAT.BIN")" != "$k" ] || [ "$(sum "$to/MAC.EFI")" != "$e" ]; then
  rm -f "$to/MAC.EFI" "$to/FLAT.BIN"; sync
  cp "$new/FLAT.BIN" "$to/FLAT.PUT"; sync; [ "$(sum "$to/FLAT.PUT")" = "$k" ] || stop "the copy does not match. Run this again."
  mv "$to/FLAT.PUT" "$to/FLAT.BIN"; cp "$new/MAC.EFI" "$to/MAC.PUT"; sync; mv "$to/MAC.PUT" "$to/MAC.EFI"
fi
cp "$new/BOOTX64.EFI" "$at/EFI/BOOT/BOOTX64.PUT"; sync; mv -f "$at/EFI/BOOT/BOOTX64.PUT" "$first"
let_go
echo "4. Reading it back from the stick"
open_part "/dev/$stick" rdonly stick
for f in MAC.EFI FLAT.BIN BOOTX64.EFI; do
  p="$at/EFI/BLADE27/$f"; [ $f != BOOTX64.EFI ] || p="$at/EFI/BOOT/$f"
  [ "$(sum "$p")" = "$(awk -v f=$f '$2==f{print $1}' "$new/SUMS")" ] || stop "$f on the stick is not right. Run this again."
done
let_go
mv -f "$new"/* "$safe/"; rmdir "$new"
[ -z "${SUDO_UID:-}" ] || chown -R "$SUDO_UID:${SUDO_GID:-20}" "$safe" "$back"
echo "DONE: the USB stick now starts macOS 27.3.1 with this laptop's present kernel ($name), as its first choice."
