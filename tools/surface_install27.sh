#!/bin/sh
# Blade Native 27: macOS 27 onto this Surface's internal drive, from Apple's macOS 26 Recovery on the BLADE stick.
# ERASES THE WHOLE INTERNAL DRIVE, only after the owner types ERASE. Made by tools/surface_install.py (fields filled in there).
#
#   sh install27.sh                   Terminal: shows the drive, asks for ERASE, installs
#   sh install27.sh --check           the "Install macOS 27" window: checks only, prints @@ lines, changes nothing
#   sh install27.sh --install ERASE   the window, after the owner typed ERASE there: installs, prints @@ progress lines
#   sh install27.sh --startup         the window's "Start Without USB": copies the two start-up files from startup/ onto the
#                                     internal drive's EFI partition (s1), only if macOS 27 from result.txt is on s2. Erases nothing.
#   sh install27.sh --grow            the window's "Use the Whole Drive": --startup first (a loader that accepts a grown
#                                     partition), then Apple's diskutil grows s2 and its container to the end of the drive.
SHA256='@SHA256@'
BLOCKS=@BLOCKS@
PACK_BYTES=@PACK_BYTES@
PARTITION_BYTES=@PARTITION_BYTES@
MEMBER='@MEMBER@'
PICKER_SHA='@PICKER_SHA@'
LOADER_SHA='@LOADER_SHA@'
FLAT_SHA='@FLAT_SHA@'
START_UUID='@START_UUID@'

here=$(cd "$(dirname "$0")" && pwd)
mode=${1:-terminal}
say() { printf '%s\n' "$*"; }
step() { say "@@STEP $1 $2"; [ "$mode" = terminal ] && say "$2"; }
fail() {
	say ""
	say "@@STOPPED $*"
	[ "$mode" = terminal ] && say "STOPPED: $*"
	printf 'result=stopped\nreason=%s\n' "$*" > "$here/result.txt" 2>/dev/null
	exit 1
}
case "$mode" in
terminal|--check|--startup|--grow) ;;
--install) [ "${2:-}" = ERASE ] || fail "the window did not pass the ERASE confirmation" ;;
*) fail "unknown option $mode" ;;
esac

[ "$mode" = terminal ] && say "== Blade Native 27 installer for the Surface =="

# 1. The pieces on the stick must all be there before anything is erased.
case "$mode" in --startup|--grow) ;; *)
pieces=$(ls "$here"/system.tar.gz.* 2>/dev/null)
have=$(ls -ln "$here"/system.tar.gz.* 2>/dev/null | awk '{s += $5} END {printf "%.0f", s}')
[ "$have" = "$PACK_BYTES" ] || fail "the macOS 27 pieces on the stick are incomplete ($have of $PACK_BYTES bytes)"
total=$(printf '%s\n' "$pieces" | grep -c .)
;;
esac

# 2. The one internal PCI-Express solid-state drive. Anything else: stop.
disks=$(diskutil list internal physical | awk '/^\/dev\/disk[0-9]+ /{print $1}')
count=$(printf '%s\n' "$disks" | grep -c '^/dev/disk')
[ "$count" = 1 ] || fail "expected exactly one internal drive, found: $disks"
disk=$disks
info=$(diskutil info "$disk") || fail "diskutil info $disk failed"
printf '%s\n' "$info" | grep -Eq 'Solid State: +Yes' || fail "$disk is not a solid-state drive"
printf '%s\n' "$info" | grep -Eq 'Protocol: +PCI-Express' || fail "$disk is not a PCI-Express (NVMe) drive"
printf '%s\n' "$info" | grep -Eq 'Device Location: +Internal' || fail "$disk is not internal"
bytes=$(printf '%s\n' "$info" | sed -n 's/.*Disk Size:.*(\([0-9]*\) Bytes).*/\1/p')
[ -n "$bytes" ] && [ "$bytes" -gt 1500000000000 ] || fail "$disk is not the 2 TB drive (size: $bytes bytes)"
name=$(printf '%s\n' "$info" | sed -n 's/.*Device \/ Media Name: *//p')

