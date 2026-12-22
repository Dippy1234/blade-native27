#!/bin/bash
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld    # quiets "open() failed due to 2"
# From 27.2.1: puts 27.3.1's list of apps (which app opens which link and file) aside. 27.3.1 makes a new one at its next start.
#   sudo bash tools/app_list.sh          sudo bash tools/app_list.sh --undo    the old list again
# Only renames files named *.csstore in the "macOS 27.3.1 - Data" volume's own folders for LaunchServices.
set -euo pipefail
stop() { echo "STOPPED: $1"; exit 1; }
mode="${1:-}"; case "$mode" in ""|--undo) ;; *) stop "unknown option $mode";; esac
root="$(cd "$(dirname "$0")/.." && pwd)"; mark=.before-blade
if [ -n "${BLADE_TEST_VOLUME:-}" ]; then at="$BLADE_TEST_VOLUME"; else
  [ "$(sw_vers -buildVersion)" = 26B131 ] || stop "run it from 27.2.1"
  [ "$(id -u)" -eq 0 ] || stop "run it with sudo"
  group="$(plutil -extract group raw -o - "$root/build/new-system/result.json")"; info="$(diskutil info -plist "$group")"
  [ "$(plutil -extract VolumeName raw -o - - <<<"$info")" = "macOS 27.3.1 - Data" ] || stop "the 27.3.1 volume was not found"
  disk="$(plutil -extract DeviceIdentifier raw -o - - <<<"$info")"
  place() { mount | sed -n "s|^/dev/$disk on \(.*\) (apfs.*|\1|p" | head -1; }
  at="$(place)"; [ -n "$at" ] || { diskutil mount "$disk" >/dev/null; at="$(place)"; }
  case "$at" in /Volumes/*) ;; *) stop "the 27.3.1 volume is not open";; esac
  if mount | grep "^/dev/$disk on " | grep -q read-only; then stop "the 27.3.1 volume is open for reading only"; fi
fi
[ -d "$at/private/var/folders" ] || stop "no folder for the lists"
n=0
while IFS= read -r -d '' f; do
  if [ "$mode" = --undo ]; then mv -f "$f" "${f%$mark}"; else mv -f "$f" "$f$mark"; fi; n=$((n+1))
done < <(find "$at/private/var/folders" -mindepth 5 -maxdepth 5 -type f -path '*/0/com.apple.LaunchServices.dv/*' -name "*.csstore$([ "$mode" = --undo ] && echo $mark)" -print0)
sync; [ "$n" -gt 0 ] || stop "no list found"
[ "$mode" = --undo ] && echo "DONE: $n old lists are back." || echo "DONE: $n lists put aside. The first start of 27.3.1 after this takes a little longer."
