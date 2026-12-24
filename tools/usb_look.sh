#!/bin/bash
# What happens to a USB stick or SSD that is plugged in now: the port, the disk, the file system, the mount. Only looks; prints no serial numbers.   sudo bash tools/usb_look.sh
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
root="$(cd "$(dirname "$0")/.." && pwd)"; out="$root/build/usb-look.txt"
quick() { "$@" & local p=$!; ( sleep 10; kill -9 $p 2>/dev/null ) & local k=$!; wait $p 2>/dev/null || echo "(no answer or an error: $1 $2)"; kill $k 2>/dev/null; wait $k 2>/dev/null; }    # a stuck disk service must not stop this
{ date
  echo "== USB devices"; ioreg -p IOUSB -w0 | sed 's/<class/</' | cut -c1-100
  echo "== ports in use"; ioreg -w0 -rc AppleUSBHostPort -d1 | grep -E '^\+-o|"(port-status|port)"' | paste - - - | grep -v '"port-status" = 0' | cut -c1-200
  echo "== disks the kernel has"; ioreg -w0 -rc IOBlockStorageDevice -d1 | grep -E '^\+-o' | cut -c1-110; ioreg -w0 -rc IOMedia -d1 | grep -E '"(BSD Name|Content|Size|Removable|Writable)"'; ls /dev/disk*
  echo "== the disk service"; quick diskutil list
  echo "== mounted"; quick mount
  echo "== programs"; ps axo pid,ppid,stat,time,etime,comm | grep -iE 'diskarb|fskit|mount|fsck|newfs|lifs' | grep -v grep
  for p in $(pgrep -x 'diskarbitrationd|fskitd|fskit_agent|fskit_helper|com.apple.fskit.msdos|com.apple.fskit.exfat|mount_lifs|mount'); do echo "== where $(ps -o comm= -p "$p") $p waits"; quick sample "$p" 1 -mayDie -file /dev/stdout 2>/dev/null | sed -n '/^Call graph/,/^Total number/p' | head -70; done
  echo "== kernel messages"; grep -aiE 'usb|disk[0-9]|msdos|exfat|lifs|apfs.*disk[2-9]|IOMedia|Blade.*(guard|block)' /private/var/db/blade-boot.log | grep -viE 'serial' | tail -120
} > "$out" 2>&1
[ -z "${SUDO_UID:-}" ] || chown "$SUDO_UID" "$out"
echo "DONE: tell Claude."