# The start-up files onto the internal EFI partition (the picker, macOS's loader and kernel), so the Surface starts macOS 27
# without the stick. Changes only s1's files.
startup() {
	step 1 "Checking the start-up files ..."
	s2=$(diskutil info "${disk}s2" 2>/dev/null | sed -n 's/.*Partition UUID: *\([0-9A-Fa-f-]*\).*/\1/p' | tr a-f A-F)
	[ -n "$s2" ] && [ "$s2" = "$START_UUID" ] || fail "macOS 27 from this stick is not on ${disk}s2 (found '${s2:-nothing}'): install it first"
	diskutil info "${disk}s1" | grep -Eq 'Partition Type: +EFI' || fail "${disk}s1 is not an EFI partition"
	[ "$(sha256 < "$here/startup/EFI/BOOT/BOOTX64.EFI" | awk '{print $NF}')" = "$PICKER_SHA" ] || fail "startup/EFI/BOOT/BOOTX64.EFI on the stick is damaged"
	[ "$(sha256 < "$here/startup/EFI/BLADE27/MAC.EFI" | awk '{print $NF}')" = "$LOADER_SHA" ] || fail "startup/EFI/BLADE27/MAC.EFI on the stick is damaged"
	[ "$(sha256 < "$here/startup/EFI/BLADE27/FLAT.BIN" | awk '{print $NF}')" = "$FLAT_SHA" ] || fail "startup/EFI/BLADE27/FLAT.BIN on the stick is damaged"
	step 2 "Copying them to ${disk}s1 ..."
	diskutil mount "${disk}s1" >/dev/null 2>&1
	efi=$(diskutil info "${disk}s1" | sed -n 's/.*Mount Point: *//p')
	if { [ -z "$efi" ] || [ ! -d "$efi" ]; } && diskutil info "${disk}s1" | grep -Eq 'File System Personality: +[A-Za-z]'; then
		# Formatted but not opened (inside our macOS 27 FAT does not mount yet, 2026-12-21): never format it, stop.
		fail "${disk}s1 could not be opened: do this from Recovery (start from the stick, choose Options)"
	fi
	if [ -z "$efi" ] || [ ! -d "$efi" ]; then
		# Not formatted at all (diskutil leaves a new EFI partition empty when the rest is "Free Space"): FAT32, as a Mac has it.
		diskutil unmount "${disk}s1" >/dev/null 2>&1
		newfs_msdos -F 32 -v EFI "/dev/r${disk#/dev/}s1" >/dev/null 2>&1 || fail "could not prepare ${disk}s1"
		diskutil mount "${disk}s1" >/dev/null 2>&1
		efi=$(diskutil info "${disk}s1" | sed -n 's/.*Mount Point: *//p')
	fi
	[ -n "$efi" ] && [ -d "$efi" ] || fail "could not open ${disk}s1"
	mkdir -p "$efi/EFI/BOOT" "$efi/EFI/BLADE27" || fail "could not make the folders on ${disk}s1"
	# Each file is copied beside the old one, checked, then put in place; the start-up picker last.
	rm -f "$efi/EFI/BLADE27/FLAT.BIN.new" "$efi/EFI/BLADE27/MAC.EFI.new" "$efi/EFI/BOOT/BOOTX64.EFI.new"
	# The partition (about 197 MiB) holds one kernel file of about 115 MiB, not two: without room for both, the old one goes
	# first (2026-12-21: "copying failed", 711 KiB left). The stick keeps its own copy, so the Surface still starts from it.
	need=$(( $(ls -ln "$here/startup/EFI/BLADE27/FLAT.BIN" | awk '{print $5}') / 1024 + 4096 ))
	[ "$(df -k "$efi" | awk 'NR==2{print $4}')" -ge "$need" ] || rm -f "$efi/EFI/BLADE27/FLAT.BIN"
	if [ "$(df -k "$efi" | awk 'NR==2{print $4}')" -lt "$need" ]; then
		# A copy that ran out of room can leave the free-space count wrong (2026-12-21: 103 MiB "free" of 197 with
		# 0.5 MiB of files; fsck_msdos found 196 MiB). Check the FAT, then look again.
		diskutil unmount "${disk}s1" >/dev/null 2>&1 && fsck_msdos -y "${disk}s1" >/dev/null 2>&1
		diskutil mount "${disk}s1" >/dev/null 2>&1
		efi=$(diskutil info "${disk}s1" | sed -n 's/^ *Mount Point: *//p')
		[ -n "$efi" ] && [ -d "$efi" ] || fail "${disk}s1 could not be opened again after the disk check"
	fi
	[ "$(df -k "$efi" | awk 'NR==2{print $4}')" -ge "$need" ] || fail "${disk}s1 has no room for the start-up files ($(df -k "$efi" | awk 'NR==2{print $4}') KiB free)"
	cp "$here/startup/EFI/BLADE27/FLAT.BIN" "$efi/EFI/BLADE27/FLAT.BIN.new" &&
	cp "$here/startup/EFI/BLADE27/MAC.EFI" "$efi/EFI/BLADE27/MAC.EFI.new" &&
	cp "$here/startup/EFI/BOOT/BOOTX64.EFI" "$efi/EFI/BOOT/BOOTX64.EFI.new" 2>/tmp/blade27-copy ||
		fail "copying to ${disk}s1 failed: $(head -c 160 /tmp/blade27-copy | tr '\n' ' ') [$(df -k "$efi" | awk 'NR==2{print $4" KiB free of "$2}'), $(mount | grep -F " $efi " | sed 's/.*(//;s/)//' | head -c 80)]"
	sync
	[ "$(sha256 < "$efi/EFI/BLADE27/FLAT.BIN.new" | awk '{print $NF}')" = "$FLAT_SHA" ] &&
	[ "$(sha256 < "$efi/EFI/BLADE27/MAC.EFI.new" | awk '{print $NF}')" = "$LOADER_SHA" ] &&
	[ "$(sha256 < "$efi/EFI/BOOT/BOOTX64.EFI.new" | awk '{print $NF}')" = "$PICKER_SHA" ] || fail "the copy on ${disk}s1 does not match"
	mv -f "$efi/EFI/BLADE27/FLAT.BIN.new" "$efi/EFI/BLADE27/FLAT.BIN" && mv -f "$efi/EFI/BLADE27/MAC.EFI.new" "$efi/EFI/BLADE27/MAC.EFI" &&
	mv -f "$efi/EFI/BOOT/BOOTX64.EFI.new" "$efi/EFI/BOOT/BOOTX64.EFI" || fail "could not put the files in place on ${disk}s1"
	sync
	step 3 "Checking ..."
	[ "$(sha256 < "$efi/EFI/BLADE27/FLAT.BIN" | awk '{print $NF}')" = "$FLAT_SHA" ] &&
	[ "$(sha256 < "$efi/EFI/BLADE27/MAC.EFI" | awk '{print $NF}')" = "$LOADER_SHA" ] &&
	[ "$(sha256 < "$efi/EFI/BOOT/BOOTX64.EFI" | awk '{print $NF}')" = "$PICKER_SHA" ] || fail "the files on ${disk}s1 do not match after copying"
	diskutil unmount "${disk}s1" >/dev/null 2>&1
	[ "$mode" = --grow ] && return 0
	say "@@STARTED ${disk}s1"
	[ "$mode" = terminal ] && say "DONE: the Surface now starts macOS 27 by itself. Shut down, take the stick out, start."
	return 0
}
if [ "$mode" = --startup ]; then startup; exit 0; fi

