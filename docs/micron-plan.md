# Micron APFS system partition plan (proposal, nothing written)

17 December 2026. Read-only facts from lsblk, sysfs and the private image.

## Target

| Item | Value |
| --- | --- |
| Drive | USB, model 400_MTFDKBK5 (Micron), serial ending 006D, 512,110,190,592 bytes, 1,000,215,216 sectors of 512 bytes |
| Partition 1 (kept) | BLADEEFI, FAT32, sectors 2048–2,099,199 (1 GiB), PARTUUID 3dcbf6d9-fd02-45c8-9f52-99fc6b4a60b4, holds the diagnostics |
| Free | sectors 2,099,200 to the end, about 476 GiB |
| Excluded | Sabrent NVMe (Arch root and /boot): never opened |

## Source

build/system-26B131-group-enmkzpgz/disk.img, partition 2. APFS container EF7B7313…, System volume 368C57E1…, grouped Data. 209,301,504 sectors (99.8 GiB, about 23 GB used). Recorded system SHA-256 d68534f6….

## Proposed change (additive)

1. Add GPT partition 2: start sector 2,099,200 (1025 MiB, 1 MiB aligned), 209,301,504 sectors, type APFS 7C3457EF-0000-11AA-AA11-00306543ECAC, PARTUUID 150DABFE-BF74-4F1D-895B-19031510D09E (the UUID the kernel is bound to), name GroupProbe. Partition 1 and its files stay as they are. About 376 GiB stays free after it.
2. Copy the image's partition 2 byte for byte into it, then read it back and compare SHA-256 over the whole partition.
3. Copy EFI/BLADE27/FLAT.BIN (the 40-driver collection) and the entry EFI to BLADEEFI, backing up the EFI folder first, as the existing launchers do.

## Local work before any write

- Rebuild the EFI binding for the Micron geometry: ESP is partition 1 at 2048 with 2,097,152 sectors and PARTUUID 3dcbf6d9…, and ROOT_START is 2,099,200. The kernel's UUID binding is unchanged.
- Rehearse in OVMF on a sparse 512 GB file with the same GPT, both PARTUUIDs and the copied container. The EFI must find the sibling and verify the collection.
- An installer that uses UDisks as the desktop user. It checks the drive identity and that partition 1 is unchanged, writes, reads back, and records a receipt. Dry-run mode first.

## Undo

Delete partition 2 (one GPT entry). Partition 1 and its backups are unaffected. Physical EFI changes are reverted by the existing launchers.

## Not covered by this step

Physical kernel entry still needs a planned F12 boot and the confirmation prompt. The mounted-root checkpoint, launchd and the desktop come after it.
