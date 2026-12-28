#!/bin/bash
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld    # quiets "open() failed due to 2"
# Makes the laptop start macOS 27.3.1 without the USB stick. Run it in 27.2.1 or 27.3.1, with the BLADE stick plugged in.
#   sudo bash tools/install_main.sh --check  looks only
#   sudo bash tools/install_main.sh          sudo bash tools/install_main.sh --undo    the kernel that was there before
# Writes MAC.EFI, FLAT.BIN and last the start-up menu (BOOTX64.EFI) on the laptop's start-up partition (disk0s1), which has room for one kernel only: 27.2.1 then starts
# from the stick. So the stick is read and checked first. On the Preboot volume it writes two files, blade-cs4k and blade-display-firmware, and it renews
# the script of the job that prepares ARM apps, if that is installed. The rest of the macOS volumes and the firmware settings are not touched.
set -euo pipefail
stop() { echo; echo "STOPPED: $1"; exit 1; }
root="$(cd "$(dirname "$0")/.." && pwd)"; mode="${1:-}"; case "$mode" in ""|--undo|--check) ;; *) stop "unknown option $mode";; esac
test="${BLADE_TEST:-}"; build="${test:+$test/build}"; build="${build:-$root/build}"; new="$build/trial-26C91"; menu="$build/usb-menu"
sum() { shasum -a 256 "$1" | cut -c1-64; }
same() { [ -f "$1" ] && [ "$(sum "$1")" = "$2" ]; }
field() { plutil -extract "$2" raw -o - - <<<"$1" 2>/dev/null || true; }
at=""
let_go() { [ -n "$at" ] || return 0; sync; if [ -z "$test" ]; then for i in 1 2 3 4 5 6 7 8; do umount "$at" 2>/dev/null && break; sleep 1; done; rmdir "$at" 2>/dev/null || true; fi; at=""; }
trap let_go EXIT
open_part() {                                                   # open_part DEVICE rdonly|rw PRETEND-FOLDER
  if [ -n "$test" ]; then at="$test/$3"; return; fi
  at="$(mktemp -d /private/tmp/blade-main.XXXXXX)"
  if [ "$2" = rdonly ]; then /sbin/mount_msdos -o rdonly,nobrowse "$1" "$at"; else /sbin/mount_msdos -o nobrowse "$1" "$at"; fi || { rmdir "$at"; at=""; stop "$1 does not open. Restart, and run this again."; }
}
stick=""
if [ -z "$test" ]; then
  [ "$(id -u)" -eq 0 ] || stop "run it with sudo"
  case "$(sw_vers -buildVersion)" in 26B131|26C91) ;; *) stop "run it in macOS 27.2.1 or 27.3.1";; esac
  disk="$(diskutil info -plist disk0)"; part="$(diskutil info -plist disk0s1)"
  [ "$(field "$disk" Internal)" = true ] && [ "$(field "$part" Content)" = EFI ] && [ "$(field "$part" ParentWholeDisk)" = disk0 ] || stop "the laptop's start-up partition is not where it should be"
  want_group="$(plutil -extract group raw -o - "$new/trial.json" 2>/dev/null || plutil -extract group raw -o - "$build/new-system/result.json")"    # --undo must work without the new kernel's files
  [ "$(field "$(diskutil info -plist "$want_group")" VolumeName)" = "macOS 27.3.1 - Data" ] || stop "macOS 27.3.1 was not found on this drive"
  for d in $(diskutil list external physical | awk '/^\/dev\/disk/{print $1}'); do
    i="$(diskutil info -plist "$d")"; [ "$(field "$i" Size)" = 64160400896 ] && [ "$(field "$i" MediaName)" = "Flash Drive FIT" ] && stick="${d}s1"
  done
  [ -n "$stick" ] || stop "plug in the BLADE stick, wait 20 seconds, and run this again"
  diskutil unmount "$stick" >/dev/null 2>&1 || true; diskutil unmount disk0s1 >/dev/null 2>&1 || true
