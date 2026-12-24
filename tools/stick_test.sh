#!/bin/bash
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld    # quiets "open() failed due to 2"
# Puts a kernel that has never run on the BLADE stick, beside the safe one:   sudo bash tools/stick_test.sh      --remove takes it off again
# Files from: python3.12 tools/trial_stage.py --stick. TEST.EFI shows all text, MODEL.EFI the logo. The safe kernel, the menu, Recovery and the laptop's drive are not touched.
set -euo pipefail
stop() { echo; echo "STOPPED: $1"; exit 1; }
root="$(cd "$(dirname "$0")/.." && pwd)"; test="${BLADE_TEST:-}"; build="${test:+$test/build}"; build="${build:-$root/build}"; from="$build/stick-test"; safe="$build/stick-safe"
mode="${1:-}"; case "$mode" in ""|--remove) ;; *) stop "unknown option $mode";; esac
sum() { shasum -a 256 "$1" | cut -c1-64; }
right() { [ -f "$1" ] && [ "$(sum "$1")" = "$(awk -v f="$2" '$2==f{print $1}' "$3/SUMS")" ]; }
field() { plutil -extract "$2" raw -o - - <<<"$1" 2>/dev/null || true; }
info() { diskutil info -plist "$1" 2>/dev/null || true; }
if [ "$mode" = "" ]; then for f in TEST.EFI MODEL.EFI TEST.BIN; do right "$from/$f" "$f" "$from" || stop "the new files are missing or damaged"; done; fi
if [ -n "$test" ]; then at="$test/stick"; else
  [ "$(id -u)" -eq 0 ] || stop "run it with sudo"
  stick=""
  for d in $(diskutil list external physical | awk '/^\/dev\/disk/{print $1}'); do
    whole="$(info "$d")"; one="$(info "${d}s1")"
    [ "$(field "$whole" Internal)" = false ] && [ "$(field "$whole" Size)" = 64160400896 ] && [ "$(field "$whole" MediaName)" = "Flash Drive FIT" ] && [ "$(field "$one" Size)" = 1073741824 ] || continue
    [ -z "$stick" ] || stop "two BLADE sticks are plugged in"; stick="${d}s1"
  done
  [ -n "$stick" ] || stop "the BLADE stick was not found. Plug it in, wait 20 seconds, and run this again."
  diskutil unmount "$stick" >/dev/null 2>&1 || true
  fsck_msdos -n "$stick" >/dev/null || stop "the stick has a fault. Nothing was changed. Tell Claude."
  at="$(mktemp -d /private/tmp/blade-test.XXXXXX)"; trap 'sync; umount "$at" 2>/dev/null || true; rmdir "$at" 2>/dev/null || true' EXIT
  /sbin/mount_msdos -o nobrowse "$stick" "$at" || stop "the stick does not open. Nothing was changed."
fi
to="$at/EFI/BLADE27"
echo "1. Checking the safe kernel on the stick"
right "$to/MAC.EFI" MAC.EFI "$safe" && right "$to/FLAT.BIN" FLAT.BIN "$safe" && right "$at/EFI/BOOT/BOOTX64.EFI" BOOTX64.EFI "$safe" || stop "the safe kernel on the stick is not right. Nothing was changed. Tell Claude."
echo "2. Removing an earlier test kernel"
rm -f "$to/TEST.EFI" "$to/MODEL.EFI" "$to/TEST.BIN" "$to"/*.PUT; sync
if [ "$mode" = "" ]; then
  echo "3. Copying the test kernel (a few minutes; do not pull the stick out)"
  [ "$(df -k "$at" | awk 'NR==2{print $4}')" -gt $(( $(stat -f %z "$from/TEST.BIN") / 1024 + 20000 )) ] || stop "not enough room on the stick. The safe kernel is untouched."
  for f in TEST.BIN TEST.EFI MODEL.EFI; do                      # the kernel before the loaders, so the menu never offers half of it
    cp "$from/$f" "$to/${f%.*}.PUT"; sync; right "$to/${f%.*}.PUT" "$f" "$from" || { rm -f "$to"/*.PUT; stop "a copy does not match. The safe kernel is untouched. Run this again."; }
    mv "$to/${f%.*}.PUT" "$to/$f"
  done
fi
sync
if [ -z "$test" ]; then for i in 1 2 3 4 5 6 7 8 9 10; do umount "$at" 2>/dev/null && break; [ $i -lt 10 ] || stop "the stick is still in use. Do not pull it out yet. Tell Claude."; sleep 2; done; fi
if [ "$mode" = --remove ]; then echo "DONE: the test kernel is off the stick."; else echo "DONE: the test kernel is on the stick, beside the safe one."; fi
