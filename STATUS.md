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

## 16 December 2026 — current checkpoint
Source b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. Native compilation experiments only. The full Apple build still lacks xcrun, compatible compiler and SDK. No matching 13432.41.4 source available locally. First prerequisite check remains clang -target x86_64-apple-macos26 -fsyntax-only tools/compiler.c.

- nice -n 15 python3 tools/extra_probe.py and bash link-extra.sh rebuilt the eight failed core files experimentally. Two qualified for the partial link. See private/allocator-audit.json and build/checked.unresolved.
- python3 tools/providers.py indexed reference symbols. nice -n 15 python3 -u tools/core_probe.py --providers > build/providers-1.log compiled 127 of 207 directly and returned nonzero. nice -n 15 python3 tools/retry_providers.py compiled the remaining 80 with experimental headers. 51 matched and 29 differed. See build/retry.json.
- python3 tools/link_providers.py --retry produced build/expanded.o with 270 source objects. Relative to the 92-object link, 714 imports resolved and 2101 new imports appeared. 2358 remain. See build/expanded-final.log and build/expanded.unresolved. No final executable or collection. The linker warns about a missing host Frameworks directory.
- python3 tools/root_probe.py compiles a separate stop-before-mount experiment with 27 warnings. See build/root.log and docs/sources.md. Never deploy this object.
- bash test.sh returned 42 passed, 0 failed, 5 hardware skips. Prior physical test selectors and blockers remain applicable. Diagnostic image readback passed. No media writes or reboot.

## 16 December — USB priority
Owner explicitly authorises erasing the 64 GB Flash Drive FIT for EFI. It now appears as sda, formerly the external SSD, which is absent. No device node or stable links visible here. Fedora ISO mount is read-only and UDisks connection denied. Nothing written to physical media. See private/current-target.json.

bash efi/preflight.sh and python3 tools/image.py --usb built a 64160400896-byte sparse GPT image for 512-byte sectors with a single 64 MiB FAT32 ESP. Remaining space is unallocated. Verify via python3 tools/readback.py build/USB-DIAGNOSTIC/Blade27-FIT.img build/USB-DIAGNOSTIC/EFI/BOOT/BOOTX64.EFI. See build/usb-image.log. The unsigned app only reads fileset headers from its own filesystem and returns to firmware. No BootKC, installer, APFS or OS. Physical boot untested. Restoring the whole image destroys Fedora Live and all stick contents. No backup confirmed. Recovery would require a saved copy or fresh Fedora media. Do not use the internal NVMe or external SSD. No reboot authorised.

Native b51c3e0 baseline unchanged. Additional probes compiled 428 of 636 directly, 204 retried, 127 matching records. python3 tools/link_providers.py --remaining --retry linked 555 additional objects. build/wide.log records 2736 unresolved symbols. No executable kernel. bash test.sh reports 43 passed, 0 failed, 5 hardware skips as above.

## 16 December — external destination reconnected
Owner requests erasure and native macOS installation on the external drive. The 512110190592-byte 400_MTFDKBK5 is now sdb with FAT, ext4 and mounted Fedora Btrfs. The FIT stick is sda. Both lack visible device nodes and stable links, and UDisks denied access. See private/hdd-recheck.json. No erasure or installation. Native kernel and installer still missing. Recheck via python3 tools/target.py and llvm-nm -u -j build/wide.o | sort -u | wc -l. Do not deploy the FIT diagnostic image to this disk.

## 16 December — external HDD follow-up
Observed Micron USB disk with one 1 GiB FAT32 BLADEEFI partition. No APFS partition. Device nodes remain inaccessible and the ESP files could not be read. Owner reported running the preparation script. Do not repeat the erase.

Source b51c3e0. The original index filtered out .cpo C++ objects. nice -n 15 python3 tools/core_probe.py --platform now tests 111 stock C++ units plus four corecrypto files with corrected headers. 30 compiled and 85 failed under the limited C++ allocator probe. See build/platform.log. nice -n 15 python3 tools/cpp_probe.py produced 40 additional speculative objects from matching type names and sizes with 45 unresolved. They are excluded from linking because the reference is a different XNU version and matching sizes cannot establish field layout.

python3 tools/link_platform.py adds 27 objects including the isolated stop-before-mount IOKit probe to build/wide.o. build/platform-stop.o remains relocatable with 2875 undefined symbols. See build/platform-link.log. No executable or boot collection. Actual build still needs compatible compiler, SDK, source and driver inputs. python3 tools/restore_inventory.py inspected 180 restore identities and 14 cache paths. The three EFI entries are SMC and USB-C firmware tools, never use them as a loader. No standalone boot.efi or BootKernelExtensions.kc at checked extracted paths. See private/restore-inventory.json. Archive scan does not inspect nested disk images. bash test.sh returned 43 passed, 0 failed, 5 hardware skips as documented above.

## 16 December — Mach and BSD interfaces and external-root staging
Native b51c3e0. nice -n 15 python3 tools/generate_interfaces.py compiles 34 Mach stubs using local migcom and three syscall sources from the Apple tree. bash link-interfaces.sh produces build/interfaces.o with 47 prior symbols resolved and 228 more dependencies exposed. 3056 remain in build/interfaces.unresolved. See build/interfaces-link.log. Reference flags and generated headers remain probe inputs. No final kernel or transfer.
nice -n 15 python3 tools/stage_runtime.py created build/runtime-26B131-i97ru59w/verified.json and 2872 hash-verified files in four isolated trees. Regular copies only, no original ownership, extended attributes, signatures verification, boot snapshot or APFS preparation. No mounted system or external drive changed. The external partition is still inaccessible here. bash test.sh yielded 46 passed, 0 failed and 5 prior hardware skips. First full-build dependency check remains clang -target x86_64-apple-macos26 -fsyntax-only tools/compiler.c.