fi
if [ "$mode" != --undo ]; then
  [ -f "$new/trial.json" ] || stop "the new kernel is not complete. Nothing was changed."
  efi_sum="$(plutil -extract efi raw -o - "$new/trial.json")"; flat_sum="$(plutil -extract flat raw -o - "$new/trial.json")"
  echo "1. Checking the new kernel's files"
  same "$new/MAC.EFI" "$efi_sum" && same "$new/FLAT.BIN" "$flat_sum" || stop "the new files are damaged"
  menu_sum="$(plutil -extract menu raw -o - "$new/trial.json" 2>/dev/null || true)"; case "$menu_sum" in *[!0-9a-f]*) menu_sum="";; esac
  [ -z "$menu_sum" ] || same "$new/BOOTX64.EFI" "$menu_sum" || stop "the new menu file is damaged"
  echo "2. Checking that the laptop can be started from the stick (only read)"
  open_part "$stick" rdonly stick
  files="BOOTX64.EFI MAC.EFI FLAT.BIN MODEL.EFI TEST.BIN"; tool=usb_menu.sh
  if [ -f "$build/stick-safe/SUMS" ]; then menu="$build/stick-safe"; files="BOOTX64.EFI MAC.EFI FLAT.BIN"; tool=backup_efi.sh; fi    # tools/backup_efi.sh was there
  for f in $files; do
    p="$at/EFI/BLADE27/$f"; [ $f != BOOTX64.EFI ] || p="$at/EFI/BOOT/$f"
    same "$p" "$(awk -v f=$f '$2==f{print $1}' "$menu/SUMS")" || stop "$f on the stick is not right. Run: sudo bash $root/tools/$tool"
  done
  let_go; from="$new"
  cs4k_sum="$(plutil -extract cs4k raw -o - "$new/trial.json" 2>/dev/null || true)"; case "$cs4k_sum" in *[!0-9a-f]*) cs4k_sum="";; esac
  [ -z "$cs4k_sum" ] || same "$new/blade-cs4k" "$cs4k_sum" || stop "the checksums file is damaged"
  if [ "$mode" = --check ]; then echo "The stick and the new kernel are fine. Nothing was changed."; exit 0; fi
else
  from=""                                                       # the newest by time (names mix two time zones), and only one for the macOS that is on the drive
  while IFS= read -r c; do
    if LC_ALL=C grep -aq "${BLADE_TEST_MARK:-<string>26C91</string>}" "${c%/COMPLETE}/FLAT.BIN"; then from="$c"; break; fi
  done < <(ls -t "$build"/main-backup-*/COMPLETE 2>/dev/null)
  [ -n "$from" ] || stop "there is no backup of a 27.3.1 kernel. Nothing was changed."
  from="${from%/COMPLETE}"; efi_sum="$(awk '$2=="MAC.EFI"{print $1}' "$from/SUMS")"; flat_sum="$(awk '$2=="FLAT.BIN"{print $1}' "$from/SUMS")"
  same "$from/MAC.EFI" "$efi_sum" && same "$from/FLAT.BIN" "$flat_sum" || stop "the backup is damaged"
  menu_sum="$(awk '$2=="BOOTX64.EFI"{print $1}' "$from/SUMS")"      # older backups have none: the menu then stays as it is
  [ -z "$menu_sum" ] || same "$from/BOOTX64.EFI" "$menu_sum" || stop "the backup is damaged"
fi
echo "3. Checking the laptop's start-up partition"
[ -n "$test" ] || fsck_msdos -y /dev/disk0s1 || stop "the start-up partition has a fault. Nothing was changed."
open_part /dev/disk0s1 rw main; to="$at/EFI/BLADE27"; first="$at/EFI/BOOT/BOOTX64.EFI"
[ -d "$to" ] && [ -f "$at/EFI/BOOT/BOOTX64.EFI" ] || stop "this does not look like the laptop's start-up partition. Nothing was changed."
half=""; [ -f "$to/MAC.EFI" ] && [ -f "$to/FLAT.BIN" ] || { half=1; echo "   An earlier copy was cut off: a kernel file is missing. It is put right now."; }    # power gone between the two files
menu_right() { [ -z "$menu_sum" ] || same "$first" "$menu_sum"; }
# The library cache's checksums, for a quick start (rootprobe/cs4k.h). Before the kernel; an older kernel does not look at the file, and without it the start is only slower.
cs4k="${test:+$test/preboot/blade-cs4k}"; cs4k="${cs4k:-/System/Volumes/Preboot/blade-cs4k}"
if [ -n "${cs4k_sum:-}" ] && ! same "$cs4k" "$cs4k_sum"; then
  if cp "$new/blade-cs4k" "$cs4k.new" && chmod 644 "$cs4k.new" && sync && same "$cs4k.new" "$cs4k_sum" && mv -f "$cs4k.new" "$cs4k"; then echo "   The checksums for a quick start are in place."
  else rm -f "$cs4k.new" 2>/dev/null || true; echo "   NOTE: the checksums file could not be written: the laptop starts, but not faster. Tell Claude."; fi
