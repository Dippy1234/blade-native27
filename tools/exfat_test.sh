#!/bin/bash
# Does Apple's own exFAT driver in our kernel work? With a disk image of 64 MB in memory's place (build/usb/exfat.img), not with a real USB disk.   sudo bash tools/exfat_test.sh
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
root="$(cd "$(dirname "$0")/.." && pwd)"; img="$root/build/usb/exfat.img"; at="$(mktemp -d /private/tmp/blade-exfat.XXXXXX)"; out="$root/build/usb/exfat-test.txt"
limit() { local s=$1; shift; "$@" & local p=$!; for i in $(seq $((s*2))); do kill -0 $p 2>/dev/null || { wait $p; return; }; sleep 0.5; done; echo "no answer in $s s: $1"; return 99; }
work() {
  rm -f "$img"; mkfile -n 64m "$img" || return 1
  d="$(limit 20 diskutil image attach --noMount "$img" | grep -o "^/dev/disk[0-9]*" | head -1)"
  case "$d" in /dev/disk[2-9]*) ;; *) echo "the image did not open ($d)"; return 1;; esac
  echo "image is $d"; echo "$d" > "$img.disk"
  # the name is checked: only the 64 MB image just made may be formatted
  [ "$(ioreg -w0 -rc IOMedia -d1 | awk -v n="\"${d#/dev/}\"" '/\+-o/{if(b==n)print s;b="";s=""} /"BSD Name"/{b=$NF} /"Size"/{s=$NF} END{if(b==n)print s}')" = 67108864 ] || { echo "not our image"; return 1; }
  limit 20 /sbin/newfs_exfat -v BLADETEST "$d" >/dev/null || { echo "formatting failed"; return 1; }
  limit 20 /sbin/mount_exfat -o nobrowse "$d" "$at" || { echo "mount failed"; return 1; }
  echo "mounted"; dd if=/dev/urandom of="$at/a" bs=1m count=20 2>/dev/null; mkdir "$at/folder" && cp "$at/a" "$at/folder/b" && mv "$at/folder/b" "$at/folder/c" && a="$(shasum < "$at/a")"
  limit 20 umount "$at" && limit 20 /sbin/mount_exfat -o rdonly,nobrowse "$d" "$at" || { echo "second mount failed"; return 1; }
  [ "$(shasum < "$at/a")" = "$a" ] && [ "$(shasum < "$at/folder/c")" = "$a" ] && echo "20 MB written and read back twice: right" || { echo "DATA WRONG"; return 1; }
  limit 20 umount "$at"; limit 20 /sbin/fsck_exfat -n "$d" 2>&1 | tail -2; echo "ALL RIGHT"
}
rm -f "$img.disk"; work 2>&1 | tee "$out"; [ ! -s "$img.disk" ] || { /sbin/mount | grep -q " on $at " && limit 20 umount "$at"; limit 20 diskutil eject "$(cat "$img.disk")" >/dev/null 2>&1; rm -f "$img.disk"; }; rmdir "$at" 2>/dev/null; [ -z "${SUDO_UID:-}" ] || chown "$SUDO_UID" "$out" "$img" 2>/dev/null
echo "DONE: tell Claude."
