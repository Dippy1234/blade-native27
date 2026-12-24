#!/bin/bash
# USB sticks and SSDs with FAT or exFAT: macOS 27.3.1 opens them through FSKit, whose mount never comes back on our kernel (its lifs driver is an older macOS's). The kernel has
# Apple's own msdos and exfat drivers too. This tells macOS's disk service to use those, with three of Apple's own settings; no Apple file is changed.
#   sudo bash tools/usb_disks.sh          sudo bash tools/usb_disks.sh --undo          Works from the next restart on.
# With a disk plugged in it is also tried once, read-only: nothing is written to it.
set -u
stop() { echo; echo "STOPPED: $1"; exit 1; }
[ "$(id -u)" -eq 0 ] || stop "run it with sudo"
root="$(cd "$(dirname "$0")/.." && pwd)"; flags="$root/build/usb/disk_flags"; [ -x "$flags" ] || stop "a small helper is missing"
domain=/Library/Preferences/FeatureFlags/Domain; ours="$domain/DiskArbitration.plist"; fat="$domain/FSKit.plist"; service=/Library/Preferences/SystemConfiguration/com.apple.DiskArbitration.diskarbitrationd.plist
if [ "${1:-}" = --undo ]; then
  defaults delete "$ours" FSKitModulesProbe 2>/dev/null; defaults delete "$fat" msdosUseFSKitModule 2>/dev/null; defaults delete "$service" DAMountMethod 2>/dev/null
  echo "DONE: macOS's own way is back after a restart."; exit 0
fi
[ -z "${1:-}" ] || stop "unknown option $1"
mkdir -p "$domain" && defaults write "$ours" FSKitModulesProbe -dict Enabled -bool false && defaults write "$fat" msdosUseFSKitModule -dict Enabled -bool false && defaults write "$service" DAMountMethod -string kext && chmod 644 "$ours" "$fat" "$service" || stop "the settings could not be written"
now="$("$flags")"; echo "1. Settings written. macOS answers: $now"
[ "$now" = 00 ] && echo "   Accepted." || echo "   macOS reads them at the next start-up."
echo "2. Looking at the plugged-in disks"
seen=""
for d in /dev/disk[2-9]s[0-9]* /dev/disk[2-9]; do
  [ -b "$d" ] || continue
  head="$(dd if="/dev/r${d#/dev/}" bs=4096 count=1 2>/dev/null | LC_ALL=C tr -c 'A-Z0-9' ' ')"
  case "${head:0:12}" in *EXFAT*) kind=exfat;; *NTFS*) kind=ntfs;; *) case "${head:50:42}" in *FAT32*|*FAT16*|*FAT12*) kind=msdos;; *) continue;; esac;; esac
  seen=1; echo "   $d: $kind"
  [ $kind != ntfs ] || { echo "      NTFS (Windows only): this fix does not cover it. Tell Claude."; continue; }
  at="$(mktemp -d /private/tmp/blade-usb.XXXXXX)"
  /sbin/mount_$kind -o rdonly,nobrowse "$d" "$at" > "$at.txt" 2>&1 & p=$!
  for i in $(seq 40); do kill -0 $p 2>/dev/null || break; sleep 0.5; done
  if kill -0 $p 2>/dev/null; then echo "      no answer in 20 s. Tell Claude."; continue; fi
  if wait $p; then
    echo "      WORKS: opened read-only, $(ls -A "$at" | wc -l | tr -d ' ') things in it"; umount "$at" && rmdir "$at"
  else echo "      refused: $(head -c 200 "$at.txt")"; rmdir "$at" 2>/dev/null; fi
  rm -f "$at.txt"
done
[ -n "$seen" ] || echo "   none with FAT, exFAT or NTFS found"
echo "DONE. Unplug the disk, restart, and plug it in again."