# macOS 27's partition and its container to the end of the drive (Apple's diskutil; nothing is erased, nothing moves).
grow() {
	startup
	before=$(diskutil info "${disk}s2" | sed -n 's/.*Disk Size:.*(\([0-9]*\) Bytes).*/\1/p')
	start=$(diskutil info "${disk}s2" | sed -n 's/.*Partition Offset: *\([0-9]*\) Bytes.*/\1/p')
	step 4 "Growing macOS 27 to the whole drive (a minute or two) ..."
	diskutil apfs resizeContainer "${disk}s2" 0 > /tmp/blade27-grow 2>&1 ||
		fail "diskutil could not grow ${disk}s2: $(tail -3 /tmp/blade27-grow | tr '\n' ' ' | head -c 300)"
	after=$(diskutil info "${disk}s2" | sed -n 's/.*Disk Size:.*(\([0-9]*\) Bytes).*/\1/p')
	[ "$(diskutil info "${disk}s2" | sed -n 's/.*Partition Offset: *\([0-9]*\) Bytes.*/\1/p')" = "$start" ] ||
		fail "${disk}s2 moved while growing: tell Claude before starting macOS 27"
	[ -n "$after" ] && [ "$after" -gt "$before" ] || fail "${disk}s2 did not grow ($before to $after bytes)"
	s2=$(diskutil info "${disk}s2" | sed -n 's/.*Partition UUID: *\([0-9A-Fa-f-]*\).*/\1/p' | tr a-f A-F)
	[ "$s2" = "$START_UUID" ] || fail "${disk}s2 has another ID after growing"
	diskutil unmountDisk force "$disk" >/dev/null 2>&1
	sync
	say "@@GROWN $before $after"
	[ "$mode" = terminal ] && say "DONE: macOS 27 now has $after bytes (was $before)."
	return 0
}
if [ "$mode" = --grow ]; then grow; exit 0; fi

