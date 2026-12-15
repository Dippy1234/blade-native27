# Blade Native 27
Apple control ac9718fb1af618d5ce8678d0dc6e8a58f252216f throughout. No physical actions approved.

## Inventory
Blade confirmed. Internal NVMe and mounted USB excluded. See private/host-*.txt and private/26B131.jsonl. First compatibility blocker is stock ARM-only launchd. Recheck via bash scan.sh and python3 tools/cache.py.

## Build
bash build-xnu.sh compiles bcopy and bzero and an isolated start probe using reference offsets. See build/xnu-*.log. Full build blocked at /usr/bin/xcrun -sdk macosx.internal -show-sdk-path. Verify this on a provisioned builder before retrying. See docs/sources.md.

## Firmware
bash efi/build.sh produced build/EFI/BOOT/BOOTX64.EFI. See build/efi.headers and build/efi.sha256. Firmware marker unobserved. No approved media or maintenance window. Next run python3 tools/pe.py build/EFI/BOOT/BOOTX64.EFI.

## Intel development update
Native revision b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86 on Apple ac9718f supersedes the original probe. See docs/sources.md, docs/xnu-port.md and docs/inventory.md. From the project root run the following independently.

- clang -target x86_64-apple-macos26 -fsyntax-only tools/compiler.c reproduces both missing builtins, see build/compiler.log.
- nice -n 15 python3 tools/entry_probe.py rebuilds Intel objects. build/intel-2.log shows 62 of 64 compiled. cpu_topology.c and locks_i386.c fail at allocator metadata. Symbols in build/entry, first compiler trap error in build/first-trap.log. No linked kernel, UUID or execution checkpoint.
- bash build-xnu.sh records the full-build prerequisite failure in build/xnu-*.log. First provision a compatible compiler, SDK and host tools.
- bash scan.sh && python3 tools/cache.py > private/libSystem.json && python3 tools/compare.py reproduces the 26B131 evidence. Five stock ARM-only programs match Hao stub conversions. Runtime compatibility open.
- python3 tools/plan.py ../macos27/root/new/System/Library/Kernels/kernel is an offline layout dry run. See build/plan.json and build/layout.json. No executable handoff.
- python3 tools/target.py gives a private report. Both disks excluded. No approved target.
- python3 tools/image.py generates a new diagnostic fixture. python3 tools/readback.py build/diagnostic-5vr20w0s/disk.img verifies the existing fixture. See build/image.log and build/readback.txt. Only 512 MiB synthetic GPT with 64 MiB ESP. Empty APFS-type reservation, no container or root selection. Never install this test image.
- bash test.sh runs the suite after entry probe configuration exists. build/tests.log records 26 passed, 0 failed, 5 skipped. Compilation failures above are separate.

## Deferred physical tests
The following exact commands select skipped test records from the project root. None initiates a boot. No shell command can perform the manual one-time firmware selection. All require separate named media approval, verified backup, internal-storage isolation, scheduled shutdown and explicit reboot approval.

| Test selector | Blocker and future observation |
|---|---|
| PYTHONPATH=tools:tests python3 -m unittest -v test_native.Physical.test_uefi | Mounted target excluded. Use one-time external UEFI entry and photograph Blade marker and device path. |
| PYTHONPATH=tools:tests python3 -m unittest -v test_native.Physical.test_xnu | No linked kernel or transition. Capture kernel trace and symbolize last checkpoint. |
| PYTHONPATH=tools:tests python3 -m unittest -v test_native.Physical.test_external | No verified driver chain, test volume or APFS root. Match post-handoff marker and volume UUID before root. |
| PYTHONPATH=tools:tests python3 -m unittest -v test_native.Physical.test_desktop | No system boot. Verify uname -a, sw_vers -buildVersion, diskutil info /, PID 1, dyld, native process architectures, login and responsive desktop. |
| PYTHONPATH=tools:tests python3 -m unittest -v test_native.Physical.test_recovery | No initial boot. Repeat cold boot, power off, disconnect, confirm Arch with findmnt -T / and systemctl --user is-active blade27.service. Compare configuration and hashes without changing service state. |

## USB installation request, 15 December 2026
Owner permits erasing the 64 GB installer stick and 512 GB external destination for installation. No reboot permission. This updates earlier permission notes. Both devices mounted and stable links unavailable. See private/usb-review.json. Flash Drive FIT 64160400896 bytes has Fedora Live and FAT. 400_MTFDKBK5 512110190592 bytes has FAT, ext4 and mounted Fedora Btrfs. No verified backups or recovery plan. No usable installer, linked native kernel or APFS root. No formatting, unmount or media writes. Recheck with python3 tools/target.py and rerun the compiler prerequisite check above before media preparation.

## Latest checkpoint · 15 December 2026 · supersedes earlier build counts
Native source b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. Experimental evidence described in docs/sources.md. Run these from the project root.

1. nice -n 15 python3 tools/entry_probe.py produced 80/80 Intel objects and build/entry/intel.a. See build/intel-5.log. python3 tools/verify_types.py checks the three narrowly scoped allocator records.
2. nice -n 15 python3 tools/core_probe.py compiled 10/18 additional units. Expected nonzero exit on this host. See build/core-2.log and build/core/*.log. Failures in kalloc, task, processor, thread, kern_exec, vfs_subr, IOStartIOKit and IOService. First prerequisite check is clang -target x86_64-apple-macos26 -fsyntax-only tools/compiler.c. All three Apple type builtins unavailable here. See build/compiler-current.log. A compatible compiler and SDK, native config generation and the remaining kernel sources must build before final link.
3. bash link-probe.sh produced build/partial.o with 848 unresolved symbols including _vfs_mountroot and _IOKitBSDInit. See build/link.log and build/partial.unresolved. This is a relocatable object only. No kernel transfer or installation.
4. nice -n 15 python3 tools/runtime.py verified all 963 manifest triples. See private/runtime.json. python3 tools/drivers.py > private/drivers.json checks separate driver graphs. The 25G342 results are controls only.
5. bash test.sh after those probes gives 31 passed, 0 failed, 5 physical skips. The eight compile failures are separate. Hardware selectors and reasons above still apply. EFI readback unchanged. Neither physical device node nor stable links visible here. No formatting, media writes, unmounts or reboot.