fi
# Intel's display firmware, for the deep rest of a dark screen (rootprobe/screen_dark.inc). Without it the screen only goes dark, as before.
fw_sum=3c013ef0ad96ba73aee8e5bd04a8e27cc9b1c6e9183b1a83ce124485f325afca; fw="$build/display-firmware/tgl_dmc_ver2_12.bin"; fw_to="$(dirname "$cs4k")/blade-display-firmware"
if [ "$mode" != --undo ] && [ -f "$fw" ] && ! same "$fw_to" "$fw_sum"; then
  if same "$fw" "$fw_sum" && cp "$fw" "$fw_to.new" && chmod 644 "$fw_to.new" && sync && same "$fw_to.new" "$fw_sum" && mv -f "$fw_to.new" "$fw_to"; then echo "   The display firmware for the deep rest is in place."
  else rm -f "$fw_to.new" 2>/dev/null || true; echo "   NOTE: the display firmware could not be written: the dark laptop saves less. Tell Claude."; fi
fi
# The job that prepares ARM apps (tools/ready_apps.sh put it there): its newer script, which does not read everything again at each start.
net="${test:+$test/dotnet}"; net="${net:-/Library/Application Support/Blade/dotnet}"                 # Microsoft's compiler for apps with .NET (Rhino), used by that job
if [ "$mode" = "" ] && [ -d "$build/dotnet" ] && [ -f "${net%/*}/translate_ahead.sh" ] && [ ! -L "$net" ] && ! diff -rq "$build/dotnet" "$net" >/dev/null 2>&1; then
  if rm -rf "$net.new" && cp -R "$build/dotnet" "$net.new" && { [ -n "$test" ] || chown -R root:wheel "$net.new"; } && rm -rf "$net" && mv "$net.new" "$net"; then echo "   The .NET part of that job is up to date."
  else echo "   NOTE: the .NET part of the job that prepares ARM apps could not be renewed; apps like Rhino then open slowly."; fi
fi
job="${test:+$test/translate_ahead.sh}"; job="${job:-/Library/Application Support/Blade/translate_ahead.sh}"
if [ "$mode" = "" ] && [ -f "$job" ] && [ ! -L "$job" ] && ! same "$job" "$(sum "$root/tools/translate_ahead.sh")"; then
  if cp "$root/tools/translate_ahead.sh" "$job.new" && chmod 755 "$job.new" && { [ -n "$test" ] || chown root:wheel "$job.new"; } && mv -f "$job.new" "$job"; then echo "   The job that prepares ARM apps is up to date."
  else rm -f "$job.new" 2>/dev/null || true; echo "   NOTE: the job that prepares ARM apps stays as it was."; fi
