#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
cd "$HOME/blade-native27"
id=/dev/disk/by-id/usb-Micron_2_400_MTFDKBK5_00000000006D-0:0
efi=build/USB-DIAGNOSTIC/EFI/BOOT/BOOTX64.EFI
hash=a86c2aada38bd1370ebad65a2f83ad60cdd835bbcf9574b8717bebe564fa1e88
stop(){ echo "Stopped. $*" >&2; exit 1; }
for t in sudo sfdisk mkfs.fat fsck.fat wipefs lsblk udevadm sha256sum mount umount findmnt python3; do command -v "$t" >/dev/null || stop "Missing $t"; done
verify(){ printf '%s  %s\n' "$hash" "$1" | sha256sum -c -; }
verify "$efi"
python3 tools/pe.py "$efi"
[[ -b $id ]] || stop 'Micron stable link unavailable'
dev=$(readlink -e "$id")
identity(){
 [[ -b $id && $(readlink -e "$id") == "$dev" ]] || stop 'Device changed'
 [[ $(lsblk -bdnro MODEL,SERIAL,SIZE,TRAN,TYPE,RO "$id") == '400_MTFDKBK5 00000000006D 512110190592 usb disk 0' ]] || stop 'Identity mismatch'
 [[ $(lsblk -dnro LOG-SEC "$id") == 512 ]] || stop 'Unexpected sector size'
}
idle(){
 identity
 local tree
 tree=$(lsblk -nrpo NAME,TYPE,MOUNTPOINTS "$id")
 while read -r node kind used; do
   [[ $kind == disk || $kind == part ]] || stop 'Mapped device'
   [[ -z $used ]] || stop "In use: $node"
   [[ -d /sys/class/block/${node##*/}/holders ]] || stop 'Cannot check holders'
   [[ -z $(ls -A "/sys/class/block/${node##*/}/holders") ]] || stop 'Active holder'
 done <<< "$tree"
 python3 - "$dev" <<'PY'
import os,sys,pathlib
drive=pathlib.Path('/sys/class/block',os.path.basename(sys.argv[1]))
ids={p.read_text().strip() for p in [drive/'dev',*drive.glob('*/dev')]}
for row in open('/proc/self/mountinfo'):
    if row.split()[2] in ids:sys.exit('Mounted filesystem on target')
for line in open('/proc/swaps').readlines()[1:]:
    st=os.stat(line.split()[0])
    d=st.st_rdev or st.st_dev
    if f'{os.major(d)}:{os.minor(d)}' in ids:sys.exit('Active swap on target')
PY
}
original(){
 identity
 [[ $(lsblk -bnro TYPE,SIZE "$id") == $'disk 512110190592\npart 629145600\npart 2147483648\npart 509332160512' ]] || stop 'Partition layout changed'
 for i in 1 2 3; do
   [[ $(readlink -e "$id-part$i") == "$dev$i" ]] || stop 'Partition identity mismatch'
 done
}
original
lsblk -bo NAME,MODEL,SERIAL,SIZE,FSTYPE,MOUNTPOINTS "$id"
[[ ${1:-} == --erase ]] || exit 0
echo 'Erase all three Fedora partitions on the 512 GB Micron. Create a 1 GiB FAT32 diagnostic ESP. Remaining space unallocated. No macOS installer.'
read -r -p 'After verifying backups, type ERASE MICRON 06D to proceed: ' answer
[[ $answer == 'ERASE MICRON 06D' ]] || stop 'Cancelled'
sudo -v
original
mp=/run/media/razer/fedora
if findmnt -rn -M "$mp" >/dev/null; then
 [[ $(findmnt -nro SOURCE -M "$mp" | cut -d'[' -f1) == "$dev"3 ]] || stop 'Unexpected Fedora mount'
 sudo umount "$mp"
fi
udevadm settle
original
idle
verify "$efi"
for i in 1 2 3; do
 original
 idle
 sudo wipefs --lock=yes -a "$id-part$i"
 udevadm settle
done
original
idle
sudo sfdisk --lock=yes --wipe always --wipe-partitions always "$id" <<'GPT'
label: gpt
start=2048,size=2097152,type=C12A7328-F81F-11D2-BA4B-00A0C93EC93B,name=BLADEEFI
GPT
udevadm settle
idle
part=$id-part1
checkpart(){
 identity
 [[ $(readlink -e "$part") == "$dev"1 && $(lsblk -bdnro SIZE "$part") == 1073741824 ]] || stop 'Unexpected ESP'
 [[ $(lsblk -dnro PARTTYPE "$part") == c12a7328-f81f-11d2-ba4b-00a0c93ec93b ]] || stop 'Wrong partition type'
}
checkpart
sudo sfdisk --verify "$id"
sudo mkfs.fat -F 32 -n BLADEEFI "$part"
udevadm settle
idle
checkpart
dir=$(mktemp -d)
cleanup(){ if mountpoint -q "$dir"; then sudo umount "$dir"; fi; rmdir "$dir"; }
trap cleanup EXIT
sudo mount -t vfat -o nosuid,nodev,noexec "$part" "$dir"
sudo mkdir -p "$dir/EFI/BOOT"
sudo cp "$efi" "$dir/EFI/BOOT/BOOTX64.EFI"
sudo umount "$dir"
checkpart
sudo fsck.fat -n "$part"
sudo mount -t vfat -o ro,nosuid,nodev,noexec "$part" "$dir"
sudo sha256sum "$dir/EFI/BOOT/BOOTX64.EFI" | awk -v h="$hash" 'NR==1 && $1==h {ok=1} END {exit !ok}'
sudo umount "$dir"
lsblk -bo NAME,SIZE,FSTYPE,LABEL "$id"
echo 'Verified diagnostic EFI on Micron. No operating system installed.'
