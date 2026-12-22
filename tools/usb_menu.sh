#!/bin/bash
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld    # quiets "open() failed due to 2"
# The start-up menu on the BLADE USB stick: macOS 27.2.1 safe copy, 27.2.1 new sound (test), 27.2.1 new sound as OLED MacBook Pro, 27.3.1 trial, Options.
#   bash tools/usb_menu.sh --check     look only
#   sudo bash tools/usb_menu.sh        back up the stick's start-up files to build/, then put the menu (build/usb-menu) on it
#   sudo bash tools/usb_menu.sh --undo put the newest backup's menu and first choice back
# Only the stick's start-up partition is written, never the laptop's drive (it is read, to compare).
set -euo pipefail
stop() { echo; echo "STOPPED: $1"; exit 1; }
root="$(cd "$(dirname "$0")/.." && pwd)"; mode="${1:-}"; from="$root/build/usb-menu"
case "$mode" in ""|--check|--undo) ;; *) stop "unknown option $mode";; esac
within() {
  local most="$1" pid i; shift
  "$@" & pid=$!
  for ((i = 0; i < most * 2; i++)); do kill -0 "$pid" 2>/dev/null || { wait "$pid"; return; }; sleep 0.5; done
  kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true
  return 124
}
sum() { shasum -a 256 "$1" | cut -c1-64; }
field() { plutil -extract "$2" raw -o - - <<<"$1" 2>/dev/null || true; }
info() { within 20 diskutil info -plist "$1" 2>/dev/null || true; }
want() { awk -v f="$1" '$2==f{print $1}' "$from/SUMS"; }
FILES="MAC.EFI FLAT.BIN TEST.EFI TEST.BIN MODEL.EFI NEW.EFI NEW.BIN BOOTX64.EFI"
for f in $FILES; do [ -n "$(want $f)" ] && [ "$(sum "$from/$f")" = "$(want $f)" ] || stop "the file $f for the stick is damaged"; done
found=""
for d in $(within 20 diskutil list external physical | awk '/^\/dev\/disk/{print $1}'); do
  whole="$(info "$d")"; part="$(info "${d}s1")"
  [ "$(field "$whole" Internal)" = false ] && [ "$(field "$whole" BusProtocol)" = USB ] || continue
  [ "$(field "$whole" Size)" = 64160400896 ] && [ "$(field "$whole" MediaName)" = "Flash Drive FIT" ] || continue
  [ "$(field "$part" Size)" = 1073741824 ] && [ "$(field "$part" PartitionMapPartitionOffset)" = 1048576 ] || continue
  [ -z "$found" ] || stop "two BLADE sticks are plugged in"
  found="$d"
done
[ -n "$found" ] || stop "the BLADE stick was not found. Plug it in, wait 20 seconds, and run this again."
echo "Stick: $found, start-up partition ${found}s1"
if [ "$mode" = --check ]; then echo "Check only: nothing was changed."; exit 0; fi
[ "$(id -u)" -eq 0 ] || stop "run it with sudo"
at="$(mktemp -d /private/tmp/blade-menu.XXXXXX)"
trap 'sync; umount "$at" 2>/dev/null || true; rmdir "$at" 2>/dev/null || true' EXIT
let_go() {
  local i
  sync
  for i in 1 2 3 4 5 6 7 8 9 10; do umount "$at" 2>/dev/null && return 0; sleep 2; done
  stop "the stick is still in use. Close any window that shows it, then run this again. Do not pull it out yet."
}
if [ "$mode" != --undo ]; then
  echo "1. Comparing with the laptop's own start-up files (only read)"
  if within 30 mount -t msdos -o rdonly,nobrowse /dev/disk0s1 "$at" 2>/dev/null; then
    if [ "$(sum "$at/EFI/BLADE27/FLAT.BIN")" = "$(want FLAT.BIN)" ]; then echo "   The safe copy is the kernel this laptop uses now."
    else echo "   NOTE: the laptop has another kernel than the safe copy. That is all right, but tell Claude."; fi
    let_go
  else echo "   (could not be read just now; going on)"; fi
