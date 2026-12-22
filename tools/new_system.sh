#!/bin/bash
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld    # quiets "open() failed due to 2"
# Puts a clean macOS 27.3.1 in two new volumes next to the running macOS 27.2.1, plus the folder Cryptexes-26C91 on Preboot.
#   bash tools/new_system.sh --check       look only
#   bash tools/new_system.sh --rehearse    only the rehearsal on a disk image (no sudo)
#   sudo bash tools/new_system.sh          rehearse on a disk image, and only if that went well, the real thing
# Nothing that exists is erased, replaced or resized. The start-up partition is not touched: the Mac starts 27.2.1 as before.
set -euo pipefail
stop() { echo; echo "STOPPED: $1"; exit 1; }
root="$(cd "$(dirname "$0")/.." && pwd)"
files="$root/build/27.3.1"; own="$root/build/new-system"; out="$own/result.json"; image="$own/rehearsal.asif"; pair="$own/system-26C91.dmg"
SYSTEM=368C57E1-2C56-4EE3-8238-AA5CA2E8187D; CONTAINER=EF7B7313-46E3-4281-8839-27080CBAC173; GROUP=AF7BBCF8-2C39-4146-8929-F638B3A4D9A5
NAME="macOS 27.3.1"
field() { plutil -extract "$2" raw -o - - <<<"$1" 2>/dev/null || true; }
info() { diskutil info -plist "$1" 2>/dev/null || true; }
# within SECONDS COMMAND: a command that hangs is ended. macOS's disk service can wait forever for the BLADE stick.
within() {
  local most="$1" pid i; shift
  "$@" & pid=$!
  for ((i = 0; i < most * 2; i++)); do kill -0 "$pid" 2>/dev/null || { wait "$pid"; return; }; sleep 0.5; done
  kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true
  return 124
}
volumes() { diskutil apfs list "$1" | grep -oE 'APFS Volume Disk \(Role\): +disk[0-9]+s[0-9]+' | grep -oE 'disk[0-9]+s[0-9]+' | sort; }