# 3. Show it; in Terminal also ask.
if [ "$mode" = --check ]; then
	say "@@DISK $disk"
	say "@@NAME $name"
	say "@@BYTES $bytes"
	diskutil list "$disk" | sed 's/^/@@LIST /'
	s2=$(diskutil info "${disk}s2" 2>/dev/null | sed -n 's/.*Partition UUID: *\([0-9A-Fa-f-]*\).*/\1/p' | tr a-f A-F)
	[ -n "$s2" ] && [ "$s2" = "$START_UUID" ] && say "@@INSTALLED ${disk}s2"
	say "@@READY"
	exit 0
fi
if [ "$mode" = terminal ]; then
	say ""
	diskutil list "$disk"
	say ""
	say "Drive: $disk ($name), $bytes bytes, internal NVMe."
	say "EVERYTHING on it will be ERASED: macOS 26, OpenCore, and all files."
	printf 'Type ERASE (capitals) to continue, anything else to stop: '
	read answer
	[ "$answer" = ERASE ] || fail "not confirmed; nothing was changed"
fi

# 4. New layout. Apple's documented forms (diskutil's own help): an empty GPT (diskutil adds the EFI partition, s1),
# then "addPartition <EFI partition> %Apple_APFS% %noformat% <size>" for the raw container partition after it.
step 1 "Erasing $disk ..."
diskutil partitionDisk "$disk" 1 GPT "Free Space" %noformat% R ||
	fail "diskutil could not erase $disk to an empty GPT"
diskutil info "${disk}s1" | grep -Eq 'Partition Type: +EFI' || fail "no EFI partition ${disk}s1 after erasing"
part="${disk}s2"
# A copy from an earlier run sits exactly where the new partition goes, and Recovery takes an APFS partition with a
# container in it for itself at once, so it can no longer be written (2026-12-21, second run). So the space is first made
# an HFS-type partition, which nothing claims; its first 4 MiB (where a container is recognised) is zeroed; then it is
# turned back into free space and made the APFS partition, at the same place.
diskutil addPartition "${disk}s1" %Apple_HFS% %noformat% "${PARTITION_BYTES}B" ||
	fail "diskutil could not add the partition"
off1=$(diskutil info "$part" | sed -n 's/.*Partition Offset: *\([0-9]*\) Bytes.*/\1/p')
diskutil unmountDisk force "$part" >/dev/null 2>&1
dd if=/dev/zero of="/dev/r${part#/dev/}" bs=4m count=1 2>/dev/null || fail "could not clear the start of $part"
diskutil eraseVolume free none "$part" >/dev/null || fail "diskutil could not free $part again"
diskutil addPartition "${disk}s1" %Apple_APFS% %noformat% "${PARTITION_BYTES}B" ||
	fail "diskutil could not add the APFS partition"
pinfo=$(diskutil info "$part") || fail "no $part after erasing"
printf '%s\n' "$pinfo" | grep -Eq 'Partition Type: +Apple_APFS' || fail "$part is not an APFS partition"
pbytes=$(printf '%s\n' "$pinfo" | sed -n 's/.*Disk Size:.*(\([0-9]*\) Bytes).*/\1/p')
[ -n "$pbytes" ] && [ "$pbytes" -ge $((BLOCKS * 4194304)) ] || fail "$part is too small ($pbytes bytes)"
[ "$(printf '%s\n' "$pinfo" | sed -n 's/.*Partition Offset: *\([0-9]*\) Bytes.*/\1/p')" = "$off1" ] ||
	fail "the APFS partition is not where the cleared space was"
diskutil unmountDisk force "$part" >/dev/null 2>&1
raw="/dev/r${part#/dev/}"

