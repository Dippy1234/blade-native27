"""The Surface stick: the 64 GB Samsung FIT "BLADE" (64160400896 bytes, 512-byte sectors, USB 090c:1000).
  1  BLADE-EFI   FAT32, 1 GiB: our loader (EFI/BOOT/BOOTX64.EFI) and the kernel collection (EFI/BLADE27/FLAT.BIN)
  2  Recovery    Apple's macOS 26 Recovery (BaseSystem 25G83, HFS+), the whole partition of the unpacked BaseSystem.dmg
  3  BLADE-DATA  exFAT, the rest: the installer and room for files
Nothing here opens a device; tools/surface_write.py writes the stick, with the owner's OK."""
DISK_BYTES=64160400896
DISK_SECTORS=DISK_BYTES//512
USB_ID=(0x090c,0x1000)
ESP_START,ESP_SECTORS=2048,2097152
ESP_UUID='609F6D18-B25E-451E-89AE-51C90C4D02BA'
BASESYSTEM='build/recovery/basesystem.raw'           # qemu-img convert -f dmg of the saved BaseSystem.dmg (sha256 edddd0d5869caaa1...)
BASESYSTEM_START,BASESYSTEM_SECTORS=34,4949459       # its one HFS+ partition
ROOT_START=ESP_START+ESP_SECTORS
ROOT_SECTORS=BASESYSTEM_SECTORS
ROOT_UUID='D5C7F057-95B8-4052-8727-9B3844B9EF0F'
ROOT_TYPE='48465300-0000-11AA-AA11-00306543ECAC'     # Apple HFS+
DATA_START=(ROOT_START+ROOT_SECTORS+2047)//2048*2048
DATA_UUID='F19905D4-3097-4FEA-88EC-840C53458133'
DATA_SECTORS=DISK_SECTORS-34-DATA_START
assert DATA_SECTORS>0