fi
for p in s1 s2; do within 20 diskutil unmount "$found$p" >/dev/null 2>&1 || true; done    # macOS must not write to the stick's Recovery
echo "2. Checking the stick's start-up partition"
within 90 fsck_msdos -y "${found}s1" || stop "the check of the start-up partition failed"
within 60 mount -t msdos -o nobrowse "${found}s1" "$at" || stop "the start-up partition does not open. Restart with the stick out, plug it in, and run this again."
to="$at/EFI/BLADE27"; first="$at/EFI/BOOT/BOOTX64.EFI"
[ -f "$to/RECOVERY.EFI" ] && [ -f "$to/RECOVERY.BIN" ] && [ -f "$first" ] || stop "this partition does not look like the BLADE stick's"
rm -f "$to"/*.PUT "$at/EFI/BOOT/BOOTX64.PUT"
# put SOURCE TARGET: a checked copy next to the present file, then the switch
put() {
  local s; s="$(sum "$1")"
  if [ -f "$2" ] && [ "$(sum "$2")" = "$s" ]; then echo "   $(basename "$2"): already there"; return 0; fi
  [ "$(df -k "$at" | awk 'NR==2{print $4}')" -gt $(( $(stat -f %z "$1") / 1024 + 10000 )) ] || stop "not enough room on the stick for $(basename "$2"). The files put so far are complete."
  cp "$1" "${2%.*}.PUT"; sync
  [ "$(sum "${2%.*}.PUT")" = "$s" ] || { rm -f "${2%.*}.PUT"; stop "the copy of $(basename "$2") does not match"; }
  mv -f "${2%.*}.PUT" "$2"; echo "   $(basename "$2"): done"
}
if [ "$mode" = --undo ]; then
  back="$(ls -d "$root"/build/stick-backup-* 2>/dev/null | tail -1)"
  [ -n "$back" ] && [ -f "$back/COMPLETE" ] || stop "there is no complete backup"
  echo "3. Putting back $back"
  put "$back/EFI/BOOT/BOOTX64.EFI" "$first"
  put "$back/EFI/BLADE27/FLAT.BIN" "$to/FLAT.BIN"; put "$back/EFI/BLADE27/MAC.EFI" "$to/MAC.EFI"
  let_go; echo "DONE: the stick's earlier menu and kernel are back."; exit 0
fi
back="$root/build/stick-backup-$(date +%Y%m%d-%H%M%S)"
echo "3. Backing up the stick's start-up files to $back"
mkdir "$back"; cp -R "$at/EFI" "$back/EFI"
diff -rq "$at/EFI" "$back/EFI" || stop "the backup does not match. The stick was not changed."
touch "$back/COMPLETE"
[ -z "${SUDO_UID:-}" ] || chown -R "$SUDO_UID:${SUDO_GID:-20}" "$back"
echo "4. Copying (a few minutes on a slow stick)"
# The kernel goes before its loader and the menu goes last, so a stop on the way leaves nothing half done that the menu offers.
for f in TEST.BIN TEST.EFI MODEL.EFI NEW.BIN NEW.EFI FLAT.BIN MAC.EFI; do put "$from/$f" "$to/$f"; done
put "$from/BOOTX64.EFI" "$first"
let_go
echo "5. Reading it back from the stick"
within 60 mount -t msdos -o rdonly,nobrowse "${found}s1" "$at" || stop "the stick could not be read back"
for f in $FILES; do
  p="$to/$f"; [ $f != BOOTX64.EFI ] || p="$first"
  [ "$(sum "$p")" = "$(want $f)" ] || stop "$f on the stick is not right. Do not start from it; run this again."
done
let_go
echo "DONE: the stick has the new start-up menu. Its first choice is the safe copy of macOS 27.2.1. The laptop's own drive was not changed."