## 16 December — interface coverage and control-only dependency analysis
Native branch b51c3e0. Updated layout probe to account for scoped anonymous structures with the same spelling but different sizes, parenthesized typeof and qualified pointers. Rechecked the four previous failures with python3 tools/retry_providers.py --remaining --failed-only. Two records matched the reference, two differed.
Rebuild sequence after existing probes: python3 tools/link_providers.py --remaining --retry, python3 tools/link_platform.py, python3 tools/generate_interfaces.py, bash link-interfaces.sh, python3 tools/control_link.py, python3 tools/map_imports.py. The 42 generated objects compile. build/interfaces.o retains 3126 undefined symbols. build/control-only.o adds 110 experimental objects excluded by the comparison, solely to measure the older source tree. It still contains the mandatory pre-mount stop. Never deploy either output. 1241 control imports remain. build/imports.json maps 1213 to reference symbol providers, chiefly IOUserClient and IORegistryEntry. No ABI compatibility inferred. Missing full Apple toolchain remains a build blocker.
bash test.sh returned 46 passed, zero failed and five hardware skips listed above. No physical writes or reboot.

## 16 December — Intel IOKit and libkern control link
Apple b51c3e0. Rebuild with bash tools/build_classes.sh after the platform and control-only probes, then python3 tools/map_imports.py --classes. See build/classes.json, build/class-link.log, build/class-control.unresolved and build/class-imports.json. Of 85 previously failing units, 75 compiled. Only 61 additions passed the fixed and variable allocation record subset checks, including IORegistryEntry and IOUserClient. Excluded 14 differing and 10 unresolved units. The older baseline still contains experimental mismatches and the pre-mount stop. build/class-control.o is a relocatable experiment only. 430 prior imports resolved, 171 introduced, 982 remain. Mapped 954 by reference symbol names. Largest remaining providers include IOPMrootDomain and IOMemoryDescriptor. No proof of ABI compatibility.
First compiler blocker reproduced with clang -target x86_64-apple-macos26 -fsyntax-only tools/compiler.c (missing XNU allocator builtins). Next isolated investigation: python3 tools/class_layout.py iokit__Kernel__IOPMrootDomain.cpp iokit__Kernel__IOMemoryDescriptor.cpp. Local SerData and template argument T still lack unambiguous support. bash test.sh returned 49 passed, 0 failed, 5 previously documented hardware skips. No physical device changes or boot test.

## 16 December — single-pass Intel control link and DriverKit inputs
Apple b51c3e0, 25.5.0 control configuration. Rebuild the C++ and link stages from existing probe inputs with nice -n 15 bash tools/rebuild_control.sh. Evidence in build/rebuild-control.log, build/classes.json, build/native-extra/report.json, build/native-control.members and build/native-control.unresolved. 82 of 85 C++ units compiled, 64 matched the allocator comparison and 18 differed. Three remain unsupported including multiple inheritance in IONVRAM. The comparison-filtered additions left 967 imports. A separate older-source experiment added 12 differing non-test units, leaving 685. A single pass preserving private externs reduced this to 155. Eight additional objects reduced this to 92. The 1010 objects plus entry archive form build/native-control.o, a relocatable measurement only. Pre-mount stop retained. It includes incompatible allocator records, including an 80-byte ioGMDData header versus 56 bytes in the owner reference. No boot or compatibility claim.
First full-build blocker remains missing Apple compiler builtins. For the interface stage run python3 tools/driverkit_inputs.py to regenerate build/driverkit-inputs.json. All 18 DriverKit declarations are present and account for 56 unresolved names by provider mapping. No local iig or xcrun found. Generation needs a compatible executable and SDK via --generate --iig PATH --sdk DIRECTORY. The generator invocation follows iokit/DriverKit/Makefile and remains untested. Other imports include 18 section and segment boundaries, 6 other mapped names and 12 unmapped names including logging, profiling and VM APIs. Linker warns about absent system framework directory. bash test.sh ran 57 tests, 52 passed, zero failed, same five hardware skips documented above. No media changes or reboot.

## 16 December — kernel C++ runtime, BSD devices and VM aliases
Apple b51c3e0 with the 25.5.0 control settings. From the previous native-control build, run bash tools/build_abi.sh then bash test.sh. The larger tools/rebuild_control.sh now includes this stage. build/abi-control.o contains 1012 objects plus the Intel entry archive. Relocatable only, with the existing pre-mount stop and older source mismatches. No bootable kernel.
Recompiled 74 destructor users with kernel C++ flags and verified their allocator records were unchanged. Preserved KLDBootstrap cleanup in __KLDDATA using the LLVM Mach-O destructor option and libsa segment rules. Generated 15 BSD device initializers from MASTER and MASTER.x86_64. Verified all three VM aliases share implementation addresses and checked OSValueObject<int> against the reference. Six imports resolved and none introduced. See build/abi-link.log, build/abi-control.resolved and build/abi-control.unresolved. The 86 remaining imports include 56 IIG names, 3 IODTNVRAM symbols, 18 segment or section boundaries and 9 other symbols. build/nvram-probe.json shows three providers with two unmatched allocator records. This object stays isolated.
First full compiler blocker still reproducible with clang -target x86_64-apple-macos26 -fsyntax-only tools/compiler.c. Interface generation still needs a compatible iig and SDK. Linker reports missing framework search directory. bash test.sh ran 63 tests, 58 passed, zero failed, five prior hardware skips. No media writes or reboot.
