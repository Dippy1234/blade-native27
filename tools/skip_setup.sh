#!/bin/bash
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld    # quiets "open() failed due to 2"
# 27.3.1 trial, from 27.2.1: saves the trial's start-up log, then gives 27.3.1 your present login (same name and password) and skips its setup screens.
#   sudo bash tools/skip_setup.sh          sudo bash tools/skip_setup.sh --undo
# Only the "macOS 27.3.1 - Data" volume is written.
set -euo pipefail
stop() { echo "STOPPED: $1"; exit 1; }
[ "$(id -u)" -eq 0 ] || stop "run it with sudo"
[ "$(sw_vers -buildVersion)" = 26B131 ] || stop "run it from 27.2.1"
root="$(cd "$(dirname "$0")/.." && pwd)"; user="${SUDO_USER:-}"; [ -n "$user" ] || stop "run it with sudo from your own account"
py="$(eval echo "~$user")/.local/share/uv/python/cpython-3.12.16-macos-x86_64-none/bin/python3.12"
group="$(plutil -extract group raw -o - "$root/build/new-system/result.json")"
[ "$(diskutil info -plist "$group" | plutil -extract VolumeName raw -o - -)" = "macOS 27.3.1 - Data" ] || stop "the 27.3.1 volume was not found"
disk="$(diskutil info -plist "$group" | plutil -extract DeviceIdentifier raw -o - -)"
place() { mount | sed -n "s|^/dev/$disk on \(.*\) (apfs.*|\1|p" | head -1; }
at="$(place)"; [ -n "$at" ] || { diskutil mount "$disk" >/dev/null; at="$(place)"; }
case "$at" in /Volumes/*) ;; *) stop "the 27.3.1 volume is not open in the usual place";; esac
if mount | grep "^/dev/$disk on " | grep -q read-only; then stop "the 27.3.1 volume is open for reading only"; fi
if [ "${1:-}" = --undo ]; then "$py" -I "$root/tools/skip_setup.py" undo "$at"; sync; echo "DONE: 27.3.1 starts with its setup screens again."; exit 0; fi
[ $# -eq 0 ] || stop "unknown option $1"
echo "1. Saving the trial's log"; bash "$root/tools/trial_log.sh" || echo "   (the log could not be saved; going on)"
echo "2. Adding your login to 27.3.1"
"$py" -I "$root/tools/skip_setup.py" put "$at" "$user" 27.3.1 26C91; sync
echo "DONE: 27.3.1 now starts at the login screen, with the name and password you use here."
