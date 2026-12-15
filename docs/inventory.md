# Local observations on 15 December 2026
Blade RZ09-0409, BIOS 2.02, UEFI, i7-11800H, 62 GiB reported, 370 GiB available on home. Intel 8086:9a60 drives connected eDP with 2560×1440 advertised. Refresh unconfirmed. NVIDIA 10de:249c present. SSE4.2, AVX2, BMI2, XSAVE and RDRAND exposed. No full ABI or GPU proof. Service bus denied and process visibility limited. lsusb and mokutil unavailable. Secure Boot state unknown. No active workload assumptions. Builds limited to low priority. Update 17, experimental renderer, separate 26C62 and Tahoe files untouched.

| Disk | Observations | Decision |
|---|---|---|
| Sabrent internal NVMe | 1024209543168 bytes, EFI and Arch partitions, home and hosted paths on p2 | exclude nvme0n1 and descendants plus all current backing devices |
| 400_MTFDKBK5 USB | 512110190592 bytes, 600 MiB FAT, 2 GiB ext4, mounted Btrfs Fedora | reject, mounted and no visible stable by-id |

Observed sysfs chain 00:0d.0 8086:9a17 → usb2 port 2-3 → 152d:f583 interface 2-3:1.0 protocol 0x50 usb-storage. Physical connector and owner intent unverified. Never select by capacity. Private report retains labels, masked serials and holder state. Missing device namespace and possible raw opens prevent clearance. No backup or isolation verified. A future proposal must recheck all identity and ancestry data and document contents, backup, restoration, partition impact and independent recovery before asking for specific write approval.

## Version matrix
26B131 verified in extracted root/new SystemVersion.plist. Raw per-file paths, hashes, UUIDs and slices are in private/26B131.jsonl. BootKC is from laptop, overlay is work/ov/sys, cache from root/ros. Their association with this target does not verify the running disk.

| Component | Evidence |
|---|---|
| Extracted kernel | Mach-O Intel subtype 3, Darwin 27.2.0 xnu-13432.41.4~25 RELEASE_X86_64 |
| Hosted BootKC | kcgen trailer and side record lead to MH_FILESET with 81 Intel member headers including kernel, APFS and USB mass storage. No xHCI identifier found. Hash covers whole container. |
| launchd, WindowServer, loginwindow, Finder, Dock | Stock arm64 subtypes only. Each overlay adds x86_64. Both source and result SHA-256 match the Hao stub manifest. |
| dyld | Intel in both, bytes differ. mk-overlay.py stages t4/dyld. Exact modifications unresolved. |
| Cache and .01–.06 | x86_64 dyld headers, main UUID matches Hao manifest. Map and atlas are auxiliary, unresolved as executable inputs. |
| libSystem.B | Cache map text verified as Intel MH_DYLIB. private/libSystem.json hashes mapped segments excluding shared LINKEDIT. |
| Hosted reference | 25.5.0 build setting and log. Native control is Apple 12377.121.6. |
| 26C62 | Separate, prior login crash report only. Excluded from scan. |

Intel overlay launchd names /usr/lib/dyld, libhao, libhao_identity and /usr/lib/libSystem.B.dylib. The cache map resolves libSystem at 0x7ffe1c5e4000 in .06. This static chain leaves signatures, trust, HaoExec, thunk ABI, syscalls, runtime linking and launch unproven. No claim of native ARM execution or complete Intel userspace. Hosted Metal uses Linux services and cannot establish acceleration here.
