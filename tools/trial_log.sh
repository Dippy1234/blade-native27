#!/bin/bash
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld    # quiets "open() failed due to 2"
# After a 27.3.1 trial, from 27.2.1: copies the trial's start-up log to build/trial-log.txt. The new volume is only read.
#   sudo bash tools/trial_log.sh
set -euo pipefail
[ "$(id -u)" -eq 0 ] || { echo "Run it with sudo"; exit 1; }
[ "$(sw_vers -buildVersion)" = 26B131 ] || { echo "Run it from 27.2.1"; exit 1; }
root="$(cd "$(dirname "$0")/.." && pwd)"; out="$root/build/trial-log.txt"
group="$(plutil -extract group raw -o - "$root/build/new-system/result.json")"
disk="$(diskutil info -plist "$group" | plutil -extract DeviceIdentifier raw -o - -)"
at="$(mount | sed -n "s|^/dev/$disk on \(.*\) (apfs.*|\1|p" | head -1)"; made=""
if [ -z "$at" ]; then made="$(mktemp -d /private/tmp/blade-log.XXXXXX)"; at="$made"; /sbin/mount_apfs -o rdonly,nobrowse "/dev/$disk" "$at"; fi
trap '[ -z "$made" ] || { umount "$made" 2>/dev/null || true; rmdir "$made" 2>/dev/null || true; }' EXIT
log="$at/private/var/db/blade-boot.log"
if [ ! -s "$log" ]; then echo "NO LOG: the trial stopped before the new Data volume was open. A photo of the screen is needed."; exit 0; fi
cp "$log" "$out"; chown "$(stat -f %u:%g "$root/build")" "$out"; chmod 600 "$out"
echo "DONE: $(wc -l < "$out" | tr -d ' ') lines saved, written $(stat -f %Sm "$log")"
