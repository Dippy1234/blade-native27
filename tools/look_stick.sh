#!/bin/bash
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld    # quiets "open() failed due to 2"
# Look only: which kernel is on the BLADE USB stick and on the laptop, and what is in the stick's storage part.
#   sudo bash tools/look_stick.sh
# Everything is mounted read-only and closed again.
root="$(cd "$(dirname "$0")/.." && pwd)"
sum() { shasum -a 256 "$1" | cut -c1-64; }
name() {
  case "$1" in
    "$(sum "$root/build/surface-good-26B131/FLAT.BIN")") echo "SAFE COPY for 27.2.1 (touch, flicker and dashes fix)";;
    "$(sum "$root/build/surface-ready-26B131/FLAT.BIN")") echo "NEWEST for 27.2.1 (Metal 4, sound drivers)";;
    "$(sum "$root/build/trial-26C91/FLAT.BIN")") echo "27.3.1 trial";;
    "$(sum "$root/build/before-screencopy-20261221/surface-ready-26B131/FLAT.BIN")") echo "27.2.1 with touch and the first flicker fix";;
    "$(sum "$root/build/before-flicker-20261221/surface-ready-26B131/FLAT.BIN")") echo "27.2.1 with the first touch fix";;
    "$(sum "$root/build/before-touchsize-20261221/surface-ready-26B131/FLAT.BIN")") echo "27.2.1 with HiDPI, no touch";;
    "$(sum "$root/build/surface-ready-26C91/FLAT.BIN")") echo "for 27.3.1";;
    *) echo "another kernel (${1:0:12})";;
  esac
}
[ "$(id -u)" -eq 0 ] || { echo "Run it with sudo"; exit 1; }
stick="$(diskutil list external physical | awk '/^\/dev\/disk/{d=$1} /EFI BLADE-EFI/{print d; exit}')"
[ -n "$stick" ] || { echo "STOPPED: the BLADE stick was not found"; exit 1; }
at="$(mktemp -d /private/tmp/blade-look.XXXXXX)"
trap 'umount "$at" 2>/dev/null; rmdir "$at" 2>/dev/null' EXIT
kernel() {
  if mount -t msdos -o rdonly "$2" "$at" 2>/dev/null; then
    for f in EFI/BLADE27/FLAT.BIN EFI/BLADE27/TEST.BIN EFI/BLADE27/NEW.BIN EFI/BLADE27/OLD/FLAT.BIN; do
      [ -f "$at/$f" ] && echo "$1, $f ($(stat -f %Sm -t '%d %b %H:%M' "$at/$f")): $(name "$(sum "$at/$f")")"
    done
    umount "$at"
  else echo "$1: could not be opened"; fi
}
kernel "USB" "${stick}s1"
kernel "Laptop" /dev/disk0s1
if mount -t msdos -o rdonly "${stick}s3" "$at" 2>/dev/null; then
  echo "USB storage part:"; ls -lT "$at" | cut -c1-120; ls -lT "$at/blade27" 2>/dev/null | cut -c1-120; umount "$at"
else echo "USB storage part: could not be opened"; fi
echo "DONE: nothing was changed."