[ "$(sw_vers -buildVersion)" = 26B131 ] || stop "this is for a Mac that runs 27.2.1 (26B131)"
here="$(info /)"
[ "$(field "$here" VolumeUUID)" = "$SYSTEM" ] || stop "this is not the system volume it was written for"
disk="$(field "$here" APFSContainerReference)"
[ "$(field "$(info "$disk")" APFSContainerUUID)" = "$CONTAINER" ] || diskutil apfs list "$disk" | grep -q "$CONTAINER" || stop "this is not the container it was written for"
[ -s "$pair" ] && [ "$(wc -l < "$own/programs.txt")" -eq 947 ] || stop "missing: the prepared system image. Tell Claude."
for f in payload/os.dmg raw/app.dmg raw/rosetta.dmg; do [ -s "$files/$f" ] || stop "missing: $files/$f"; done
free=$(($(field "$here" APFSContainerFree) / 1000000000))
[ "$free" -ge 100 ] || stop "100 GB must be free; there are $free GB"
[ ! -e "$out" ] || stop "it was done already ($out)"
volumes_text="$(diskutil apfs list "$disk")"
! grep -q "$NAME" <<<"$volumes_text" || stop "there is a volume called \"$NAME\" already, from an earlier try. Tell Claude."
[ ! -e /System/Volumes/Preboot/Cryptexes-26C91 ] || stop "there is a folder Cryptexes-26C91 already, from an earlier try. Tell Claude."
usb="$(diskutil list external physical | grep -c '^/dev/disk' || true)"
echo "macOS 27.2.1 on $disk, $free GB free. New: volumes \"$NAME\" and \"$NAME - Data\", about 40 GB."
[ "$usb" = 0 ] && echo "No USB drive is plugged in: good." || echo "A USB drive is plugged in."
if [ "${1:-}" = --check ]; then echo "Check only: nothing was changed."; exit 0; fi
only=""; owners=owners; if [ "${1:-}" = --rehearse ]; then only=yes; [ "$(id -u)" -eq 0 ] || owners=noowners; else [ $# -eq 0 ] || stop "unknown option $1"; [ "$(id -u)" -eq 0 ] || stop "run it with sudo"; fi
[ "$usb" = 0 ] || stop "shut down, unplug every USB drive, start again, then run this. With the BLADE stick in, disk work hangs."

work="$(mktemp -d /private/tmp/blade-new.XXXXXX)"; attached=()
tidy() {
  local m d
  sync
  for m in "$work"/*/; do umount "$m" 2>/dev/null || true; rmdir "$m" 2>/dev/null || true; done
  for d in ${attached[@]+"${attached[@]}"}; do within 30 diskutil eject "$d" >/dev/null 2>&1 || true; done
  rm -f "$image" "$work"/*.txt; rmdir "$work" 2>/dev/null || true
}
trap tidy EXIT
# opened FILE NAME: attaches an Apple image read-only and mounts its volume at $work/NAME
opened() {
  within 60 diskutil image attach --readOnly --noMount "$1" > "$work/attach.txt" 2>&1 || { cat "$work/attach.txt"; stop "macOS did not open $1"; }
  local all vol
  all="$(grep -oE '/dev/disk[0-9]+(s[0-9]+)?' "$work/attach.txt")"; vol="$(grep -E 's[0-9]+$' <<<"$all" | tail -1)"
  attached+=("$(head -1 <<<"$all")")
  [ -n "$vol" ] || stop "no volume in $1"
  mkdir "$work/$2"; /sbin/mount_apfs -o rdonly,nobrowse "$vol" "$work/$2" || stop "could not read $1"
}
role() { diskutil apfs list "$1" | grep -oE "disk[0-9]+s[0-9]+ \($2\)" | cut -d' ' -f1 | sort; }
named() { within 60 diskutil mount "$1" >/dev/null 2>&1 || true; within 60 diskutil rename "$1" "$2" >/dev/null 2>&1 || true; within 60 diskutil unmount "$1" >/dev/null 2>&1 || true
  [ "$(field "$(info "$1")" VolumeName)" = "$2" ] || echo "   (the volume $1 kept its old name: harmless)"; }
# system_into DISK: Apple's system volume and its Data volume, in a container. Sets sys, data (disks) and group.
# asr erases its target AND the target's partner. So the target is always a volume made here a moment ago, empty and without a partner.
system_into() {
  local before after new used plist f s bad=0
  before="$(volumes "$1")"
  within 60 diskutil apfs addVolume "$1" APFS "$NAME" -nomount >/dev/null || stop "could not add a volume"
  after="$(volumes "$1")"; new="$(comm -13 <(echo "$before") <(echo "$after"))"
  [ "$(wc -w <<<"$new")" -eq 1 ] || stop "could not tell which volume is new"
  plist="$(info "$new")"; used="$(field "$plist" CapacityInUse)"
  [ "$(field "$plist" VolumeName)" = "$NAME" ] && [ "${used:-999999999}" -lt 50000000 ] || stop "the new volume is not empty"
  [ -z "$(field "$plist" APFSVolumeGroupID)" ] || stop "the new volume has a partner already"
  echo "   copying the system (about 14 GB) into the new, empty volume $new"
  asr restore --source "$source" --target "/dev/$new" --erase --noprompt --noverify --no-personalization --no-bless || stop "Apple's copy tool failed"
  after="$(volumes "$1")"
  [ -z "$(comm -23 <(echo "$before") <(echo "$after"))" ] || stop "a volume that was there before is missing"
  new="$(comm -13 <(echo "$before") <(echo "$after"))"
  [ "$(wc -w <<<"$new")" -eq 2 ] || stop "there are not exactly two new volumes after the copy: $new"
  sys="$(comm -12 <(echo "$new") <(role "$1" System))"; data="$(comm -12 <(echo "$new") <(role "$1" Data))"
  [ -n "$sys" ] && [ -n "$data" ] || stop "the new volumes are not a System and a Data volume"
  group="$(field "$(info "$sys")" APFSVolumeGroupID)"
  [ -n "$group" ] && [ "$group" != "$GROUP" ] && [ "$group" = "$(field "$(info "$data")" APFSVolumeGroupID)" ] || stop "the two new volumes are not a pair"
  named "$sys" "$NAME"; named "$data" "$NAME - Data"
  mkdir "$work/sys" "$work/data"
  /sbin/mount_apfs -o rdonly,nobrowse "/dev/$sys" "$work/sys" || stop "the new system volume does not open"
  /sbin/mount_apfs -o "nobrowse,$owners" "/dev/$data" "$work/data" || stop "the new Data volume does not open"
  mount | grep -q " $work/fs " || { mkdir -p "$work/fs"; /sbin/mount_apfs -o rdonly,nobrowse "$source" "$work/fs"; } || stop "could not read Apple's system image"
  echo "   checking the system copy"
  s="$work/sys"
  grep -q '<string>26C91</string>' "$s/System/Library/CoreServices/SystemVersion.plist" || stop "the copy is not 27.3.1"
  [ ! -e "$s/usr/lib/hao" ] || stop "the copy is not clean"
  [ "$(stat -f '%Mp%Lp %u' "$s/usr/bin/sudo")" = "4511 0" ] || stop "file rights were not kept"
  for f in Users Library private usr/local; do ls -ld@ "$s/$f" 2>/dev/null | grep -q com.apple.fs.firmlink || stop "the link from System to Data is missing for $f"; done
  while read -r f; do
    [ -r "$work/fs/$f" ] || [ "$(id -u)" -eq 0 ] || continue
    cmp -s "$s/$f" "$work/fs/$f" || { bad=$((bad + 1)); echo "   differs: $f"; }
  done < "$own/programs.txt"
  [ "$bad" -eq 0 ] || stop "$bad programs differ from Apple's"
  echo "   filling the Data volume"
  if ! ditto "$s/System/Library/Templates/Data" "$work/data" 2> "$work/ditto.txt"; then
    if [ "$(id -u)" -ne 0 ]; then echo "   (without sudo $(wc -l < "$work/ditto.txt" | tr -d ' ') protected items are left out: expected in this rehearsal)"
    else echo "   notes from the copy:"; head -20 "$work/ditto.txt"; fi
  fi
  if [ "$(id -u)" -eq 0 ]; then       # a flag that could not be set is harmless; a missing item, or one with another owner, is not
    f="$(LC_ALL=C comm -23 <(listed "$s/System/Library/Templates/Data") <(listed "$work/data"))"
    [ -z "$f" ] || { head -20 <<<"$f"; stop "the Data volume is not complete"; }
  fi
  [ -d "$work/data/private/var/db" ] && [ -d "$work/data/Users" ] || stop "the Data volume was not filled"
}
# listed FOLDER: every item with its kind, rights and owner
listed() { (cd "$1" && find . -mindepth 1 -print0 | xargs -0 stat -f '%N %HT %Mp%Lp %u:%g' | LC_ALL=C sort); }
# same FROM TO: everything in FROM's System and usr is in TO, with the same rights and owner
same() {
  local d missing
  for d in System usr; do
    [ -d "$1/$d" ] || continue
    missing="$(LC_ALL=C comm -23 <(listed "$1/$d") <(listed "$2/$d"))"
    [ -z "$missing" ] || { head -5 <<<"$missing"; return 1; }
    [ "$(count "$1/$d")" = "$(count "$2/$d")" ] || return 1
  done
}
# count FOLDER: how many files and how many bytes
count() { find "$1" -type f -print0 | xargs -0 stat -f %z | awk '{n++; s += $1} END {print n+0, s+0}'; }

echo "=== 1. Opening Apple's files"
within 60 diskutil image attach --readOnly --noMount "$pair" > "$work/attach.txt" 2>&1 || { cat "$work/attach.txt"; stop "macOS did not open the system image"; }
attached+=("$(grep -oE '/dev/disk[0-9]+' "$work/attach.txt" | head -1)")
source="$(grep -oE '/dev/disk[0-9]+s1' "$work/attach.txt" | head -1)"
[ "$(field "$(info "$source")" VolumeName)" = "Macintosh HD" ] && [ "$(field "$(info "$source")" APFSContainerReference)" != "$disk" ] || stop "the system image is not as expected"
echo "=== 2. Rehearsal on a disk image: the real drive is not touched"
rm -f "$image"
within 60 diskutil image create blank --size 40g --format ASIF --fs none "$image" >/dev/null 2>&1 || { rm -f "$image"; mkfile -n 40g "$image"; }
within 60 diskutil image attach --noMount "$image" > "$work/attach.txt" 2>&1 || { cat "$work/attach.txt"; stop "the rehearsal disk did not open"; }
fake="$(grep -oE '/dev/disk[0-9]+' "$work/attach.txt" | head -1)"; attached+=("$fake")
[ "$(field "$(info "$fake")" BusProtocol)" = "Disk Image" ] || stop "$fake is not the rehearsal disk"
within 90 diskutil eraseDisk APFS Rehearsal GPT "$fake" >/dev/null || stop "the rehearsal disk could not be prepared"
fakebox="$(diskutil list "$fake" | grep -oE 'Container disk[0-9]+' | grep -oE 'disk[0-9]+' | head -1)"
[ -n "$fakebox" ] && [ "$fakebox" != "$disk" ] || stop "no container on the rehearsal disk"
system_into "$fakebox"
opened "$files/raw/app.dmg" app
if [ "$(id -u)" -eq 0 ]; then
  echo "   trying the kind of copy that Preboot needs"
  mkdir "$work/data/try"; ditto "$work/app" "$work/data/try" || stop "protected files cannot be copied"
  same "$work/app" "$work/data/try" || stop "the trial copy is not complete"
fi
umount "$work/sys"; umount "$work/data"; umount "$work/fs"; rmdir "$work/sys" "$work/data" "$work/fs"
within 60 diskutil eject "$fake" >/dev/null 2>&1 || true
rm -f "$image"
echo "   REHEARSAL WENT WELL"
[ -z "$only" ] || { echo "Only a rehearsal: the real drive was not touched."; exit 0; }

echo "=== 3. The real thing: a new pair of volumes on $disk"
system_into "$disk"
cp "$work/sys/System/Library/CoreServices/SystemVersion.plist" "$work/version.txt"
echo "=== 4. The rest of the system on Preboot (about 16 GB)"
pre=/System/Volumes/Preboot; part="$pre/Cryptexes-26C91.part"
[ ! -e "$part" ] || stop "$part is there from an earlier try. Tell Claude."
opened "$files/payload/os.dmg" os; opened "$files/raw/rosetta.dmg" rosetta
mkdir "$part" "$part/Incoming"
for pair in os:OS app:App rosetta:Rosetta; do
  echo "   ${pair#*:}"; mkdir "$part/${pair#*:}"; ditto "$work/${pair%:*}" "$part/${pair#*:}" || stop "copying ${pair#*:} failed"
  rm -rf "$part/${pair#*:}/.fseventsd" "$part/${pair#*:}/.Spotlight-V100"
  same "$work/${pair%:*}" "$part/${pair#*:}" || stop "the copy of ${pair#*:} is not complete"
done
chown root:wheel "$part"/*
[ -s "$part/Rosetta/System/Library/dyld/dyld_shared_cache_x86_64" ] && [ -s "$part/OS/System/Library/dyld/dyld_shared_cache_arm64e" ] || stop "a library cache is missing"
[ "$(stat -f %u "$part/OS/System/Library/dyld/dyld_shared_cache_arm64e")" = 0 ] || stop "the files do not belong to the system"
mkdir -p "$pre/$group/System/Library/CoreServices"
cp "$work/version.txt" "$pre/$group/System/Library/CoreServices/SystemVersion.plist"; chmod 644 "$pre/$group/System/Library/CoreServices/SystemVersion.plist"
mv "$part" "$pre/Cryptexes-26C91"
sync
echo "=== 5. Notes for building the kernel"
cp "$work/version.txt" "$own/SystemVersion-26C91.plist"
cat > "$out" <<J
{"build": "26C91", "volume": "$(field "$(info "$sys")" VolumeUUID)", "group": "$group", "partition": "93FFE3A2-AFEE-44D5-AEBC-3E35E9585E3D",
 "container": "$CONTAINER", "start_lba": 409640, "part_sectors": 209715200, "system_version_plist": "$own/SystemVersion-26C91.plist"}
J
chown "$(stat -f %u:%g "$own")" "$out" "$own/SystemVersion-26C91.plist"
cat "$out"
echo
echo "DONE: a clean macOS 27.3.1 is on the disk. It cannot start yet: Claude builds its kernel next. 27.2.1 is as it was."