fi
# ARM programs prepared for this kernel's translator (tools/prepare_next.sh): the job above takes them at the next start instead of making them. A copy that shares the space.
ready="${test:+$test/hao}"; ready="${ready:-/Library/Apple/usr/lib/hao}"
if [ "$mode" = "" ] && [ -d "$ready" ] && [ ! -L "$ready" ]; then
  for s in "$build"/ready-set/aot.*; do
    n="${s##*/}"; case "${n#aot.}" in *[!0-9a-f]*|"") continue;; esac
    [ ${#n} = 20 ] && [ -f "$s/.whole" ] && [ ! -L "$s" ] && [ ! -e "$ready/$n" ] || continue
    if rm -rf "$ready/.$n.new" && cp -cRp "$s" "$ready/.$n.new" && { [ -n "$test" ] || chown -R root:wheel "$ready/.$n.new"; } && mv "$ready/.$n.new" "$ready/$n"; then echo "   ARM programs prepared ahead: in place."
    else rm -rf "$ready/.$n.new"; echo "   NOTE: the prepared ARM programs could not be copied; the laptop makes them itself after the start."; fi
  done
fi
# "arch -arm64 PROGRAM" (tools/arch/arch.c): macOS's own arch refuses it here. A file of ours in /usr/local/bin, which is looked in first; one that somebody else put there stays. Away again: sudo rm /usr/local/bin/arch
local="${test:+$test/local}"; local="${local:-/usr/local}"
if [ "$mode" = "" ] && [ -f "$build/new-arch" ] && [ -d "$local" ] && [ ! -L "$local" ] && [ ! -L "$local/bin" ] && [ ! -L "$local/bin/arch" ] && ! same "$local/bin/arch" "$(sum "$build/new-arch")"; then
  if [ -e "$local/bin/arch" ] && ! LC_ALL=C grep -aq blade-arch "$local/bin/arch"; then echo "   NOTE: there is another arch in $local/bin already; it stays."
  elif { [ -d "$local/bin" ] || install -d -m 755 "$local/bin"; } && cp "$build/new-arch" "$local/bin/arch.new" && chmod 755 "$local/bin/arch.new" && { [ -n "$test" ] || chown root:wheel "$local/bin/arch.new"; } && mv -f "$local/bin/arch.new" "$local/bin/arch"; then echo "   The command arch -arm64 works now."
  else rm -f "$local/bin/arch.new" 2>/dev/null || true; echo "   NOTE: the arch command could not be put in place; everything else goes on."; fi
fi
if same "$to/MAC.EFI" "$efi_sum" && same "$to/FLAT.BIN" "$flat_sum" && menu_right; then let_go; echo "DONE: it is there already."; exit 0; fi
back=""
bad=""                                                           # a kernel known to crash (build/faulty) is not worth keeping: --undo would bring it back
for j in "$build"/faulty/*/trial.json; do
  if [ -f "$j" ] && same "$to/FLAT.BIN" "$(plutil -extract flat raw -o - "$j" 2>/dev/null || echo none)"; then bad=1; fi
done
if [ -n "$half" ]; then echo "4. Nothing whole to back up."
elif [ "$mode" = "" ] && [ -n "$bad" ]; then echo "4. The present kernel is the one that crashes: not kept. --undo gives the one before it."
elif [ "$mode" = "" ]; then
  back="$build/main-backup-$(date +%Y%m%d-%H%M%S)"; echo "4. Backing up the present kernel to $back"
  mkdir "$back"; cp "$to/MAC.EFI" "$to/FLAT.BIN" "$first" "$back/"
  for f in MAC.EFI FLAT.BIN BOOTX64.EFI; do p="$to/$f"; [ $f != BOOTX64.EFI ] || p="$first"; a="$(sum "$p")"; [ "$(sum "$back/$f")" = "$a" ] || stop "the backup does not match. Nothing was changed."; echo "$a  $f" >> "$back/SUMS"; done
  touch "$back/COMPLETE"; [ -z "${SUDO_UID:-}" ] || chown -R "$SUDO_UID:${SUDO_GID:-20}" "$back"
fi
# write FOLDER EFI-SUM FLAT-SUM: the loader goes last, so a stop on the way leaves no loader that starts half a kernel
write() {
  rm -f "$to/MAC.EFI" "$to/FLAT.BIN"; sync
  { [ -z "${BLADE_TEST_FAIL:-}" ] || [ "$1" != "$new" ]; } && cp "$1/FLAT.BIN" "$to/FLAT.BIN" && sync && same "$to/FLAT.BIN" "$3" && cp "$1/MAC.EFI" "$to/MAC.EFI" && sync && same "$to/MAC.EFI" "$2"
}
echo "5. Copying (do not switch off)"
if ! write "$from" "$efi_sum" "$flat_sum"; then
  [ -n "$back" ] || stop "the copy failed. Start from the stick, and run this again."
  write "$back" "$(awk '$2=="MAC.EFI"{print $1}' "$back/SUMS")" "$(awk '$2=="FLAT.BIN"{print $1}' "$back/SUMS")" || stop "the copy failed, and so did putting the old kernel back. Start 27.2.1 from the stick, and tell Claude."
  stop "the copy failed. The old kernel is back, and the laptop starts as before."
fi
# The menu is written beside the old one and takes its place only when it is right: the laptop always has one to start with.
if ! menu_right; then
  { cp "$from/BOOTX64.EFI" "$at/EFI/BOOT/BOOTX64.PUT" && sync && same "$at/EFI/BOOT/BOOTX64.PUT" "$menu_sum" && mv -f "$at/EFI/BOOT/BOOTX64.PUT" "$first"; } ||
    { rm -f "$at/EFI/BOOT/BOOTX64.PUT"; stop "the kernel is in place, but the start-up menu could not be changed. The laptop still starts. Run this again."; }
fi
let_go
echo "6. Reading it back"
open_part /dev/disk0s1 rdonly main; to="$at/EFI/BLADE27"; first="$at/EFI/BOOT/BOOTX64.EFI"
same "$to/MAC.EFI" "$efi_sum" && same "$to/FLAT.BIN" "$flat_sum" && menu_right || stop "the files read back are not right. Start from the stick, and run this again."
let_go
if [ "$mode" = --undo ]; then echo "DONE: the earlier kernel is back. The laptop starts it without the stick."
else echo "DONE: the laptop now starts macOS 27.3.1 without the stick. The stick starts it too, if this fails. Undo: sudo bash $root/tools/install_main.sh --undo"; fi