# 5. Unpack from the stick and write: one progress line per piece. Roughly 15-40 minutes.
# Written by perl (Recovery's perl has no modules at all: none may be used) in whole 4 MiB blocks (dd from a pipe can get short reads). The first block, which holds the APFS
# container's signature, is written as zeros until the copy is checked: otherwise Recovery recognises the new container
# when the copy ends and mounts it, and mounting changes it (2026-12-21, first run: "the copy does not match").
step 2 "Writing macOS 27 to $raw from the stick ..."
first="/tmp/blade27-block0"; count="/tmp/blade27-blocks"
rm -f "$first" "$count"
{
	n=0
	for p in $pieces; do
		cat "$p"
		n=$((n + 1))
		say "@@PROGRESS $n $total" >&2
	done
} | tar -xOzf - "$MEMBER" | perl -e '
	my ($raw,$first,$count)=@ARGV; my $B=4194304; my $n=0;
	open(my $o,"+<",$raw) or die "open $raw: $!\n"; binmode $o; binmode STDIN;
	while(1){
		my $buf=""; while(length($buf)<$B){ my $r=sysread(STDIN,$buf,$B-length($buf),length($buf));
			die "read: $!\n" unless defined $r; last if $r==0 }
		last if length($buf)==0; die "the unpacked image ends mid-block\n" if length($buf)!=$B;
		if($n==0){ open(my $f,">",$first) or die "$first: $!\n"; binmode $f; print $f $buf or die; close $f or die "$first: $!\n"; $buf="\0" x $B }
		my $w=syswrite($o,$buf); die "write block $n: $!\n" unless defined $w && $w==$B; $n++ }
	close $o or die "close: $!\n"; open(my $c,">",$count) or die; print $c "$n\n"; close $c' "$raw" "$first" "$count" 2>"/tmp/blade27-error" ||
	fail "writing to $raw failed: $(head -c 200 /tmp/blade27-error)"
[ "$(cat "$count" 2>/dev/null)" = "$BLOCKS" ] || fail "only $(cat "$count" 2>/dev/null) of $BLOCKS blocks were unpacked from the stick (a piece may be damaged)"

# 6. Read it back and compare with the original, then put the first block in place and check it too.
step 3 "Checking every byte (a few minutes) ..."
got=$({ cat "$first"; dd if="$raw" bs=4m skip=1 count=$((BLOCKS - 1)) 2>/dev/null; } | sha256 | awk '{print $NF}')
if [ "$got" != "$SHA256" ]; then
	# Which GiB differ, for the other laptop to compare (blade27/check.txt on the stick).
	i=0; : > "$here/check.txt"
	while [ $i -lt $(( (BLOCKS + 255) / 256 )) ]; do
		printf '%s %s\n' "$i" "$(dd if="$raw" bs=4m skip=$((i * 256)) count=256 2>/dev/null | sha256 | awk '{print $NF}')" >> "$here/check.txt"
		i=$((i + 1))
	done
	mount >> "$here/check.txt" 2>&1
	fail "the copy does not match (got $got); details saved on the stick"
fi
dd if="$first" of="$raw" bs=4m count=1 conv=notrunc 2>/dev/null || fail "could not write the first block"
want0=$(sha256 < "$first" | awk '{print $NF}')
got0=$(dd if="$raw" bs=4m count=1 2>/dev/null | sha256 | awk '{print $NF}')
[ "$got0" = "$want0" ] || fail "the first block does not match after writing it"
diskutil unmountDisk force "$disk" >/dev/null 2>&1
rm -f "$first" "$count"

# 7. Where the partition is: the kernel on the stick needs its start and ID to mount 27 from it.
offset=$(printf '%s\n' "$pinfo" | sed -n 's/.*Partition Offset: *\([0-9]*\) Bytes.*/\1/p')
puuid=$(printf '%s\n' "$pinfo" | sed -n 's/.*Partition UUID: *\([0-9A-Fa-f-]*\).*/\1/p')
printf 'result=ok\ndisk=%s\noffset_bytes=%s\npartition_uuid=%s\npartition_bytes=%s\ndisk_bytes=%s\n' \
	"$disk" "$offset" "$puuid" "$pbytes" "$bytes" > "$here/result.txt" || say "(could not save result.txt on the stick)"
sync
say "@@DONE $part $offset $puuid"
if [ "$mode" = terminal ]; then
	say ""
	say "DONE: macOS 27 is on $part and matches the original exactly."
	say "Partition: starts at byte $offset, ID $puuid (also saved on the stick in blade27/result.txt)."
	say "Now shut down (Apple menu > Shut Down), bring the stick back to the other laptop and tell Claude it says DONE."
fi
