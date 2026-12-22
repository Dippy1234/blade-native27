#!/bin/bash
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld    # quiets "open() failed due to 2"
# Removes macOS 27.2.1 (its System and Data volumes) from the laptop's drive. Run it in 27.3.1.
#   sudo bash tools/remove_old.sh           only looks: what exists in 27.2.1 and not in 27.3.1 (list in build/old-system-look.txt)
#   sudo bash tools/remove_old.sh --wipe    looks again, asks for the word WIPE, then deletes the two volumes. There is no way back.
# Not touched: Preboot (27.3.1 uses it too), Stage2731, the start-up partition, the USB stick. The stick's 27.2.1 entries stop working.
set -euo pipefail
stop() { echo; echo "STOPPED: $1"; exit 1; }
mode="${1:-}"; case "$mode" in ""|--wipe) ;; *) stop "unknown option $mode";; esac
root="$(cd "$(dirname "$0")/.." && pwd)"; test="${BLADE_TEST_OLD:-}"; user=dippy; out="${test:-$root/build}/old-system-look.txt"
at=""; trap '[ -z "$at" ] || { umount "$at" 2>/dev/null; rmdir "$at" 2>/dev/null; } || true' EXIT
if [ -n "$test" ]; then old="$test/old"; new="$test/new"; else
  [ "$(id -u)" -eq 0 ] || stop "run it with sudo"
  [ "$(sw_vers -buildVersion)" = 26C91 ] || stop "run it in macOS 27.3.1"
  fact() { diskutil info -plist "$1" | plutil -extract "$2" raw -o - - 2>/dev/null || true; }
  mine="$(plutil -extract volume raw -o - "$root/build/trial-26C91/trial.json")"
  [ "$(fact / VolumeUUID)" = "$mine" ] || stop "the running system is not the 27.3.1 that was installed"
  box="$(fact / APFSContainerReference)"; sys=""; data=""
  for d in $(diskutil apfs list -plist "$box" | plutil -convert json -o - - | grep -oE '"DeviceIdentifier":"disk[0-9]+s[0-9]+"' | grep -oE 'disk[0-9]+s[0-9]+' | sort -u); do
    case "$(fact "$d" VolumeName)" in "Macintosh HD") sys="$sys$d";; "Macintosh HD - Data") data="$data$d";; esac
  done
  one='^disk[0-9]+s[0-9]+$'; [[ "$sys" =~ $one && "$data" =~ $one ]] || stop "the two volumes of 27.2.1 were not found (or more than one of each)"
  for d in $sys $data; do [ "$(fact "$d" VolumeUUID)" != "$mine" ] || stop "that is the running system"; done
  for d in $sys $data; do [ -z "$(fact "$d" MountPoint)" ] || diskutil unmount "$d" >/dev/null || stop "$d is in use"; done
  new=/System/Volumes/Data; at="$(mktemp -d /private/tmp/blade-old.XXXXXX)"
  /sbin/mount_apfs -o rdonly,nobrowse "/dev/$data" "$at" || { rmdir "$at"; at=""; stop "27.2.1's files do not open. Nothing was changed."; }
  old="$at"
fi
[ -d "$old/Users/$user" ] && [ -d "$new/Users/$user" ] || stop "the user $user was not found in both systems"
echo "Looking at what exists only in 27.2.1 (about a minute)"
names() { (cd "$1" && for p in Users Applications opt usr/local; do [ ! -d "$p" ] || find "$p" -type f -print 2>/dev/null || true; done) | LC_ALL=C sort; }
work="$(mktemp -d /private/tmp/blade-look.XXXXXX)"
names "$old" > "$work/a" & names "$new" > "$work/b" & wait
LC_ALL=C comm -23 "$work/a" "$work/b" > "$out"
{ [ -n "$test" ] || [ -z "${SUDO_UID:-}" ] || chown "$SUDO_UID:${SUDO_GID:-20}" "$out"; }
rm -rf "$work"
echo "Files in 27.2.1 that are not in 27.3.1: $(wc -l < "$out" | tr -d ' ')"
awk -F/ '{k=$1"/"$2"/"$3; if($3=="Library"||NF<4)k=$1"/"$2; if($1=="Users"&&$3=="Library")k=k"/Library/"$4; n[k]++} END{for(k in n)printf "  %7d  %s\n",n[k],k}' "$out" | sort -rn | head -25
home="$old/Users/$user"
echo "Kept only in 27.2.1 on purpose (size):"
for p in "$home"/Pictures/*.photoslibrary "$home/Library/Keychains" "$home/Library/Mail" "$home/Library/Messages" "$home/Library/Group Containers/group.com.apple.notes"; do
  [ ! -e "$p" ] || echo "  $(du -sh "$p" 2>/dev/null | cut -f1)  ${p#"$old"/}"
done
if [ "$mode" != --wipe ]; then echo "DONE: only looked, nothing was changed."; exit 0; fi
echo; echo "This deletes macOS 27.2.1 and every file in it. It cannot be undone, and the USB stick can then start only 27.3.1."
printf 'Type WIPE to go on: '; read -r word; [ "$word" = WIPE ] || stop "nothing was deleted"
if [ -n "$test" ]; then echo "would delete"; exit 0; fi
umount "$at" || diskutil unmount force "$at" >/dev/null || stop "27.2.1's volume is busy. Nothing was deleted."
rmdir "$at" 2>/dev/null || true; at=""
diskutil apfs deleteVolume "$data"; diskutil apfs deleteVolume "$sys"
echo "DONE: macOS 27.2.1 is gone."; df -h / | tail -1
