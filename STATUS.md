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

## 16 December — first linked Intel research executable and EFI layout dry run

Apple XNU b51c3e0, older control only. Run bash tools/build_research.sh from the ABI control. build/research-rebuild.log records the repeat. Apple libdispatch logging resolved five imports, leaving 81 in build/firehose/logging-control.o. Strict independent link diagnostic build/logging-link-kayuw78b/result.json reports 61 missing symbols after linker-generated boundaries. The separate generated-source comparison resolved 56, leaving 25 relocatable imports and five strict link failures in build/research-link-jro_neck/result.json. The independent toolchain still lacks XNU allocator builtins, the matching SDK, iig and profiling runtime.

Only the research variant adds cached generated interfaces, older incompatible NVRAM layouts and the explicit profiling export exclusion. build/iig-research/kernel.layout-probe is an x86_64 MH_EXECUTE with no undefined symbols, SHA-256 5e4d0a4bf1a3671dbcaa80f49d6340c363878dc5e249331de5245bee4f7ed6cc. A repeat produced the same digest. Linker still warns about the missing system frameworks directory. See kernel.map, entry-check.json and dryrun.json in that directory. LC_UNIXTHREAD matches __start and _pstart at 0xffffff80001b6000, simulated low entry 0x1b6000, file offset 18354176. EFI reader and host parser agree. Eight ranges and 2728 zero-fill bytes checked. 62 tests passed, zero failed and five hardware skips as previously listed.

Do not deploy this executable. No XNU code ran. The pre-mount stop remains, no compatible signed Intel BootKC or verified external-root driver chain exists, and the returning EFI preflight has no handoff. The external block devices are unavailable here. No physical writes or reboot. The next independent input check is python3 tools/driverkit_inputs.py. Actual generation requires a compatible iig and SDK, as recorded above.

## 16 December — research kernel exports, external-root driver checks and offline boot arguments
Pinned b51c3e0 older Intel control. Run nice -n 15 bash tools/build_research.sh after the ABI build. build/research-symbolsets.log records the repeated link. build/iig-research/kernel.layout-probe now has SHA-256 84d38280817d8667330b3ac3140ed22d31e65fe5e25b254e2480b49f280e8864, nine mapped ranges, 3040 zero-fill bytes and simulated entry 0x1b6000. Earlier digest and eight-range totals are superseded. Nine symbol sets embedded and 113 alias address pairs verified. All previous research exclusions, older allocator differences and the pre-mount stop remain. The independent strict link still reports 61 unresolved names.
Read-only 25G342 driver scan in build/driver-symbols.json. 23 Intel drivers, 11355 required references and six weak references. No unresolved names in the research comparison after adding two IODTNVRAM exports. AppleEFINVRAM requires these absent stock exports. No driver loading or version compatibility proved. The 26B131 extracted tree still lacks the complete Intel driver chain.
Run python3 tools/handoff.py for the synthetic boot page and Apple tree parser test. build/handoff/report.json records five covered ranges and a 256-byte synthetic tree. Run bash efi/preflight.sh to build the returning EFI survey in build/preflight/EFI/BOOT/BOOTX64.EFI. It checks [0x100000,0x185e000) against the firmware map. The handoff object is separate. 70 software tests passed, zero failed, five prior hardware skips. ASan and UBSan passed the host parser, availability, preflight and handoff harnesses.
Blocking native boot are the independently generated interfaces and compatible toolchain, verified Intel collection and external-root drivers, and a tested EFI transfer path. No Linux-host collection builder located. The available kmutil is a macOS Mach-O. Sysfs shows the Micron on USB 2-3 with a 1 GiB partition but /dev/sda and /dev/disk/by-id are absent. No physical writes, firmware changes, boot or installation.

## 16 December — USB root matching and handoff identities
The relinked research kernel has SHA-256 3025d65e3c01dcbac2b8b49505a9031e6e456fff337a7e0f4ade374f71d3eb25. EFI now supplies both synthetic root identifiers in a 452-byte test tree. The pre-mount stop remains. The 25G342 study now covers 29 Intel drivers and 13,646 required references. All 11 selected personality checks and 197 driver dependency version checks passed offline. Runtime matching, collection loading and transfer remain unverified. 73 tests passed, five hardware skips. No external writes or reboot.

## 16 December — first linked Intel research collection
A local Linux-side research builder was located, superseding the earlier search result. Repeated builds of build/collection-research/zero-slide.bin produced SHA-256 81da25eca8de444f2c43190b53424e5cbea221a1f7b8c2fa3cd995665e58c529. This is a 36,216,832-byte flat memory image with the MH_FILESET header at offset 0x185a000, 30 executable images and 42 prelink records. It uses the 25G342 study inputs and the experimental kernel above. It is unsigned and has no slide support. No macOS 27 boot has been demonstrated.
The simulated boot page places the header at physical 0x195a000 with entry 0x1b6000. A separate 120-byte transition object passed byte checks only. The returning EFI survey at build/preflight-collection/EFI/BOOT/BOOTX64.EFI checks [0x100000,0x238c000) including two scratch pages. It cannot start XNU. 77 software tests passed and five hardware tests skipped.
Native transfer still needs actual firmware memory and CPU state checks, interrupt handling, a tested loader, validated drivers and an external APFS system. The mandatory pre-mount stop and independent toolchain gaps remain. No block device node for the Micron was visible and no physical media or firmware changed.

## 16 December — EFI research collection staging
Local diagnostic image build/collection-38n6gtac/disk.img, SHA-256 a5870adb4a350a890c49a4b1e394a88a9193479ac987f85c430188cfcc85d0c4. A 128 MiB regular GPT image with one 64 MiB FAT32 ESP contains EFI/BOOT/BOOTX64.EFI and EFI/BLADE27/FLAT.BIN. No APFS partition, installer or root. The EFI checks the exact collection size and digest. It requests LoaderData at 1 MiB through 0x238c000 exclusive, reads into the allocation and releases it. If unavailable it can check the file in a temporary pool and reports the placement failure separately. Returns to firmware with no kernel execution.
78 software tests passed and five hardware tests skipped. The fixed placement test used a host buffer. No physical firmware test or disk writes. The Micron remains visible through sysfs only. Actual placement, firmware transition, root discovery and userspace remain unproven. The earlier kernel stop before mount still applies.

## 16 December — firmware boot page rehearsal
Latest local diagnostic build/collection-blwg2c9z/disk.img has SHA-256 7035122a14957e4927b41449eacf9e3ca60a442f1c529638794aed3cb1d46729. This supersedes collection-38n6gtac. The EFI application now surveys CPU paging flags and can build an Intel XNU boot page from firmware input while the verified collection remains in LoaderData. It discards the device tree and releases the allocation before returning. No synthetic root IDs are supplied to firmware. The image has no APFS system or installer and cannot launch XNU.
The new range is [0x100000,0x43ce000). Boot arguments at 0x238c000 and early page allocation at 0x23ce000 agree in the host tests. 78 software tests passed, five physical tests skipped. The Micron still has a single 1 GiB partition visible in sysfs and no accessible block node. No disk deployment, firmware change or reboot. Native CPU state, low memory availability, a usable external APFS root and actual transfer remain unverified.

## 16 December — Blade CPU dispatch, reference clock and ACPI
Latest local diagnostic image build/collection-7n8e2p2m/disk.img has SHA-256 47d7f519a8148f74574753e8ac06fa5c7c4e792a417fd208de3adebcce7527f3. The research kernel is now 5e4c61869fd3f6a8248265286dd3761fd283cad453b36e9043cf90f14d9ab30a and the unsigned collection is 0b99de25adaebe8f4039773858ebb6da46ca7597e2c7778d51188f04074ea2cb. Earlier images lack the Blade CPU patch and clock property.
The original family-6 dispatch rejected model 0x8D. The experimental build selects Ice Lake family behavior for the observed 120/2 ratio, retaining the real model and features. The EFI rehearsal checks the Intel signature, ratio and 38.4 MHz reference and publishes ARTFrequency. The system-table CRC and ACPI 2+ XSDT/MADT path are checked before boot-page rehearsal. 81 software tests passed and five physical tests were skipped. Hardware execution, MSR behavior and clock accuracy after startup remain untested.
The kernel is still stopped before mount by design. The EFI returns without executing the kernel. A final EFI runtime map and conversion, external APFS root, real driver startup and physical firmware evidence are absent. The Micron is visible through sysfs but no block node is available. No physical writes or reboot.

## 16 December — EFI runtime address rehearsal
Current diagnostic build/collection-rwsvda1m/disk.img, SHA-256 4469f81a7b001f9f2c3f99af7ffff7b24e84cf33e0d9f91dfea6a1c0de268f65, supersedes collection-7n8e2p2m. Same Blade research kernel and 29 drivers. The diagnostic projects runtime mappings on a private copy only. Real firmware pointers and runtime attributes are inaccessible from this session. 81 software tests passed, five hardware skips. No transfer, installation, disk writes or reboot.

## 16 December — first GPT test image with the supplied APFS System volume
Current private image build/system-26B131-dnfj3j6y/disk.img (16 GiB). SHA-256 0fdfe0a175877cf96085c272dd383e0eac4920a1095a7ac8e6cc34734cb6b5f3. The 64 MiB FAT32 ESP holds the returning x64 EFI and Intel research collection. The second partition contains the supplied 14,289,993,728-byte System container. The image passed GPT and FAT checks, complete System readback and simulated EFI sibling selection. This image is for offline diagnostics only. Its GPT differs from the physical drive. Do not flash it as an installer.
The System volume is ungrouped. It has no Data or Preboot companion. The stock launchd in the supplied extraction lacks an Intel slice. The experimental Intel launchd, Hao libraries and Intel cache remain separate. Static dependency tracing found all required library names, with one weak dependency absent. It does not establish ABI compatibility or execution. No Apple seal, volume group, installation or kernel execution was verified.
85 software tests passed and five hardware tests skipped. Blocked on a tested firmware transition, post-takeover external root proof, a writable APFS installation layout and a working Intel runtime. The Micron is visible through sysfs, with no block node in this environment. No physical writes, mounts or reboot. The kernel's stop before root mount remains in force.

## 16 December — verified 26B131 System/Data group, experimental Intel userspace and 40 extensions
The latest private diagnostic is build/system-26B131-group-enmkzpgz/disk.img. This sparse 100 GiB file occupies about 23 GiB. It has fresh GPT identifiers, a native project ESP and the APFS partition copied from the owner's offline stage1.raw. The volume group contains System and Data with separate Preboot and VM volumes. All 2872 staged file hashes plus nine Intel shared-cache files matched direct APFS reads. No live macOS disk or qcow2 was attached or modified.
The diagnostic EFI now checks all four volume superblocks plus the container, checkpoint and object map. The XNU collection has 40 Intel extensions including pthread. Full APFS readback after replacing only the project file's previous ESP matched SHA-256 d68534f6aa09398aab89e24c1194df9e643747f7a48098bf3d3ddae3dc387576. See verified-esp.json beside the image. 87 software tests passed, five hardware tests skipped.
This file contains experimental data and must stay private. It is neither a clean installer nor verified boot media. No boot services exit, kernel execution, APFS mount or desktop startup was attempted. Physical testing still needs accessible external media, hardware readiness checks and an approved maintenance window. The pre-mount guard remains in the kernel. The Micron is still absent from /dev and there was no disk deployment or reboot.

## 16 December — standalone Intel vstart checkpoint built, hardware entry unverified
Apple source b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. Private build/vstart/ENTRY.EFI is an opt-in kernel entry test with a built-in halt before drivers. It is separate from every fallback EFI and the APFS image. SHA-256 88dbeed910085158507548360899bf7cbea2be6dd636662a2b291135acf6a3ba. Rebuild with `python3 tools/vstart.py` using the existing Intel research inputs. This control still depends on generated headers and the research link workarounds.
Evidence in build/vstart/kernel.json, checkpoint.dis, link.log and regression.log. The firmware handoff has only been simulated. No physical kernel marker, external storage takeover, installation or userspace startup. 90 software tests passed, zero failed and five hardware checks skipped.
The first physical blocker is incomplete device visibility. The 512110190592-byte USB Micron appears in sysfs but no corresponding block node or stable by-id path is visible. The read-only report in build/vstart/target.json rejects it. Next check in a device-visible session with `python3 tools/target.py`. Before hardware testing resolve platform quiescence, verify the firmware diagnostic, backup and internal disk isolation, and obtain approval for the specific media operation and maintenance window. No physical deployment or reboot performed.

## 16 December — temporary interrupt table and desktop dependency checks
Pinned Apple XNU b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. Rebuild both private diagnostics with `python3 tools/vstart.py`. The first stops at vstart. The second stops after XNU prepares the boot CPU interrupt table and calculates physfree. It displays XNU IDT OK only when the active table, 32 interrupt gates and memory boundaries match expectations. Neither diagnostic is an installer. Both now validate loader page ownership on every final memory map. Evidence in build/{idt,vstart}/checkpoint.dis and kernel.json.
Offline desktop check with `python3 tools/desktop.py` found no unresolved required library names across eight programs. build/desktop.json records remaining weak dependencies. All eight experimental Intel slices depend on Hao. ABI compatibility and native execution remain unverified.
94 software tests passed, zero failed, five hardware checks skipped. See build/idt/regression.log. The target report build/idt/target.json still rejects the USB drive for incomplete visibility and missing identity. Next read-only check is `python3 tools/target.py` in a session with block node visibility. Actual entry requires platform quiescence review, an approved physical media plan and a maintenance window. No physical writes, mounts, firmware changes or reboot.

## 16 December — platform expert diagnostic
Apple b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. The new build/platform-entry/PLATFORM.EFI uses the Blade ART clock profile and firmware RNG to build a minimal device tree. The diagnostic calls PE_init_platform directly after the early IDT setup, omitting serial I/O and KC setup. Its XNU PE OK marker requires XNU's SecureDT reader to recover the 38.4 MHz clock, memory-map node and nonzero 64-byte seed. This is a separate halt probe, with no installation path. Rebuild with `python3 tools/vstart.py`.
95 passed, five physical tests skipped and no failures. Evidence in build/platform-entry/regression.log, checkpoint.dis and pe.dis. The first physical blocker remains incomplete access to the target. Next check with `python3 tools/target.py` from a session exposing the device nodes. No physical deployment or firmware handoff.

## 16 December — initial four-level page tables
Apple b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. build/tables-entry/TABLES.EFI adds a checked 506-page reservation beyond the boot data. The temporary kernel stops after filling its first four levels, before early_random, the physical mapping, double map and CR3 switch. Its XNU PT OK banner has not been observed on hardware. Rebuild with `python3 tools/vstart.py` then run `python3 tools/initial_tables.py`. See build/initial-tables/report.json and build/tables-entry/checkpoint.dis. The external target is still inaccessible by stable device node. No deployment or reboot.

## 16 December — physical and double mappings rehearsed in host memory
Pinned Apple XNU b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. Run `python3 tools/map_rehearsal.py` after the four probe builds. build/initial-tables/maps.json describes a 64 GiB configuration under all 256 L3 offsets. The pinned mapping code generated 68 GiB of direct mappings and a second mapping for __HIB. 578 pages total are needed through this point, including 72 after the TABLES.EFI checkpoint. The fourth probe deliberately still stops at page 506. No kernel has switched to the generated tables.
A separate host-only framebuffer mapping test preserved the kernel entries for a synthetic high address based on the Intel BAR. Actual firmware GOP placement is unknown. The first hardware blocker remains missing external device access and identity in build/initial-tables/target.json. Next read-only check is `python3 tools/target.py` with device visibility. No media write, boot or firmware change. Native entropy initialization, IDT remapping, CR3 switch and storage takeover remain unverified.

## 16 December — boot seed consumption and randomized map diagnostic
Apple b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. Rebuild via `python3 tools/vstart.py`. The separate MAPS.EFI probe requires the modeled 64 GiB SMBIOS configuration, reserves 578 pages, calls early_random once and checks seed erasure and both inactive mappings. Evidence in build/maps-entry/checkpoint.dis, pe.dis and regression.log. The host tested Apple's seed reader and mapping logic with synthetic inputs. No hardware entropy or physical marker verified. Target visibility is still incomplete in build/maps-entry/target.json. No external write or reboot.

## 16 December — isolated kernel address-space switch built, no live handoff
Apple b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. The sixth private probe is build/switch-entry/SWITCH.EFI. Its XNU CR3 OK marker requires readback after activating the new root, a high GDT alias, intact boot IDT gates and accessible high boot arguments. It halts before per-CPU startup and storage. The marker has not been seen. No EFI was deployed or executed. All five earlier probes retain their hashes.
Rebuild using `python3 tools/vstart.py`, then run `python3 tools/map_rehearsal.py`. Evidence in build/switch-entry/kernel.json, checkpoint.dis, pe.dis, regression.log and build/initial-tables/maps.json. 96 passed, zero failed and five physical tests skipped. The diagnostic requires 64 GiB reported via SMBIOS and a BGR framebuffer above the 68 GiB direct mapping. These firmware conditions remain unconfirmed. The SSD still lacks both an accessible block node and stable identity links. Next read-only check is `python3 tools/target.py` with full device visibility. Hardware testing needs platform quiescence review, approved media and a maintenance window. No installation, physical write or reboot.

## 16 December — boot CPU descriptor and syscall diagnostic
Apple b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. build/cpu-entry/CPU.EFI adds CPU 0 allocation, descriptor setup and system-call initialization after the diagnostic CR3 switch. XNU CPU OK requires descriptor, GS and system-call register checks. No physical marker observed. Rebuild with `python3 tools/vstart.py`. Evidence in build/cpu-entry/cpu.dis, kernel.json, regression.log and build/initial-tables/cpu-maps.json. The 512 GB USB drive still lacks a block node and stable identity in this session. No deployment or reboot.

## 16 December — early Intel clock probe
Apple b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. build/clock-entry/CLOCK.EFI proceeds through the XNU boot stack transition into i386_init. The halt marker requires expected 2.304 GHz TSC and bus values, an advancing mach_absolute_time and the intended stack. Host tests exercised tsc_init with a modeled CPU, EFI tree and no privileged calls. No native clock or physical boot was verified. Rebuild via `python3 tools/vstart.py`. See build/clock-entry/clock.dis and regression.log. The first physical blocker is unchanged in build/clock-entry/target.json. No deployment, reboot or firmware changes.

## 16 December — complete private diagnostic image
Pinned Apple XNU b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. build/probe-set-usfa_ovk/disk.img is a 260 MiB regular file with one 256 MiB FAT32 ESP. Its fallback is the returning survey. Eight optional XNU probes reside in EFI/PROBES. There is no APFS partition or installer. Keep this diagnostic private and separate from the 26B131 System/Data image. Never overwrite an existing external partition layout with this file.
Rebuild via `python3 tools/vstart.py && python3 tools/probe_image.py`. GPT, FAT and all nine EFI file readbacks passed. See build/probe-image.log, build/probe-set-usfa_ovk/verified.json and regression.log. 97 software tests passed, zero failed, five hardware checks skipped. No native boot observed. The first physical blocker is incomplete device access. Next check is `python3 tools/target.py` in a session exposing the stable block nodes. The intended drive needs a fresh identity, usage and backup review before any deployment. No external media, firmware or boot order changes.

## 16 December — desktop installation helper for the returning EFI survey
The current environment still lacks the Micron block nodes and stable links. No file was copied to the physical SSD. The desktop and application menu launcher Install Blade EFI Diagnostic checks the named external USB disk and its existing 1 GiB BLADEEFI partition, shows the scope, verifies a local backup of the EFI directory and copies only the returning BOOTX64.EFI. The source is pinned by SHA-256. No formatting or reboot. Hardware installation and boot remain unverified.

## 16 December — owner reports running the EFI installer
Verified the local backup at private/efi-backups/BLADEEFI-s7dt3kbp/EFI/BOOT/BOOTX64.EFI against the previous USB diagnostic. The external partition is currently unmounted and inaccessible here. The backup confirms that the helper reached the backup stage. Final SSD readback and a physical firmware marker have not been independently observed. The next physical test is the returning survey only, pending a planned shutdown with the owner.

## 16 December — F12 visibility and launcher repair
The owner saw no output after selecting the SSD. The earlier survey returned immediately. Physical execution remains unconfirmed. A subsequent launcher screenshot showed a checksum refusal. The desktop launcher now uses a separate verified copy of the 30-second diagnostic with SHA-256 2ebad33adaa501b0c6df4e6ece27eebe5bbcf2958b020c5bf5a0720d01190eb0. The survey shows BLADE 27 and returns to firmware. No macOS handoff or SSD update from this session.
Pinned XNU b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. Local regression passed 101, failed 0, skipped 5. See build/f12-regression.log and build/probe-set-kmelcu6p/verified.json. Next local check after owner installation is `find private/efi-backups -name verified.json -print -exec cat {} +` to compare the readback receipt with the expected digest. F12 still needs owner observation.

## 16 December — physical FAT error blocks F12 validation
Pinned XNU b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. The Micron BLADEEFI filesystem was forced read-only after an invalid cluster chain (build/repair-kernel.log). Its directory still lists a 6656-byte fallback. The 8192-byte replacement is unconfirmed. No physical repair, write or reboot performed here. Owner can open Repair Blade EFI to back up, inspect and separately approve repair. Next evidence check is `find private/efi-backups -name '*.checked' -print`. Local regression passed 105, failed 0 and skipped 5 (build/repair-regression.log).

## 16 December — physical UEFI milestone passed on the Blade
The owner photos in ~/Downloads/20261216_214249.jpg and 20261216_214252.jpg show the BLADE 27 banner and a running countdown. The displayed USB GPT partition ID matches the Micron BLADEEFI partition. Mode 0 is 2560 × 1440, format 1. ACPI is present. The firmware reports 69 memory descriptors and 65175 MiB conventional memory. The diagnostic returns by design. No XNU entry, external root mount or macOS startup was demonstrated.
The owner completed repair and installed the 8192-byte diagnostic. See private/efi-backups/raw-dxykdapo/BLADEEFI.checked and private/efi-backups/BLADEEFI-2h18agtd/verified.json. The backup immediately before installation contains an empty EFI file after FAT repair. Retain the earlier 6656-byte backup and the confirmed working diagnostic.
Pinned Apple XNU b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. The next hardware question is whether the research collection can be staged in memory on this firmware. Rebuild locally with `bash efi/preflight.sh --collection`. The new preflight is local only and stops before handing control to XNU. Separate approval is required for media changes and a boot window.

## 16 December — returning Intel XNU staging test ready locally
Apple XNU b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. Rebuild via `python3 tools/staging.py`. build/staging/STAGE.EFI embeds the vstart checkpoint payload as data. Test entry 0x1b6000 is reported only. The test checks CPU state, graphics, fixed RAM at 1 MiB, payload readback and EFI map ownership before release and return. No kernel execution. Pending physical validation on the Blade.
Install Blade XNU RAM Test is available on the desktop. It verifies device identity and the photographed diagnostic, backs up EFI, replaces only EFI/BOOT/BOOTX64.EFI on approval and unmounts after verification. Install Blade EFI Diagnostic restores the original survey. No SSD modification or reboot from this session. See build/staging-regression.log and build/staging/loader.dis. 109 passed, zero failed and four physical tests skipped.

## 16 December — RAM test deployment approved, device inaccessible
The Micron is visible in lsblk with the expected BLADEEFI partition UUID, unmounted. The session lacks /dev/disk/by-id and the SSD device nodes, so identify() stopped before mounting or writing. Only the original 8192-byte diagnostic has an installation receipt. The approved RAM test requires the owner desktop launcher. Next local check is `find private/efi-backups -name verified.json -exec cat {} +` for the 24531456-byte staging receipt.

## 16 December — Blade physical XNU staging passed
Apple XNU b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. The owner photo private/physical/staging-20261216.jpg shows PASS, 24518656 payload bytes, entry 0x1b6000, framebuffer 0x4000000000 and stride 2560. CPU paging prerequisites passed. Firmware granted the low memory allocation, the payload matched on readback, the map covered the allocation and release succeeded. The kernel did not execute. The corresponding private/efi-backups/BLADEEFI-1ggw0_8y/verified.json records the staging installer readback and the previous diagnostic is intact in that backup.
The entry build now follows console-first GOP selection and checks the RAM copy before ExitBootServices. Rebuild locally with `python3 tools/staging.py`. The separate ENTRY.EFI is an experimental halt probe. The transition still needs platform quiescence, interrupt handling and identity mapping review before a physical handoff. No entry deployment, physical write or reboot from this session.

## 16 December — entry mapping checks built, physical result pending
Apple XNU b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. Rebuild via `python3 tools/staging.py`. build/mapping-test/CHECK.EFI checks the current EFI code span and scratch stack, verifies the same instrumented XNU image in RAM, then returns. Checksum 5378b55d4d9a03f746cc2e73c2b175f80894da04b5c9c88ba0e1215abde8b7f2. The separate kernel-entry probe checks its own transition address on each attempt. No live mapping result, kernel entry, NMI readiness or device quiescence established.
The pending physical test needs owner approval in Install Blade XNU Mapping Test on the desktop. It checks the original Micron partition identity and prior RAM-test digest, backs up EFI locally, replaces only EFI/BOOT/BOOTX64.EFI and unmounts. Restore via Install Blade XNU RAM Test. No external disk write or reboot performed in this session.
Local verification in build/mapping-recheck.log passed 111 tests, zero failed, four physical checks skipped.

## 17 December — physical mapping test passed, temporary interrupt gates built
Apple XNU b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. The photograph private/physical/mapping-20261216.jpg and private/efi-backups/BLADEEFI-52shil6q/verified.json confirm the returning mapping build. EFI code at 0x10001000 and the scratch stack ending at 0x1864000 passed on this boot. The 24518656-byte XNU payload was verified. No kernel execution occurred.
The isolated ENTRY.EFI now installs stop handlers during the mode switch. Its preferred transition address is 0x10002170, a different page from the photographed test. The entry loader checks the actual 168-byte span and both scratch pages at runtime before leaving firmware. This local build remains undeployed. Next local rebuild is `python3 tools/staging.py`. Remaining blockers include platform quiescence, storage isolation, owner approval and a maintenance window for a test that halts. No disk deployment or reboot performed here.
Final regression in build/gates-final.log passed 113 tests with zero failures and four physical skips.

## 17 December — PCI status check ready for owner installation
Apple XNU b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. Rebuild via `python3 tools/staging.py`. build/pci-test/PCI.EFI SHA-256 c488096a21752f7637526546b9a2455793c63bb2a55abfc9e71b685b37464bd1. The current blocker is unknown firmware device state and unverified internal isolation. The entry builds conservatively refuse visible storage, enabled bus mastering and incomplete enumeration. Install Blade PCI Check on the desktop backs up the mapping diagnostic and replaces only the Micron BLADEEFI fallback after confirmation. Restore with Install Blade XNU Mapping Test. The session still lacks the external block node. No deployment or reboot performed. Capture the entire PCI snapshot, including any BLOCKED or INCOMPLETE result. See build/pci-host.log and build/pci-regression.log. 114 passed, zero failed and four skipped.

## 17 December — Blade PCI result and emulated XNU entry
The owner photo in private/physical/pci-20261217.jpg matches the PCI test receipt in private/efi-backups/BLADEEFI-ydoa2sr5. UEFI reported 28 PCI functions, zero unreadable or duplicate entries, one storage controller and 14 bus-master-enabled functions. The Arch NVMe was visible and bus mastering was enabled. The mapping and XNU RAM checks passed. The firmware diagnostic displayed BLOCKED, which leaves physical XNU entry pending. Storage isolation and quiescence must be established before physical handoff.

The production transition bytes and source-built XNU payload reached vstart in a diskless QEMU TCG rehearsal. XNU selected its own bootstrap page table and wrote the expected 2560-stride banner at the Blade framebuffer address. An NMI injected after the checkpoint reached the temporary stop handler. The laboratory shim supplies CPU state and boot arguments. ExitBootServices and native device behavior remain unverified. Apple XNU b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. Reproduce locally with `python3 tools/tcg_handoff.py`. Evidence is in build/tcg-handoff-0gacxu74/verified.json, registers.txt and nmi-registers.txt, with 115 tests passed, zero failed and four hardware checks skipped in build/pci-evidence-regression.log.

## 17 December — OVMF firmware exit and legacy entry verified
The production firmware-exit routine now shares its map ownership checks and retry logic with the OVMF fixture. Real firmware rejected a stale key, accepted a fresh map, and transferred to the fixture's 32-bit entry through the production transition. The entry verified the map fields and the expected CPU mode. An injected NMI reached the temporary stop handler in that mode. Evidence in build/ovmf-exit-bvmiqoaw/verified.json and build/ovmf-exit-final.log. Reproduce with `python3 tools/ovmf_exit.py`.
The separate XNU emulation rerun reached vstart and verified the banner and NMI handler in 64-bit mode. See build/tcg-handoff-62y6wqn1/verified.json. Pinned Apple XNU b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. Physical handoff still requires isolating the Arch NVMe and verifying device quiescence on the Blade. The current EFI diagnostics verified against their existing hashes. The PC entry build remains local. 115 regression cases passed, zero failed and four hardware cases were skipped.

## 17 December — 26B131 APFS mount checkpoint built
Pinned Apple XNU b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. The private build/root-mount-rs1mtxhw collection has an APFS-only root path with no BSD disk fallback. The kernel requires the bound APFS System volume and GPT partition UUIDs plus the external USB bridge in the volume ancestry. After a read-only root mount it will read the exact 604-byte SystemVersion.plist from that same filesystem and stop before userspace.
The returning EFI and 40-driver collection were verified in a separate 64 MiB FAT image. An OVMF boot from a read-only USB overlay matched the APFS sibling and SHA-256, then refused fixed memory placement. A second overlay with altered APFS metadata was rejected. Evidence in build/root-mount-rs1mtxhw/verified.json, build/mount-ovmf-La2k8iAp/serial.log.txt and build/mount-ovmf-negative-CUMZl2Ed/serial.log. Rebuild with `python3 tools/root_mount.py build/system-26B131-group-enmkzpgz/disk.img`.
The mounted root checkpoint remains unexecuted. The physical Micron still has only its diagnostic ESP, with different partition geometry from the private system image. Physical handoff still requires internal NVMe isolation and controller quiescence. The research kernel uses the older Intel 25.5.0 driver inputs. A native 26B131 userspace remains unverified. No physical deployment performed. 115 tests passed, zero failed and four hardware checks skipped.

## 17 December — first guarded EFI for the bound APFS kernel collection
Apple XNU b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. Rebuild with `python3 tools/root_mount.py build/system-26B131-group-enmkzpgz/disk.img`. build/root-mount-gi2pi9kf/APFS-ENTRY.EFI keeps the authenticated payload only after validating the sibling APFS partition and constructing boot arguments. It closes the boot files and validates PCI state before the confirmed firmware exit. The original fallback path in esp.img retains its returning diagnostic behavior.
The read-only mount kernel takes an ACPI-only EFI table in loader-owned memory. The table preserves the real RSDP pointer and offers no runtime service pointers. The XNU variant validates the table and does not map or use EFI runtime services in efi_init. The OVMF fixture verified this table through a stale map-key retry and 32-bit entry. Evidence in build/ovmf-exit-fjk43nyg/verified.json.
The separate entry EFI checked the collection digest on a read-only emulated USB image and returned when OVMF refused the full low-memory reservation. See build/collection-entry-ovmf-cCeJfvPv/serial.log. Native XNU entry from this EFI and the APFS mount remain untested. The Blade's larger fixed allocation, quiescent PCI configuration and isolated internal storage are still physical prerequisites. No physical deployment performed. 115 tests passed, zero failed and four hardware checks skipped.

## 17 December — boot USB controller handoff verified in OVMF
Apple XNU b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. The guarded collection entry resolves the boot USB controller from the loaded image path. After closure and confirmation it detaches the xHCI firmware driver, verifies its protocol is gone, clears bus mastering if needed and checks PCI again. On a pre-exit abort it reconnects the same controller. The entry EFI still refuses any visible storage controller, any enabled bus master other than the boot xHCI, and incomplete enumeration.
OVMF tests proved reconnect and a read of the original FAT partition, plus bus mastering remaining clear through firmware exit and the 32-bit checkpoint. Results are in build/ovmf-usb-8lkqryf3/verified.json, build/ovmf-exit-kcjduffd/verified.json and build/usb-handoff-final.log. Reproduce with `python3 tools/ovmf_usb.py` and `python3 tools/ovmf_exit.py`. The paired APFS entry build is build/root-mount-5vq5t5su/APFS-ENTRY.EFI. The Blade's observed Arch NVMe and other enabled controllers still block the physical path. No disk write, deployment or physical reboot.

## 17 December — real OVMF exit into XNU through initial page-table setup
Apple XNU b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86. The private QEMU fixture boots from a verified FAT image, detaches the emulated boot xHCI, exits firmware and switches to its own identity map. It places the linked early XNU payload only into uniquely described conventional or Boot Services pages after exit. It preserved 246 reserved pages in the XNU address range. The production transition then entered XNU pstart.
The vstart, IDT, platform expert and initial page-table checkpoints each produced an exact framebuffer match. Their receipts are in build/ovmf-xnu-x5vtyt7w, build/ovmf-xnu-f179q4cs, build/ovmf-xnu-n5x_dm9g and build/ovmf-xnu-qcw8wx78. The maps variant entered XNU and reached the panic spin loop before its expected marker. See build/ovmf-xnu-l5x31uw1/registers.txt and build/ovmf-xnu-maps-stop.dis. Reproduce with `python3 tools/ovmf_xnu.py --checkpoint maps`. The fixture uses a synthetic 64 GiB memory-size property for that variant. The panic cause remains open.
`bash test.sh` passed 115 tests with zero failures and four hardware skips. The physical APFS handoff and desktop remain pending. The owner handover is in ~/Downloads/Blade-Native-XNU-Handover.md.

## 17 December — maps checkpoint passes in OVMF
The previous maps stop was XNU's `panic("Unsupported CPU")` in osfmk/i386/cpuid.c:964. R15 held that format string. TCG's `-cpu max` model is absent from cpuid_set_cpufamily. The fixture now presents `vendor=GenuineIntel,family=6,model=126` (stock Ice Lake path) through a new `cpu` argument of `ovmf_args`. Other callers keep `max`. The emulator cannot supply the Blade's leaf 0x15 ratio, so patch 0003's Tiger Lake-H branch is still covered only on hardware.
`python3 tools/ovmf_xnu.py --checkpoint maps` then passed with an exact framebuffer match, CR3 0x1ae000 and 246 preserved pages. Evidence in build/ovmf-xnu-irw7_zo7/verified.json. `bash test.sh`: 119 tests, zero failures, four hardware skips. No physical action.

## 17 December — switch and CPU checkpoints pass in OVMF; clock is hardware-only
The switch probe refuses a framebuffer inside XNU's 68 GiB direct map. For `switch` and `cpu`, QEMU now adds a 1 MiB memfd ivshmem device at 00:03.0 and gives OVMF a 128 GiB 64-bit aperture (`opt/ovmf/X-PciMmio64Mb`). The fixture reads BAR 2 by port I/O (observed at 0x2000000000), enables memory decode and passes it as v_baseAddr. Expected CR3 is free_start+505 pages, 0x1a9f000.
`python3 tools/ovmf_xnu.py --checkpoint switch`: XNU activated IdlePML4 and drew its CR3 OK banner through the high window. Evidence in build/ovmf-xnu-tpc_zx_z/verified.json. `--checkpoint cpu`: CPU 0 descriptors, GS bases and syscall MSRs were verified and its banner matched. Evidence in build/ovmf-xnu-1ajfyuik/verified.json.
The clock probe cannot run under TCG. An interrupt trace showed the first fault is `assert(N != 0)` in tsc_init (tsc.c:205, record _tsc_init.__desc), because TCG returns an empty CPUID leaf 0x15. The not-yet-initialized trap path then recursed through pmap asserts. The probe admits only the Blade's 120/2 × 38.4 MHz profile, so it stays a hardware check and is not listed in ovmf_xnu.py. `bash test.sh`: 119 tests, zero failures, four hardware skips. No physical action.

## 17 December — collection memory test ready for the Blade, not installed
build/reserve-test/RESERVE.EFI (10240 bytes, SHA-256 f9a4d36b9f11334391ee0f0bed59b5864a063ea7ccd2df4b2e4fa133c4d0f72a) is a returning test for handover step 2. Source entry/reserve.c, build `python3 tools/reserve_test.py [--ovmf 512M 2G] [--test-end 0x800000]`. It lists firmware map entries in 0x100000-0x4756000 (BLADE_SURVEY_END from build/root-mount-5vq5t5su/range.h), claims that range as fixed EfiLoaderData like efi/collection.h, writes and verifies a pattern, checks the map shows it wholly LoaderData, zeroes and releases it, then shows the 30-second screen. No ExitBootServices, halt, MSR or CR writes (audited in the build).
OVMF at 512M and 2G: FAIL - firmware refused the fixed range, with ACPI NVS at 0x800000, RTData at 0x812000 and BSData 0x900000-0x1780000 listed. Evidence in build/reserve-ovmf-tb6q9vpu/report.txt and build/reserve-ovmf-au6_q9hy/report.txt. The PASS path ran with `--test-end 0x800000`: claimed, verified and released. Evidence in build/reserve-ovmf-1g7pnom4/report.txt.
Desktop launcher **Install Blade Memory Test** (`install_survey.py --reserve`) replaces only EFI/BOOT/BOOTX64.EFI after backup, and only over the PCI Check. **Install Blade PCI Check** restores it. tests/test_reserve.py covers the build hash and that chain. `bash test.sh`: 121 tests, zero failures, four hardware skips. Not installed. No disk write or reboot.
Next: the owner runs Install Blade Memory Test, boots the Micron with F12 at a planned time and photographs the whole screen.

## 17 December — Blade physical PASS for the full collection range
Owner photo private/physical/reserve-20261217.jpg (SHA-256 e1820c245a81c74ffa9a4c477daa6ecc5195bfefa0b08de760ddd5ecce4cad0a, 09:53 local). RESERVE.EFI f9a4d36b… ran from the Micron by F12. Installer receipt private/efi-backups/BLADEEFI-2znzu32u/verified.json, installed 09:51:41 UTC over the PCI check c488096a…, which is backed up.
The screen shows range 0x100000-0x4756000 (18006 pages) and EFI code at 0x10001000. The firmware map before the claim had one entry, 0x100000-0x10000000 Free, with zero non-free entries. Result: PASS - full collection range claimed, pattern verified and released. The test returned to firmware.
Handover step 2 is done. The Blade firmware leaves 1-256 MiB free at this point in boot. Remaining physical blockers are internal NVMe isolation and quiescence of the other bus-mastering controllers (handover step 3). The Micron now holds RESERVE.EFI. Restore the PCI check with Install Blade PCI Check. No kernel execution.

## 17 December — isolation facts for handover step 3 (analysis only)
Linux topology: the Arch NVMe 02:00.0 (1987:5012) is alone behind root port 00:01.1. The RTX sits behind 00:01.0, the TB4 PCIe ports are 00:07.0 and 00:07.2, the card reader behind 00:1b.2 and Wi-Fi behind 00:1b.3. The PCI photo listed 12 of 14 bus-master functions: 00:00.0 host bridge, six root ports (01.0, 01.1, 07.0, 07.2, 1b.0, 1b.2), 02:00.0 NVMe, 00:02.0 iGPU, 00:0d.0 boot xHCI, 00:14.0 PCH xHCI and 00:15.0 I2C. Two functions were not shown.
`strings` over build/root-mount-5vq5t5su/esp.img finds no IONVMeFamily or AHCI bundle in the 40-driver collection. The only storage paths are USB mass storage and APFS. The kernel's ACPI-only EFI table exposes no runtime services, so it cannot write NVRAM. XNU in this collection therefore has no driver able to issue commands to the Arch NVMe.
Proposed (not implemented): before exit, disconnect the firmware NVMe driver and clear bus mastering on 02:00.0 and its root port 00:01.1. Do the same for the PCH xHCI and I2C. Allow BM only on bridges and the iGPU display engine. Refuse anything unlisted. First prove it with a returning rehearsal that applies the changes, reads them back and restores them. Awaiting the owner's decision.

## 17 December — isolation rehearsal ready for the Blade, not installed
The owner chose software isolation. entry/isolate.h holds the shared policy. It checks each target by address, ID and class: Arch NVMe 02:00.0 (1987:5012), its root port 00:01.1 (8086:9a05), PCH xHCI 00:14.0 (8086:43ed) and I2C 00:15.0 (8086:43e8). Each target has its firmware driver detached (only if one was bound) and bus mastering cleared through PciIo, falling back to a checked config write. The boot xHCI uses usb_handoff.h. Bus masters left enabled may only be the host bridge, other PCIe bridges, the LPC/eSPI bridge 0:1F.0 and the iGPU 0:2.0. iso_restore() undoes all changes in reverse order.
build/isolate-test/ISOLATE.EFI (SHA-256 123b8eb17f714a7ca2fdbb2b7bf7e327da6d43142a18eda48219f49f23ec6af0) lists bus masters, applies the isolation, lists them again marking unlisted ones with !, restores, and compares every command register with the first snapshot. It never exits firmware. Build with `python3 tools/isolate_test.py [--ovmf]`.
OVMF (-DISOLATE_QEMU table, NVMe behind a root port with bootindex so its driver starts): NVMe driver detached and back, zero functions not restored, zero command registers changed, PASS. The NVMe image stayed all zeros. Evidence in build/isolate-ovmf-n5vytvka/report.txt. The first OVMF run caught a defect: restore reconnected drivers firmware had never started. That is fixed by recording BY_DRIVER openers.
Launcher **Install Blade Isolation Test** (`install_survey.py --isolate`) installs only over the memory test. **Install Blade Memory Test** restores it. tests/test_isolate.py covers build, OVMF and chain. `bash test.sh`: 124 tests, zero failures, four hardware skips. No disk write or reboot.

## 17 December — Blade physical PASS for device isolation
Owner photo private/physical/isolate-20261217.jpg (SHA-256 25c653a7932415e69585ac4f426d46eab9fa41b198f50bbef514ed0bdb900e80, about 10:10 local). It was recovered from the desktop Trash. The transcription below matches it. ISOLATE.EFI 123b8eb1… ran from the Micron via F12. Installer receipt private/efi-backups/BLADEEFI-9a8a9pq1/verified.json, installed over RESERVE.EFI.
- **Before:** 28 PCI functions, complete, with 14 bus masters: 0:0.0, 0:1.0, 0:1.1, 2:0.0 NVMe, 0:2.0 iGPU, 0:7.0, 0:7.2, 0:D.0, 0:14.0, 0:15.0, 0:1B.0, 0:1B.2, 0:1B.3 and 0:1F.0. The two the earlier PCI photo did not show are 0:1B.3 (Wi-Fi root port) and 0:1F.0 (eSPI).
- **Isolation:** the NVMe, root port 0:1.1 and PCH xHCI were cleared through PciIo. The I2C 0:15.0 needed the checked config-write fallback ("(config write)"). Boot xHCI detached with BM off, and the NVMe firmware driver detached.
- **Isolated:** 9 bus masters remain (0:0.0, 0:1.0, 0:2.0, 0:7.0, 0:7.2, 0:1B.0, 0:1B.2, 0:1B.3, 0:1F.0). Zero are outside the allowlist.
- **Restore:** boot USB back, NVMe driver back, zero functions not restored, zero command registers changed. PASS - isolation applied, verified and fully restored.

Handover step 3 is proven as a rehearsal. Next is local work: use iso_apply() plus the allowlist check in efi/collection_entry.h in place of pci_only_boot_usb_master(), with iso_restore() on cancel, and retest in OVMF. A physical kernel entry needs owner approval for an APFS system partition on the Micron.

## 17 December — collection entry uses the proven isolation
efi/collection_entry.h no longer refuses every bus master. It uses entry/isolate.h, the same code that passed on the Blade:
- **Before confirmation:** iso_preflight_ok() refuses an incomplete inventory, any bus master that is neither allowlisted nor an isolation target, any storage controller that is not a target, and a missing or wrong boot xHCI at 0:D.0. Nothing is changed before the owner confirms.
- **After confirmation:** a recheck, the early gates, iso_apply(), boot_usb_stop(), then a fresh inventory that must pass iso_handoff_ready() before leave_firmware().
- **Any cancel:** boot_usb_resume() and iso_restore() run, and a restore failure tells the owner to power off fully.

build/apfs-entry-isolated/APFS-ENTRY.EFI (SHA-256 d3ad156c3ca597b128724152722fa0fd8280f1eb793268368a7c94a19bd32f4e) is compiled against build/root-mount-5vq5t5su's binding, range and transition stub. It contains the stub exactly once. Build with `python3 -c 'import sys;sys.path.insert(0,"tools");import isolate_test;print(isolate_test.build_entry())'`. It is not packaged and not installed.
tests/isolate_policy.c runs both decisions against the 28-function Blade inventory from the photo and lspci. The photographed before-state passes preflight but not handoff, and the isolated 9-master state passes handoff. It refuses the NVMe port or boot xHCI left on, RTX or Wi-Fi DMA, uncovered storage, an incomplete inventory and a wrong boot function. ISOLATE.EFI stays byte-identical (123b8eb1…).
The 16 December F12 photos and today's isolation photo were recovered from the desktop Trash into private/physical, with hashes matching. test_uefi now prefers those copies. `bash test.sh`: 126 tests, zero failures, four hardware skips. The entry path through ExitBootServices with isolation is not yet run anywhere: OVMF refuses the fixed range, and the Blade needs an APFS system partition on the Micron (owner approval).

## 17 December — Micron system partition rehearsed, installer ready, nothing written
The owner approved the additive layout in docs/micron-plan.md. Partition 2 is APFS at sector 2,099,200 with 209,301,504 sectors and PARTUUID 150DABFE…. BLADEEFI is kept.
- **Binding:** tools/micron_stage.py rebinds the EFI to the Micron geometry: ROOT_START 2,099,200, ESP_SECTORS 2,097,152 (new macro in efi/system_probe.h, default unchanged) and ESP PARTUUID 3dcbf6d9…. The kernel UUID binding and APFS block checks are unchanged. build/micron-stage: BOOTX64.EFI (returning) f6e66d63…, APFS-ENTRY.EFI f9a0cc75…, collection bfb6ec32….
- **Rehearsal:** `python3 tools/micron_stage.py --rehearse` builds a sparse 512,110,190,592-byte file with that GPT, a 1 GiB FAT32 ESP and a byte copy of the image's APFS container. The copy's SHA-256 is d68534f6…, equal to the recorded system_sha256. OVMF booted it read-only from USB. The loaded image path showed the ESP at 0x800 with 0x200000 sectors. The result was "SHA-256 matched, fixed range unavailable": sibling and collection accepted, and OVMF refused the range the Blade grants. Evidence in build/micron-ovmf-45f4hi0m/report.txt.
- **Negative:** with the container superblock overwritten in a qcow2 overlay, the result was "USB APFS sibling rejected" (negative-report.txt). Damage to an unchecked block 8 was still accepted, as designed: only metadata blocks are checked. Rehearsal images were deleted after the run.
- **FAT fix:** tools/image.py's FAT32 FSInfo free count now uses the boot sector's sector count. A 1 GiB ESP failed fsck before. Earlier images are byte-identical and tests pass.
- **Installer:** tools/micron_install.py (launcher **Install Blade macOS System Partition**) runs as the desktop user via UDisks. It identifies the drive by hashed by-id, model, size and USB, and accepts only today's layout or the planned partition 2. It checks the source hash before writing, creates partition 2 and sets its UUID, then verifies start, size, type and UUID. It writes through the partition node opened O_EXCL, with fsync and FADV_DONTNEED, and reads back with O_DIRECT. Last, it adds EFI/BLADE27/FLAT.BIN and the bound returning BOOTX64.EFI over the isolation test, backed up as before, and saves a receipt. The installer's --check option only checks.
- **Launchers:** install_survey.identify() now accepts a second partition only if it is the planned APFS partition, so the restore launchers keep working.

tests/test_micron.py covers the binding diff, reproducible hash, copy and O_DIRECT readback (including detection of a 1-byte change) and the chain. `bash test.sh`: 130 tests, zero failures, four hardware skips. No disk write. The read-only state() check on the real drive found sda1 BLADEEFI and no partition 2.

## 17 December 11:46 — Micron partition 2 written and verified
The launcher (version 6b1df38, started 11:23) created partition 2 as planned and wrote all 99.8 GiB by 11:42. Its second UDisks OpenDevice call, for the read-back, timed out, so no receipt was saved and no BLADEEFI files were added. A separate read-back on a new read-only O_DIRECT UDisks handle gave SHA-256 d68534f6…, equal to the source and the rehearsal (MATCH, 193 s). Commit 2d85b30 makes the installer use one handle and verify an existing partition before copying. Remaining: rerun the launcher ("Verify and finish") to add EFI/BLADE27/FLAT.BIN and the bound BOOTX64.EFI and write the receipt.

## 19 December — Micron installed; partition check returned too fast to read
- **Install complete (17 December 11:52):** the rerun verified partition 2 (d68534f6…), added EFI/BLADE27/FLAT.BIN (bfb6ec32…) and BOOTX64.EFI (f6e66d63…). Receipt private/efi-backups/MICRON-uw8jso05. A read-only mount on 19 December confirmed both hashes.
- **Owner's F12 result:** the screen closes and the F12 menu comes back. Cause: BOOTX64.EFI was built without BLADE_VISIBLE, so it returns with no pause. Its physical result is unknown, neither PASS nor FAIL.
- **Fix:** build/micron-stage/CHECK.EFI (41e3828a…) is the same check with the 30-second screen. OVMF with a VGA display on a Micron-layout copy showed "SHA-256 matched, fixed range unavailable" for 30.0 s (build/micron-check-ovmf-zk27_5rx: report.txt, screen.png). Launcher **Install Blade Partition Check (30 seconds)**, not run yet.
- **Tests:** 132 run, 4 hardware skips, 1 error in test_entry_launcher_checks_collection_and_restores. That test covers the uncommitted APFS entry launcher (not part of this fix); its mock list is one guard call short, and it passes with six root entries instead of five. Left for its author. The entry launcher accepts only f6e66d63… or the entry EFI, so it must also learn 41e3828a… before it is used.
- Not committed: these edits share files with the uncommitted entry-launcher work.

## 19 December — Blade physical PASS for the Micron partition check
Photo private/physical/check-20261219.jpg (985bb37e…), receipt private/efi-backups/BLADEEFI-20hkuii_ (CHECK.EFI 41e3828a…). Firmware loaded it from USB at Pci(0xD,0x0)/USB(0x3,0x0), partition 3DCBF6D9…. GOP 2560x1440 format 1, range 0x100000-0x4756000 free, 16 LAPICs, result "Boot args and ACPI snapshot built, no transfer". APFS sibling, collection digest, fixed placement, boot args and ACPI snapshot are therefore accepted on the real drive. No kernel ran.

## 19 December — first kernel entry ready, not installed or run
- **Panic would have restarted the laptop.** The probe ends in panic() on success and on failure. With only "-v", XNU's debugger_collect_diagnostics restarts after a panic, so the result would vanish. efi/handoff.h now has BLADE_STOP_ON_PANIC (entry build only): "-v debug=0x20000" (stay on screen, no local core dump) plus csrActiveConfig=CSR_ALLOW_KERNEL_DEBUGGER, because XNU ignores debug= without it. tests/stop_on_panic.c covers both variants. From source reading; not yet observed on hardware.
- **Entry EFI:** build/micron-stage/APFS-ENTRY.EFI 45d61cb0…, staged in private/confirmed-surveys. It replaces 3771be94…, which was never installed. CHECK.EFI and BOOTX64.EFI are byte-identical to before.
- **Launcher:** **Install Blade APFS Entry Test** switches between CHECK.EFI and the entry EFI.
- **Rehearsal:** OVMF (build/micron-entry-ovmf-dfszmpg4) loads it, matches the digest and returns because OVMF refuses the fixed range. The HALT prompt, isolation, firmware exit and kernel start from this EFI are untested until the Blade runs it.
- **Expected success text:** "Blade Native 27: verified read-only APFS root, macOS 26B131".
- `bash test.sh`: 133 tests, zero failures, four hardware skips. Still uncommitted, together with the earlier entry-launcher work.

## 19 December — first physical kernel entry: blank after HALT. Causes found, fixed kernel mounts the root in the VM
**Blade result:** HALT accepted, "Preparing hardware and XNU handoff.", then no kernel text (private/physical/entry-20261219.jpg). No physical kernel checkpoint yet.

**VM:** tools/vm_collection.py boots the real collection under KVM with the host CPU, a 2560x1440 framebuffer and the system image as a read-only USB disk. Faults found in order, all in our build or loader:
1. Compiler-generated SSE ran before init_fpu (silent double fault: the blank screen). tools/kernel_flags.py rebuilds 1093 objects with -mno-sse and Apple's missing -ftrivial-auto-var-init=zero.
2. The loader asked for GRAPHICS_MODE, which hides all console text. Now FB_TEXT_MODE.
3. Static constructors ran in the wrong order. link_order() follows Apple's component and conf/files order.
4. The ACPI root pointer was not published. Now in /efi/configuration-table.
5. CPU registration raced machine_lockdown with more than one CPU. lockdown_object() waits for it.
6. No IODTNVRAM object existed. AppleSystemPolicy waited for it forever on the IOResources matching thread, so IOBSD was never delivered, disks never got a partition scheme and the volume timed out. nvram_object() publishes an empty store in RAM. No controller is registered and AppleEFIRuntime is not in the collection, so firmware variables cannot be written. This also removed a 30 s pause.
7. AppleImage4 asks that object for a null name. null_name_object() returns "no property".

**Evidence:**
- Laptop kernel build/root-mount-im1wpydm (collection e9bc1d2d…, 39915520 bytes, range end 0x4755000): finds "Macintosh HD" and stops at "unverified external ancestry", because QEMU's disk is not the Micron bridge (build/vm-collection-jjd7pnje).
- build/vm-only-root-mount-a2cs6o0n differs only in `--vm-disk`, which accepts QEMU's USB ID: **"verified read-only APFS root, macOS 26B131"** with 8 CPUs (build/vm-collection-kw0v9su8) and in 4 of 4 boots with 8 cores/16 threads, at about 2.5 s. micron_stage.py refuses VM-only builds.
- The VM does not cover: NVMe/USB isolation followed by a real kernel start, the Blade's ACPI tables and xHCI, or the Micron bridge.

**Staged, not installed:** entry EFI db64ce40…, check EFI ed9ecdc5…, FLAT.BIN e9bc1d2d… in private/confirmed-surveys. Launcher **Install Blade APFS Entry Test** now replaces BOOTX64.EFI and FLAT.BIN after a full EFI backup; a second run switches to the partition check. The loader rejects a mismatched pair, and an interrupted install can be rerun. The old partition-check launcher only shows a notice.

**Micron rehearsal:** build/micron-ovmf-q4umnol0, returning EFI baee55be… on a Micron-layout file (root copy d68534f6…), see report.txt. OVMF cannot run the kernel from this fixed range.

`bash test.sh`: 135 tests, zero failures, four hardware skips. No physical disk write. First blocker: physical run. Next: the owner runs the launcher, then F12, Micron, HALT. VM command: `python3 tools/vm_collection.py --paired build/vm-only-root-mount-a2cs6o0n --cpus 16 --seconds 130 --system build/system-26B131-group-enmkzpgz/disk.img`.

## 19 December 11:11 — first physical kernel checkpoint: PCI setup. Stop traced to a missing clock; fix staged, not installed
**Blade result:** entry EFI db64ce40… (receipt private/efi-backups/BLADEEFI-vqjrxmfm) started our kernel after HALT. Photo private/physical/entry2-20261219.jpg (ef9dc7b7…). Text shows 16 enabled CPUs, ACPI tables, the security policies and "console relocated to 0x4000000000". Last line: "[ PCI configuration end, bridges 8, devices 21 ]". No panic. The root mount was not reached.

**Cause (strong evidence, not yet confirmed on the Blade):** AppleACPIPlatform's getUTCTimeOfDay waits for an IORTC service with no timeout. AppleRTC provides it only for the ACPI device PNP0B00, which the Blade's firmware reports with status 0 (Linux: `\_SB_.PC00.LPCB.RTC_`); only AWAC (ACPI000E) is present. The same kernel without AppleRTC stops silently in the VM after the same PCI line, with no " found RTC service" (build/vm-collection-du224zux).

**Changes:**
1. rootprobe/blade_clock.inc publishes a read-only IORTC that reads the CMOS clock. It writes only the CMOS index port, never clock data. AppleRTC, which can write CMOS, is out of the collection (40 images instead of 41).
2. Boot argument dart=0, plus CSR_ALLOW_UNRESTRICTED_FS, which XNU requires before it honours it. The Blade has a DMAR table, so the kernel would otherwise turn on the IOMMU. This is a precaution, not the cause of this stop. VM with an emulated Intel IOMMU: status 0xc4000000 (translating) without it, 0x40000000 (off) with it.

**Evidence:** VM-only kernel build/vm-only-root-mount-thd7mz0r: "verified read-only APFS root, macOS 26B131" in 4 of 4 boots with 16 threads and an IOMMU (build/vm-collection-f1r8gr3f, -1pwtdkst, -zzqa_uwk, -uj5f_g_r). Laptop kernel build/root-mount-7vh_4n3a stops at "unverified external ancestry", as expected with QEMU's disk (build/vm-collection-ees3rbi6). Micron rehearsal build/micron-ovmf-jc3kaauv: "SHA-256 matched, fixed range unavailable" (its large image was deleted).

**Staged, not installed:** entry 09a0981b…, check 60edad28…, FLAT.BIN fe700bfa…. Launcher **Install Blade APFS Entry Test** accepts the installed pair db64ce40…/e9bc1d2d… and replaces both files after a full EFI backup.

`bash test.sh`: 137 tests, zero failures, four hardware skips. Source d340632 plus uncommitted changes. No physical disk write. First blocker: physical run. Next: the owner runs the launcher, then F12, Micron, HALT. VM command: `python3 tools/vm_collection.py --paired build/vm-only-root-mount-thd7mz0r --cpus 16 --seconds 60 --iommu --system build/system-26B131-group-enmkzpgz/disk.img`.

## 19 December 11:28 — clock fix confirmed on the Blade; Micron volume never appeared. USB report kernel staged, not installed
**Blade result:** entry EFI 09a0981b… (receipt private/efi-backups/BLADEEFI-xb39t468). Photos private/physical/entry3a-20261219.jpg (524e4904…) and entry3b-20261219.jpg (34d81337…). The kernel passed the old stop, started networking and opened both xHCI controllers (00:0d.0 and 00:14.0, createPorts messages). At 62.8 s our guard ended it: "Blade Native 27: external volume timeout @probe.inc:50". The panic stayed on screen, so debug=0x20000 works on hardware. No root mount.

**First blocker:** unknown stage between USB port and APFS volume on 00:0d.0 port 3 (Micron bridge 152d:f583, 5 Gb/s in this Linux boot, 10 Gb/s in the one before).

**Ruled out or unlikely (VM or source only):** MSI-only xHCI mounts the root (build/vm-collection-52y8sbax). UAS finds the volume, then stops at the ancestry check on QEMU's UAS USB ID (-xur554s2, -m2r9xhxx). The default USB 3 port limit is 900 mA, the bridge asks for 896. Linux logs no pre-enabled IOMMU.

**Change:** rootprobe/usb_report.inc replaces that panic with a report: recent USB/SCSI/APFS kernel messages, the four IOMMU status registers, xHCI and port registers, and the USB device tree. Reads only. It then idles, because a panic report would push it off the screen. vm_collection.py gained --msi and --uas.

**Evidence:** VM-only kernel build/vm-only-root-mount-wu5ovl85 mounts the verified root (build/vm-collection-ys4o5gb1, -qwhy8sgd); with the system disk missing it shows the report (-xumxfqnh/screen.png). Laptop kernel build/root-mount-39one0bn stops at "unverified external ancestry" as expected (-qlrgroa4). Micron rehearsal build/micron-ovmf-2fsr2qve: "SHA-256 matched, fixed range unavailable" (large image deleted).

**Staged, not installed:** entry 8979574a…, check e015ce02…, FLAT.BIN 101448f3…. Launcher **Install Blade APFS Entry Test** accepts the installed pair 09a0981b…/fe700bfa….

`bash test.sh`: 137 tests, zero failures, four hardware skips. Source d340632 plus uncommitted changes. Next: the owner runs the launcher, then F12, Micron, HALT, and photographs the report. VM command: `python3 tools/vm_collection.py --paired build/vm-only-root-mount-wu5ovl85 --cpus 16 --seconds 75 --msi --iommu`.

## 19 December 11:43 — USB report from the Blade: controllers powered off, no ports. Port-list kernel staged, not installed
**Blade result:** entry EFI 8979574a… (receipt private/efi-backups/BLADEEFI-0l4uuy1o). Photo private/physical/entry4-20261219.jpg (0144b4f8…). Both xHCI drivers start, then at 2.7 s close their PCI device and move it to D3 ("handleClose() client TXHC", "setPCIPowerState(OFF) - did move PMCSR to D3"). No port logs "powering on" and no USB device appears. Registers read all ones because the controllers are off. All four IOMMUs: translation off, no faults. No root mount.

**Cause (reproduced in the VM, not yet confirmed on the Blade):** AppleUSBXHCIPCI builds its ports from ACPI when the firmware describes them. If it cannot look a port up, it creates none, closes the controller and powers it down. A test SSDT with unusable port entries (`--ports missing`) gives the same messages and no volume with the previous kernel (build/vm-collection-91yr0e_v). Entries marked USB-A or USB-C work (-aanm61ol, -4q1sv1e6). Why the lookup fails on the Blade is unknown: its tables are readable by root only, and that report hid empty ports. Linux does see usable entries for the Micron's port.

**Changes:**
1. rootprobe/blade_usb.inc adds driver matches with fixed port lists for 8086:9a17 (ports 1, 2, 4; the Micron is on 4, SS03) and 8086:43ed. The driver then skips the ACPI lookup. A QEMU list exists only in VM-only builds.
2. Boot argument usb-no-rtd3=1, a precaution. It did not fix the reproduced case by itself.
3. The USB report now lists empty ports too. vm_collection.py gained --ports (tools/usb_acpi.py).

**Evidence:** VM-only kernel build/vm-only-root-mount-ax1u5x5p: "verified read-only APFS root, macOS 26B131" in 6 of 6 boots: 4 with unusable ACPI ports (build/vm-collection-b15j8jlv, -4xqhlfj_, -7oa4wi81, -kwq_a5jc), one USB-C (-sxbzf_kz), one without a port table (-rzj80cwc). Laptop kernel build/root-mount-7toi3lci stops at "unverified external ancestry" as expected (-7_7wm5mr). Micron rehearsal build/micron-ovmf-71nlx577: "SHA-256 matched, fixed range unavailable" (large image deleted).

**Staged, not installed:** entry 06ae511d…, check 76a36700…, FLAT.BIN 1fa8213c…. Launcher **Install Blade APFS Entry Test** accepts the installed pair 8979574a…/101448f3….

`bash test.sh`: 139 tests, zero failures, four hardware skips. Source d340632 plus uncommitted changes. No physical disk write by this session. First blocker: physical run. Next: the owner runs the launcher, then F12, Micron, HALT. VM command: `python3 tools/vm_collection.py --paired build/vm-only-root-mount-ax1u5x5p --cpus 16 --seconds 75 --msi --iommu --ports missing --system build/system-26B131-group-enmkzpgz/disk.img`.

## 19 December 12:14 — USB and the Micron work on the Blade; boot volume never announced. Direct-wait kernel staged, not installed
**Blade result:** entry EFI 06ae511d… (receipt private/efi-backups/BLADEEFI-mkrclsc3, installed 12:11:49 UTC). Photo private/physical/entry5-20261219.jpg (22251d34…). The fixed port lists work: TXHC port 4 enumerates the Micron bridge 152d:f583 at 10 Gbps over UAS, and the tree reaches its APFS volumes Macintosh HD, Data, Preboot and VM. The Razer keyboard (1532:0276) and Bluetooth (8087:0036) enumerate on XHCI. It still ended in "external volume timeout": no root mount.

**Finding:** the unfiltered live output above the report goes from the APFS messages straight to the report, without "AppleFileSystemDriver: using boot-uuid" or "publishing boot-uuid-media", which the VM prints there. So that driver apparently never started. It matches on IOResources, where one driver that does not return from start() holds up all later ones. Which one is unknown.

**Ruled out in the VM (all mounted the root):** late boot-uuid request (build/vm-collection-gk5ax4j9, -u67pm8fb); USB disks and keyboard arriving before BSD, the Blade's order (-9smzmp04, -bv7_h3xk).

**Changes:** rootprobe/probe.inc waits for the IOMedia with the bound volume UUID instead of boot-uuid-media; the volume, partition and USB ancestry checks are unchanged. It then prints the IOResources clients and volume identities, on success too. The report's message filter now includes AppleFileSystemDriver. vm_collection.py gained --wait, --bsd-wait, --jam and --hid (VM-only kernels).

**Evidence:** VM-only kernel build/vm-only-root-mount-hozpxuhq with matching jammed on purpose just before AppleFileSystemDriver: "verified read-only APFS root, macOS 26B131" in 3 of 3 (build/vm-collection-mg5rddzi, -wmzrooll, -9r4tklqh), and 1 of 1 unjammed (-kf__p4ok). Jamming earlier, before the disk drivers start, still fails (-83kuiiao), but the photo shows those drivers started. Laptop kernel build/root-mount-jaynb80r stops at "unverified external ancestry" as expected (-f8krgky9). Micron rehearsal build/micron-ovmf-1rtmdxl1: "SHA-256 matched, fixed range unavailable" (large image deleted).

**Staged, not installed:** entry de980ad9…, check ad13ba86…, FLAT.BIN dc10f637…. Launcher **Install Blade APFS Entry Test** accepts the installed pair 06ae511d…/1fa8213c….

`bash test.sh`: 139 tests, zero failures, four hardware skips. Source d340632 plus uncommitted changes. No physical disk write by this session. First blocker: physical run. Next: the owner runs the launcher, then F12, Micron, HALT. VM command: `python3 tools/vm_collection.py --paired build/vm-only-root-mount-hozpxuhq --cpus 16 --seconds 85 --msi --iommu --ports missing --hid --bsd-wait 4000 --jam --system build/system-26B131-group-enmkzpgz/disk.img`.

## 19 December 12:35 — PASS on the Blade: source-built XNU mounted the external APFS root read-only (handover step 4)
**Blade result:** "panic … Blade Native 27: verified read-only APFS root, macOS 26B131 @mount_checkpoint.inc:31", 9.7 s after kernel start. This panic is the deliberate stop after the check. Volume Macintosh HD, disk1s1, UUID 368C57E1-2C56-4EE3-8238-AA5CA2E8187D, on the Micron ("external solidstate").

**Evidence:** photo private/physical/entry6-20261219.jpg (5d1b1637…). Receipt private/efi-backups/BLADEEFI-mjcr4srd, entry de980ad9… installed 12:34:21 UTC. The photographed kernel UUID A557D2E8-ED70-3A0F-877E-08762B61C066 equals build/root-mount-jaynb80r/kernel.mount-probe. Boot arguments: -v debug=0x20000 dart=0 usb-no-rtd3=1.

**Open:** "last started kext" is filesystems.apfs at 4.39 s; in the VM it is AppleFileSystemDriver. This supports the finding that AppleFileSystemDriver never starts on the Blade. The IOResources client list scrolled off the top, so the driver holding up the queue is still unnamed. One physical pass so far; not repeated.

**Not shown:** launchd, any userspace process, login or desktop. The Arch boot with the Micron disconnected was not checked in this run.

First blocker for step 5: the stock 26B131 launchd has no verified Intel slice; the experimental Intel launchd, dyld and cache were only checked offline. Next: test that userspace in the VM with the root mounted read-only, and print the IOResources client list just before the panic so it stays on screen. No code changed since the last test run (139 tests, zero failures, four hardware skips). No physical disk write by this session.

## 19 December 2026, launchd and services in the VM
**VM only. Nothing here has run on the Blade and no disk was written.** The guest writes to a temporary QEMU layer (`--scratch`); the image stayed unchanged.

`python3 tools/root_mount.py build/system-26B131-group-enmkzpgz/disk.img --vm-disk --launchd` followed by `python3 tools/vm_collection.py --seconds 480 --idle 45 --msi --cpus 8 --scratch --paired <that folder> --system build/system-26B131-group-enmkzpgz/disk.img --args "amfi_get_out_of_my_way=1 serial=1"`. Evidence: build/vm-only-root-mount-_gcoen2y and build/vm-collection-swssbg5b (serial.log). launchd finishes every boot task ("Early boot complete"), then starts about 200 processes. No panic until the idle timer ended the run. One run of this final kernel.

What was needed, in order:
1. `amfi_get_out_of_my_way=1`: the Intel launchd is ad-hoc signed with restricted entitlements. This switches off Apple's code-signing policy.
2. registerNVRAMController(nullptr) in rootprobe/probe.inc: releases `hw.osenvironment` and publishes the machine UUID.
3. patches/0004-cs-16k-hash-cache.patch: 16 KiB code-signing pages. Each block is checked against its signed hash.
4. setRootMedia in rootprobe/probe.inc: programs could not look up any disk, so fsck failed.
5. `system-id` from SMBIOS (efi/installed.h, efi/tree.h): without a machine UUID the Data volume is not mounted.
6. rootprobe/darwin27: Sandbox profile numbering, storage class call, rename-swap lock release, posix_spawn attributes.
7. DARWIN27_UNITS in tools/root_mount.py: `security.mac.lockdown_mode_state_public`, and kern.hv_vmm_present=1 for watchdogd only.

`bash test.sh`: 139 tests, 1 failure, 4 hardware skips. The failure is test_micron.test_build: the loader source now passes `system-id`, so it no longer reproduces the files staged on the Micron. The next staging must replace those hashes.

First blocker: loginwindow crashes (also coresymbolicationd, suhelperd, searchpartyd, locationd, systemkeychain, corerepaird). xprotectd is refused by AMFI. There is no display driver for WindowServer yet.


## Login screen and automatic login (19 December, VM only)

Source: branch `native`, HEAD d340632 plus uncommitted changes. Nothing of this has run on the Blade.

- **Login screen drawn in software**, no Metal: `private/vm/2026-12-19-login-screen.png`, boot-arg `blade-setup-done=1`.
- The blue screen was a correct black frame written one byte too far. Bit 0 of the console address means "physical";
  IOFramebuffer sets it and IOBootFramebuffer uses the address as it is. `PE_current_console` now clears the flag bits
  (`DARWIN27_UNITS`, `core/pe_init.o`).
- `blade-account=1` writes a throwaway account (`tools/vm_account.py`), `blade-account=2` also logs it in. loginwindow
  reported "Desktop showing" and the Dock and the Finder checked in (`build/vm-collection-ijwr55dq/guest.log`).
  No picture of the desktop yet.
- Language Chooser still ends at "Fail to create texture!" with `blade-skip-hello=1`.
- Not tested: typing at the login screen (`vm_collection.py --type MARK KEYS`).
- The kernel without `--launchd` still stops at the read-only mount check (`build/vm-collection-72p5zrxn`).
- Tests, before the account and `--type` changes: 139 ran, 134 passed, 4 skipped, 1 failed (`test_micron.test_build`:
  the loader source is newer than the files staged on the Micron). Not rerun since.

**First blocker: the laptop itself.** Both runs that reached the desktop session ended in a fatal machine check of the
host (`/var/crash/20261219-174421.txt`, `20261219-175820.txt`): uncorrected cache error, bank 14 and 12, status
be00000000021152, processor context corrupt. `20261213-141053`, `20261214-013735` and `20261214-090350` are the same kind
(banks 11, 12, 14), from before this VM. Linux logged no fault of its own. Cause not proven; weak processor, voltage
or a guest trigger are all open. No VM run without the owner's agreement.

Turbo-off run, 20 December 00:09-00:15 (4 CPUs, `build/vm-collection-wh3h19z8`, `private/vm/turbo-off-run.log`): at most
2304 MHz and 56 C, no machine check. **Inconclusive**: the guest panicked about 20 s after "Desktop showing" (16:14:53
guest time), while the host's 17:44 crash came 44 s after it. The guest panic is XNU's 125 ms limit on device reads
(129 ms at 0x2001001040, an emulated device). Next: the same run with
`phyreadmaxus=2000000 phywritemaxus=2000000`, which earlier debugger runs already used.

Second turbo-off run, 20 December 00:16-00:24 (`build/vm-collection-e5ktazkj`, `private/vm/turbo-off-run2.log`), with
those limits: no guest panic, no machine check, at most 2310 MHz and 60 C. "Desktop showing" at 00:23:50, the Finder at
00:24:09; the run's own timer (`blade-threads=440`) ended it at 00:24:32, 42 s after the desktop, so it still does not
pass the 44 s of the 17:44 crash. With turbo off and 4 CPUs the boot takes about 7 minutes. Last picture: black with the
pointer, boot logo gone, Finder still starting. Next: the same run with `blade-threads=700` and `SECS=800`.

## Laptop desktop kernel built and staged locally (20 December). Not installed, never booted

The owner asked to start booting macOS on the laptop. Source: HEAD d340632 plus uncommitted changes.

- `python3 tools/root_mount.py build/system-26B131-group-5moi1w0g/disk.img --laptop --launchd --desktop` gives
  `build/root-mount-lr388upw`: bound to the Micron's partition 150DABFE, no test account, no debug-port output, no NVMe
  driver. VM twin from the same source: `build/vm-only-root-mount-4b7pj_01`. **Neither has been booted.**
- `blade_stuck_drivers()` (threads.c) prints the kernel frames of driver-matching threads that wait inside a driver, and
  pauses 45 s for a photo. This is to name the driver that holds up IOResources on the Blade.
- The loader compared fixed APFS blocks, which would refuse the Micron after macOS's first write. For this kernel it
  checks one intact container superblock, its UUID and size (`BLADE_WRITABLE_ROOT`, `tests/writable_probe.c`).
- Boot arguments added: `amfi_get_out_of_my_way=1 blade-setup-done=1 phyreadmaxus=2000000 phywritemaxus=2000000`.
- The loader needs low memory up to 0x5219000; the Blade was tested to 0x4756000. It checks, and returns if it is not free.
- `tools/micron_install.py` now updates partition 2 from the stage 2 image (differing blocks only, full readback), then
  installs loader a6516a3e and bundle 784af208. The Micron still holds the stage 1 image and the mount-only kernel.
- `bash test.sh`: 141 ran, 137 passed, 4 skipped, 0 failed. Read-only layout check of the real Micron passed.
- The state before these edits is in `private/before-desktop/`.

**VM check, 20 December 00:33-00:40** (`build/vm-collection-2rl2nuar`, turbo off, 4 CPUs): the VM twin with the laptop's
boot arguments reached the **login screen** (`private/vm/2026-12-20-laptop-settings-login.png`), no guest panic, no host
machine check, at most 2306 MHz and 55 C. The stuck-driver report was not exercised with a really stuck driver.

Next: the owner runs "Install Blade macOS Desktop Test" from the desktop (windows rehearsed on dummy files), then F12,
Micron, HALT.

## 20 December 00:59: desktop kernel RAN on the Blade, stopped at "external volume timeout". Cause found, fix staged

- Install 00:46-00:57: 7,373,586,432 bytes changed on partition 2, full readback 99cb6664... equal to the image; loader
  a6516a3e. The bigger low-memory range (to 0x5219000) was accepted.
- Photo `private/physical/entry7-20261220.jpg`: USB, keyboard and the Micron enumerate; IOMedia "Micron_2" stays at state
  a, busy 1, with no partitions; IOResources state a, busy 1; AppleBusPowerController state 0. The root was never
  mounted, so macOS wrote nothing. The UAS stream errors were also there on 19 December, when the volumes appeared.
- **Cause (from the drivers' code):** on finding an embedded controller (PNP0C09; the Blade's EC0 is present, the VM has
  none) AppleBusPowerController waits without limit for AppleSMC, IOUSBHostFamily for AppleBusPowerController, and
  AppleUSBHostResourcesTypeC for AppleSMC. These start on IOResources and hold up what follows, disks included.
  Probably also why AppleFileSystemDriver never started on 19 December. Not proven until the next boot.
- **Fix:** `hide_ec()` in tools/collection_probe.py renames the string in those two drivers only. Disabling
  AppleBusPowerController alone would have moved the wait to IOUSBHostFamily. `tools/driver_waits.py` lists all waits.
- The timeout report now also prints the stuck drivers' frames.
- Laptop kernel `build/root-mount-v3_3hkoj`, entry 88fbf2b0. `bash test.sh`: 142 ran, 138 passed, 4 skipped, 0 failed.
  **Not booted anywhere, including the VM.**

Next: owner runs "Install Blade Kernel Update" (loader and kernel only), then F12, Micron, HALT.

### WindowServer draws, Language Chooser runs (19 December, VM only)
Not run on the Blade. Kernels built with `--launchd` are VM-only and must never be staged.
- Image: build/system-26B131-group-5moi1w0g (copy of the owner's stage2.raw, readback verified, source unchanged). It has the 39 libraries loginwindow needs.
- `python3 tools/root_mount.py build/system-26B131-group-5moi1w0g/disk.img --vm-disk --launchd --desktop`
- What each step needed:
  1. AppleEFIRuntime and AppleEFINVRAM are linked but never started (`DORMANT`, tools/collection_probe.py). Started, the first panicked; they also write firmware variables.
  2. `/model` in the device tree (efi/handoff.h, MacPro7,1): AMFI panics without it.
  3. rootprobe/display.inc: the firmware's screen as a nub for Apple's IOBootFramebuffer.
  4. IOHIDFamily's code-less plug-ins: without them no keyboard or pointer driver.
  5. IOBluetoothFamily: bluetoothd waits for its controller service; Language Chooser and WindowServer wait for bluetoothd.
- Result: build/vm-collection-60q6msdy (kernel build/vm-only-root-mount-iiehk3lu): the boot text is gone, the macOS pointer is on the screen, Language Chooser is in its event loop.
- Diagnosis, VM only, written to guest.log through QEMU's debug port: `blade-crash=1`, `blade-exits=1`, `blade-threads=SECONDS` (every program's threads), `blade-trace=NAME,NAME` (files opened, programs started), `blade-stack=NAME`. Do not use `serial=1` with them: the emulated line slows the boot.

## 20 December 01:12: LOGIN SCREEN ON THE BLADE (bare metal, no Linux, no VM)

Source-built XNU started macOS 27.2.1 from the Micron to the login screen: photo `private/physical/login-20261220.jpg`,
boot text `private/physical/boot-text-20261220.jpg`. Entry 88fbf2b0, the `hide_ec()` kernel. That confirms the cause of
the stuck drivers. One boot so far. Owner's report: keyboard and pointer do not respond. No account exists, so no login.
The sandboxd "Data/Stack execution not permitted" lines did not stop the boot. First blocker: input.

**Input, cause and fix (staged, not installed, not booted):** with kernelmanagerd up, DriverKit's AppleUserHIDDrivers
takes USB keyboards and mice; in the VM it crashes each time with "Library not loaded: .../DriverKit" (`private/vm/l51.log`).
Seen in the VM only; assumed the same on the Blade. `dk=0` (XNU's own switch) turns DriverKit drivers off, so the kernel's
IOHIDEventDriver matches. Added IOUSBHostHIDDeviceSafeBoot: without it only boot-protocol keyboards had a driver.
The built-in trackpad is I2C (ELAN0406 on the Intel LPSS controller 00:15.0) and has no driver here: use a USB mouse.
Kernel `build/root-mount-q9agknuu`. Test counts: build/tests.log (142 ran). Next: owner installs with "Install Blade Kernel Update".

**USB storage drops out on the Blade (photo `private/physical/uas-errors-20261220.jpg`, guest clock 17:27):** launchd
runs, but the Micron was enumerated 17 times, with reads and writes failing 0xe00002ca and APFS syncs failing. Cause
(strong evidence, fix not booted): macOS drives it with UAS; the owner's Arch disables UAS for 152d:f583 in
`/etc/modprobe.d/usb-ssd.conf`. Fix: `PLAIN_USB` in tools/collection_probe.py, Apple's own "Force BOT Protocol" rule for
this drive. Kernel `build/root-mount-n49qz75z`, includes the input fix. Because writes failed, reset macOS too.
Next: owner runs `python3 -I ~/blade-native27/tools/micron_install.py`, then F12.

**Keyboard works on the Blade (owner, 20 December, entry 1813f2be); trackpad kernel staged, not booted.**
At the owner's request the trackpad uses their own OpenCore kexts (OCUSB stick, copied to `private/opencore-trackpad`,
pinned in tools/trackpad_kexts.py): VoodooI2C 2.9.1, VoodooI2CHID, VoodooInput 1.1.7, VoodooGPIO, VoodooI2CServices.
Also needed: Apple's AppleTopCaseHIDEventDriver and AppleTopCaseDriverV2 (VoodooInput poses as model 641);
`-vi2c-force-polling`; `windows_2015()` in tools/collection_probe.py (_OSI answer, in place of SSDT-XOSI; the owner's
SSDT-GPI0 and SSDT-ELAN-I2C0 are not applied); in-kext parent classes in the linker copy. Kernel `build/root-mount-9x_mt3jk`,
entry dfd25d7c. 143 tests ran, 139 passed, 4 skipped. Own fallback driver (compiles, unlinked, untested):
`private/trackpad-fallback`. Next: owner runs `python3 -I ~/blade-native27/tools/install_survey.py --micron-entry`, then F12.

**Voodoo kernel (entry dfd25d7c) booted on the Blade 20 December: login screen yes, trackpad NO (owner).** No log could be
read: the Micron's macOS volume needs an administrator password on Arch. All driver tables of the linked kexts were checked and
are sound, so the stop is at run time. Next kernel `build/root-mount-95cm5pxb`, entry 362cc5a5, staged, NOT booted: same drivers plus
`rootprobe/trackpad_report.inc` (blade-trackpad-report=1), which shows the Voodoo messages, which of 11 drivers exist, the
firmware's answers (_STA, _CRS, _DSM) and a direct question to the trackpad, for about 75 s before the login screen.
143 tests ran, 139 passed, 4 skipped. First blocker: where the trackpad chain stops. Next: owner runs
`python3 -I ~/blade-native27/tools/install_survey.py --micron-entry`, F12, photographs the report.

**Report kernel (entry 362cc5a5) booted on the Blade 20 December; photo `private/physical/trackpad-report-20261220.jpg`.**
The trackpad answers at I2C address 0x15, register 1. VoodooI2C's controller driver runs and publishes device nubs, but
I2C0 has no ACPI children, so no VoodooI2CDeviceNub. On Arch the same TPD0 has _STA 15 and its siblings 0. Suspects, not
proven: the _OSI patch has no effect, or SSDT-ELAN-I2C0 (sets I2CN, DTPD, TPDT...) is needed. Second blocker: the owner's
USB mouse (1d57:fa61, port 3-10, mouse on interface 1) does not move the pointer, though the keyboard works; the arrow is
drawn at the top left. Our personalities should match it; cause unknown, the next kernel must report USB/HID state too.
Next: owner copies DSDT and SSDTs to `private/acpi` (root-only files; not MSDM), then test the fix against them offline.

**Both pointer causes found, fixes staged, NOT booted (20 December): kernel `build/root-mount-r23lh1we`, entry 8e8dc749.**
- Trackpad: TPD0._STA needs I2C0.I2CN & 1. The DSDT sets it with a module-level Store, which AppleACPIPlatform's ACPICA
  does not run (it has the "Unsupported module-level executable opcode" message). `rootprobe/blade_dsdt.h` gives the Name
  the value 1 in the RAM copy, plus the checksum, before AppleACPIPlatform starts. Same effect as SSDT-ELAN-I2C0.
  Tested on the Blade's real DSDT (`private/acpi`): two bytes change. _CRS also needs OSYS >= 2012: `windows_2015()`.
- USB mouse: our own list in `rootprobe/blade_usb.inc` lacked PCH port 10 (HS10, hotplug in the firmware). Added.
- The report now also lists USB enumeration and every HID device with its report count; it ends early if the trackpad's
  whole driver chain is up. 144 tests ran, 140 passed, 4 skipped.
Next: owner runs `python3 -I ~/blade-native27/tools/install_survey.py --micron-entry`, then F12.

**Entry 8e8dc749 booted on the Blade 20 December but stopped before the login screen** (photo
`private/physical/hid-stall-20261220.jpg`: "kernelmanagerd stall (60s): 'IOHIDInterface' (a,20000001)"). 0x20000000 is
kIOServiceModuleStallState: a matched rule names a driver that is not loaded. Best explanation: VoodooInput's actuator
device matched "Actuator Event Driver - TopCase - 641", whose AppleActuatorDriver was not in our collection. It implies
the trackpad chain now reaches VoodooInput, which is not otherwise shown. 96 rules named missing drivers.
Fix, staged, NOT booted: AppleActuatorDriver added, the build drops rules that name a missing driver (now 0), and the
report no longer queries busy devices. Kernel `build/root-mount-996ufu4v`, entry 8a5ef2c3. 144 tests ran, 140 passed, 4 skipped.
Next: owner runs `python3 -I ~/blade-native27/tools/install_survey.py --micron-entry`, then F12.

**Owner, 20 December: "mouse works now" on the Blade with entry 8a5ef2c3.** That boot confirms the AppleActuatorDriver fix
(login screen back). Not yet clear whether the built-in trackpad works too, or only the USB mouse.

**Next step, staged, NOT booted: the owner's own account.** Kernel `build/root-mount-wqsrfafj`, entry da866095.
- `tools/set_account.py` (owner runs it; name and password never reach the chat, logs or this laptop's disk) writes
  BLADE-ACCOUNT.BIN, a salted PBKDF2 hash plus the account's files, to the root of BLADEEFI, outside the EFI folder so
  that the installers' backups do not copy it. FAT is not encrypted: delete it after the first login.
- The loader leaves it in the last 16 KiB of the memory map's buffer; `rootprobe/darwin27/account.inc` checks it and
  makes the account once, before opendirectoryd starts; an existing account is never changed. It also removes
  opendirectoryd's old sqlindex, which it makes again.
- The trackpad report appears only if Apple's trackpad driver is not up within 15 s.
- 149 tests ran, 145 passed, 4 skipped. Typing a password at the login screen was never tested in the VM.
Next: owner runs `python3 -I ~/blade-native27/tools/install_survey.py --micron-entry`, then
`python3 -I ~/blade-native27/tools/set_account.py`, then F12 and logs in.

**Blade result, 20 December about 02:45: entry da866095 stopped at the Apple logo. The owner never saw a login screen.**
Evidence so far, all from older VM logs; the cause on the Blade is NOT proven:
- The only VM run with an account and no automatic login (`build/vm-collection-bsel9f40`) also stopped after
  "StartedAuthCopy". AppSSODaemon crashed 12 times in that wait, and 0 times in the run without an account (2rl2nuar),
  where the login screen appeared after 95 s (59 s in ze9_oftb).
- That crash: `+[POBaseSystemSupport getSystemVolumeUuid]` reads `kern.bootuuid`, gets nothing, and passes NULL to
  `+[NSString stringWithUTF8String:]`. authd, login, LocalAuthenticationCore and CryptoTokenKit contain the same name.

**Next, staged, NOT booted:** kernel `build/root-mount-s6nf3xgu`, entry 37ed7659 (replaces da866095).
- `kern.bootuuid` = the volume group AF7BBCF8-... when opendirectoryd starts (also a folder name on Preboot; the hosted
  port passes the group too). Not through /chosen boot-uuid, which would change how IOKit picks the root.
- Boot log `/private/var/db/blade-boot.log` on the Data volume: crashes, program ends, loginwindow's own log, and the
  login programs' threads from 60 s on, each minute. `tools/read_log.py` (read-only open) saves it with the owner's names
  hidden to `private/boot-logs`. Not yet tried on the real Micron.
Next: owner runs `python3 -I ~/blade-native27/tools/install_survey.py --micron-entry`, F12, waits 5 minutes at most, then
in Arch `python3 -I ~/blade-native27/tools/read_log.py`.

## 20 December, about 03:00: HOME SCREEN ON THE BLADE (owner's words: "working got to home scrren"), entry 37ed7659
Bare metal, own account. The kern.bootuuid fix came with that boot. Boot log not read yet. Drawn in software, no Metal.

**Goal now: graphics acceleration.** macOS 27 wants Metal 4 and has no Intel graphics driver; Tahoe's reached Metal 3.
Found: the system image on the Micron already holds `/Library/GPUBundles/XnuCpuMetal.bundle` (Metal 4 device on Vulkan, from
the owner's hosted project, through libvulkan_virtio and Linux). Plan, without Linux:
1. Our kernel makes the Intel graphics run commands (`rootprobe/gpu_test.inc`). STAGED, not booted.
2. A small kernel driver: memory objects, address spaces, submission, interrupts, with the interface Mesa's `xe` backend uses.
3. Mesa 26.3.1's Intel Vulkan driver (anv, sources in `~/xnu86-kit/gpu-build/mesa/src`, read only) built for macOS x86_64 in
   place of libvulkan_virtio. Blocked: building it needs Arch packages libclc and spirv-llvm-translator.
4. The IOAccelerator service that names the bundle (hosted `XnuCpuMetal.kext`, minus its Linux calls), then WindowServer.
The 3080 and the native 240 Hz display engine are later work.

**Staged, NOT booted:** kernel `build/root-mount-7711hewz`, entry 9769148d (replaces 37ed7659). 45 s after opendirectoryd starts
it runs one small list on the copy engine (two stores, a 64x64 fill) and one on the render engine (two stores). No display
register is written. Results go to the boot log ("gpu RESULT"). 155 tests ran, 151 passed, 4 skipped.
Next: owner runs `python3 -I ~/blade-native27/tools/install_survey.py --micron-entry`, F12, stays 3 minutes at the desktop, then in
Arch `python3 -I ~/blade-native27/tools/read_log.py`.

**Boot log read for the first time (03:12), `private/boot-logs/20261220-031256.log`.** It is from entry 37ed7659, the boot
that reached the desktop: login state goes through to ContinueAfterDesktopReady, AppSSODaemon no longer crashes. The GPU test
kernel 9769148d was NOT installed or booted yet (newest receipt in private/efi-backups is 37ed7659, 02:59 UTC).
Reader fixes: macOS had added a fifth volume, and a growing file has space reserved behind its end. Still crashing in that
boot: xprotectd 23 times, rapportd 14, corespotlightd 7. 155 tests ran, 151 passed, 4 skipped.

## 20 December, 09:00: THE INTEL GPU RAN OUR COMMANDS ON THE BLADE (entry 9769148d, log 20261220-085635.log)
Render engine PASS: two stores, 41 us. Copy engine: first store done, then stuck at the wait after the fill. Fault data 0x60007 =
page 0x60007000, the last page of the test square: the copy engine's addresses go through the context's own address space, whose
table was empty (inferred from the fault, not yet confirmed by a pass). No Metal yet; System Information shows no graphics.

**Settings "About exited": cause proven.** Shared cache shift 0x100d7000 (fits 14 of 16 distinct first frames). Scrolling ->
AppKit _PerfRegulatorStart -> work_interval_create(0x30000000, CA_CLIENT) -> our kernel's privilege check -> EPERM -> AppKit
aborts. Any AppKit window could hit it; seen in AboutExtension (5) and GeneralSettings (1). Fixed in DARWIN27_UNITS
(sys_work_interval.c). `tools/cache_symbols.py --slide HEX ADDRESS...` names crash frames. Spotlight's corespotlightd throws in
-[SPCoreSpotlightTask _makeSIQueryWithQueryString:queryContext:] (unrecognised selector): not fixed.

**Staged, NOT booted:** `build/root-mount-8c3hakq4`, entry 30f03148 (replaces 9769148d): the scroll fix; GPU test with four-level
page tables, a command list, a copy of the real screen, and a 96-pixel green square near the lower left corner.
155 tests ran, 151 passed, 4 skipped. Mesa's Intel build is still blocked: libclc and spirv-llvm-translator are not installed.
Next: owner runs `python3 -I ~/blade-native27/tools/install_survey.py --micron-entry`, F12, 3 minutes, then `tools/read_log.py`.

## 20 December, 09:30: INTEL GPU PASSES ALL THREE TESTS ON THE BLADE (entry 30f03148, log 20261220-091230.log)
Render PASS, copy PASS (4096 of 4096 pixels), real screen PASS: 2560x1440 copied through our own page tables, 57408 of 57600
sampled pixels equal, 17.0 ms at the idle clock (200 MHz). Owner: scrolling works, trackpad works, thinks they saw the square.
Still no Metal: nothing in macOS uses the GPU yet.

**Shutdown hangs** (owner; same end in every saved boot log): reboot_kernel suspends launchd, which happens only after the first
unmount pass, and then never switches off. The last pass unmounts Data, where our boot log was still open and being written:
main suspect, not proven.
**Staged, NOT booted:** `build/root-mount-44_rtezo`, entry e8b06688 (replaces 30f03148). `rootprobe/darwin27/power_off.inc`: closes
the log first; text on the screen; after 45 s stuck prints where, syncs and switches off; last resort the chipset's PM1a register
(_S5 = 7) or 0xcf9 for restart. GPU test repeats the screen copy at 1450 MHz. 156 tests ran, 152 passed, 4 skipped.

**Mesa:** libclc and spirv-llvm-translator are installed. Copy of the sources in `build/mesa`. Still missing on Arch: ninja flex bison
python-yaml python-packaging (python-mako is in build/mesa/py).
Next: owner installs those, then `install_survey.py --micron-entry`, boots, uses Shut Down. Then: GPU kernel driver + Mesa build.

## 20 December, 09:40: MESA'S INTEL VULKAN DRIVER BUILDS FOR macOS; the Blade froze once
**Freeze** (entry e8b06688, new part of log 20261220-092444 in 20261220-092444.new.log; the rest of that file is the older log).
All GPU tests PASS, also at a higher clock (asked 1450, ran 1200 MHz: whole screen copied in 3.06 ms, 15.2 ms at 200 MHz). Log stops
about 4-5 minutes in, roughly 2 minutes after the last GPU test, in normal activity. No shutdown had begun, so the shutdown fix is untested.
No hardware error in Arch's journal or /var/crash. Cause UNKNOWN. Different from the good boot before: the clock test;
modelmanagerd hit its memory limit 85 times (once before).
**Staged, NOT booted:** `build/root-mount-gnzabpor`, entry 03899135 (replaces e8b06688): GPU test off (blade-gpu-test=1 to run it, 2 with the
clock), `blade-beat` line every 10 s with free and wired memory, old log is cleared first. Shutdown fix unchanged. 156 tests ran,
152 passed, 4 skipped.

**Mesa 26.3.1 anv for x86_64 macOS:** `build/mesa/mbuild/src/intel/vulkan/libvulkan_intel.dylib` (26 MB, sha256 1e638a953c299df7), built by
`mesa/build-intel.sh` + `mesa/intel-macos.patch` + `mesa/blade` (libdrm stand-in that calls an IOKit service named BladeGPU). Core entry points
present. NEVER RUN yet: the BladeGPU service does not exist.
**Next: the kernel driver BladeGPU** with the calls of include/drm-uapi/xe_drm.h that anv's xe backend makes: DEVICE_QUERY, GEM_CREATE,
GEM_MMAP_OFFSET, VM_CREATE/DESTROY/BIND, EXEC_QUEUE_CREATE/DESTROY, EXEC, SYNCOBJ_*. Then XnuCpuMetal's accelerator service.

## 20 December, 10:15: SHUTDOWN WORKS on the Blade; kernel service BladeGPU written, staged, NOT booted
**Owner, entry 03899135:** shut down works. Log 20261220-094326: up about 197 s with no GPU test, no freeze, clean shutdown. Too short to
rule out the earlier freeze (that one came 4-5 minutes in).
**BladeGPU** (`rootprobe/blade_gpu.inc`, `rootprobe/gpu/`): the calls of Linux' xe driver that Mesa's Intel driver makes. `drm_core.h` holds
memory, address spaces, queues and sync objects without hardware; `engine.h` the chip's settings (values read from Arch's i915 module:
page attributes, cache table, known faults, register allow list) and the commands around each list. Only the render engine, one list
at a time, polled (no interrupt yet), 8 s limit, then engine reset. Nothing is touched before the first program opens it.
Clock stays the firmware's 200 MHz unless blade-gpu-clock=MHz. blade-gpu=0 leaves the service out.
**Carried files** (`tools/gpu_payload.py`, `darwin27/gpu_files.inc`): the kernel writes Mesa, gpu-check and
/Library/LaunchDaemons/local.blade.gpu-check.plist to the Data volume once per version. gpu-check starts 75 s after launchd loads it and reports
into the boot log ("blade-gpu says"); its own output comes with tools/read_log.py.
**Found before booting:** lld had turned Mesa's 9180 empty entry points into garbage addresses; cleared by tools/fixnulls.py and checked.
**Evidence without the Blade:** tests/gpu/run.sh runs Arch's real Mesa 26.3.2 Intel driver on drm_core.h: 64 lists, 10356 commands, every
address mapped, nothing left over. gpu-check passes on Arch's normal driver (2560x1440 frame 3.3 ms). 159 tests ran, 155 passed, 4 skipped.
NOT tested anywhere: the IOKit part, the engine part and Mesa on macOS.
**Staged:** `build/root-mount-lelc9tta`, entry abfc7bff (replaces 03899135). Low memory needed up to 0x5b12000 (before: 0x550b000).
**Next:** `python3 -I tools/install_survey.py --micron-entry`, boot, wait 3 minutes at the home screen, shut down, `python3 -I tools/read_log.py`.
Then the accelerator service for XnuCpuMetal.bundle (Metal 4) on top of it.

## 20 December, after the 10:04 boot: BladeGPU starts on the Blade, Mesa crashed in our own code; fixed, staged, NOT booted
**Log 20261220-101641 (entry abfc7bff):** about 596 s up with no freeze, clean shutdown. Files installed (3, error 0). BladeGPU came up at
first use: subslices 0x3, clock request 0x6000000 (100 MHz measured), "ready". No list was run: gpu-check died (signal 11) before that.
Crash loops still there: modelmanagerd 349, xprotectd 57, rapportd 48, corespotlightd 9.
**Cause:** the build puts bladedrm_compat.h in front of bladedrm.c too, so bladedrm_open() called itself for ever (stack full).
**Found by testing before another boot:** plain ioctl() in Mesa did not reach our calls; stat() of a missing path; and macOS gives a second
mapping of an object the first one's address, with one release ending both (IOMemoryDescriptor::makeMapping). Mesa does map twice.
Now one mapping for each object until it is closed. MAP_FIXED is refused (VK_EXT_map_memory_placed does not work).
**Evidence:** tests/gpu/run.sh now also runs Arch's real Mesa through bladedrm.c over a stand-in for IOKit that shares mappings as Apple's
does: 388 calls, 0 mappings left, 0 wrong releases; tests/gpu/shim_check.cpp for the mapping rules. 159 tests ran, 155 passed, 4 skipped.
NOT tested: GPU lists from Mesa on the chip.
**Staged:** `build/root-mount-d_wqtbub`, entry 165a4758 (replaces abfc7bff).
**Next:** `python3 -I tools/install_survey.py --micron-entry`, boot, 5 minutes at the home screen, shut down, `python3 -I tools/read_log.py`.

## 20 December, after the 10:31 boot: MESA'S INTEL VULKAN DRIVER WORKS ON THE BLADE'S GPU under macOS
**Log 20261220-104342 (entry 165a4758):** gpu-check ALL PASS on real hardware: fill, compute shader, triangle 256x256, triangle 2560x1440 x60
(every pixel right). 23.07 ms a frame at 200 MHz (Arch, full clock: 3.3 ms). Up 535 s, no freeze, clean shutdown. Crash loops unchanged.
**Not yet:** the macOS desktop does not use it. **Next:** accelerator service that names XnuCpuMetal.bundle, then WindowServer.

## 20 December, about 11:00: Metal service and plugin written, staged, NOT booted
**What it is:** `metal/kext` (BladeMetalAccelerator, an IOAccelerator, joined to the collection) names `/Library/GPUBundles/BladeMetal.bundle`.
The bundle is built by `tools/metal_bundle.py` from the owner's xnulinux plugin source (read only, 3 names changed), with
the matching libxnu_m2v.dylib (72d2389e, from gpu-build/out-v3), the Vulkan loader and our Mesa. The installed XnuCpuMetal.bundle is not touched.
**Order at boot:** gpu-check after 75 s (now also: GPU writes into the program's own memory); only if all pass it offers Metal
(BladeGPU selector 2, root only) and runs `metal/metal_check.mm`: device, shaders from source, compute, triangle 2560x1440, IOSurface, Metal 4 compute.
**On purpose not there yet:** display pipe and AGDC, so WindowServer keeps drawing in software.
**Evidence:** gpu-check with the new shared-memory part ALL PASS on Arch's real driver; rig 65 lists, 0 broken. 160 tests ran, 156 passed, 4 skipped.
NOT tested anywhere: the kext, the plugin with our Mesa, metal-check.
Collection now 75,333,632 bytes, SURVEY_END 0x691c000; caps of 64 MiB raised to 256 in readback.py and install_survey.py (the loader's own limit).
**Staged:** `build/root-mount-ap7b3onc`, entry 982ba0ce (replaces 165a4758).
**Next:** `python3 -I tools/install_survey.py --micron-entry`, boot, 5 minutes at the home screen, shut down, `python3 -I tools/read_log.py`.
Then: display pipe from XnuCpuMetal.cpp (screen mapped write-combined, no Linux header behind it), WindowServer on Metal.

## 20 December, 11:02 boot (982ba0ce): METAL AND METAL 4 PASS on the Blade's Intel GPU, off screen
**Evidence:** private/boot-logs/20261220-110347.log. Device "Intel(R) UHD Graphics (TGL GT1)", Metal 3 and Metal 4 yes; shaders from source 1442 ms;
compute 65536/65536; triangle 2560x1440 every pixel right; window surface (IOSurface) every pixel right, 18.95 ms; Metal 4 compute 4096/4096.
gpu-check ALL PASS again, shared memory included. Up 566 s, no freeze, clean shutdown. Crash loops unchanged (modelmanagerd 331, xprotectd 54, rapportd 45).

## 20 December: WindowServer on Metal written, staged, NOT booted
**What it is:** `metal/kext` is now built by `tools/metal_bundle.py` from the hosted XnuCpuMetal (accelerator, AGDC, display pipe), XnuDisplay (the
framebuffer) and the surface client, with checked edits: scanout mapped write-combined and exactly as large as the screen, 60 Hz, no Linux channel.
The GPU is started and Metal offered before WindowServer starts (blade_login_ready), then the screen as "blade-panel" instead of IOBootFramebuffer.
**Way back:** rootprobe/darwin27/metal_try.inc. `/private/var/db/blade-metal-try` holds the kernel's UUID from the try until a shutdown from the menu;
found at the next start, that start draws in software and leaves the GPU alone. blade-metal=0 switches Metal off for good.
gpu-check no longer starts by itself (Disabled). WindowServer's own log goes to the boot log; the kext's lines too (xnudisplaypipe, xnuagdc, XnuDisplay).
**Evidence:** builds and links; 161 tests ran, 157 passed, 4 skipped. The display pipe has drawn macOS 27 on the hosted Mac, never on this hardware.
**Staged:** `build/root-mount-oekiizfy`, entry 5480d37d (replaces 982ba0ce). New: tools/register_kernel.py.
**Next:** `python3 -I tools/install_survey.py --micron-entry`, boot, use the desktop, shut down, `python3 -I tools/read_log.py`.
Then: GPU clock (200 MHz now), interrupts instead of polling, brightness.

## 20 December, 11:13 boot (5480d37d): GPU, panel and display pipe start; WindowServer could not open the GPU
**Evidence:** private/boot-logs/20261220-111740.log, photo private/physical/20261220_111323.jpg. CoreDisplay opened the pipe, took its capabilities and
registered for notifications. Then 14 WindowServer crashes, all "Failed to create MetalDevice": vkCreateDevice -3 after Mesa's
"/tmp/xdg-runtime-mesa-0 exists but has wrong owner". WindowServer's real user is root, its files belong to another user. No frame was drawn.
**Cause:** anv_state_table_init wants an anonymous file; without memfd Mesa makes one in /tmp. Sandboxed programs would be refused as well.
metal-check (root) did not show it.
**Fix:** on macOS the table is one plain 1 GiB reservation, no file (anv_allocator.c, in mesa/intel-macos.patch). tests/gpu/state_table_check.c: 8 threads, 1.6 million entries right.
161 tests ran, 157 passed, 4 skipped. The rebuilt driver has NOT run on the Blade.
**Staged:** `build/root-mount-h9qc69o3`, entry 67d65a0c (replaces 5480d37d). Another kernel UUID, so it tries Metal again.
**Next:** `python3 -I tools/install_survey.py --micron-entry`, boot, shut down, `python3 -I tools/read_log.py`.

## 20 December, 11:20 boot (67d65a0c): THE macOS DESKTOP IS DRAWN BY THE BLADE'S INTEL GPU (Metal, WindowServer)
**Evidence:** owner: works, but the pointer lags and two pointers show. private/boot-logs/20261220-113156.log: CoreDisplay swaps its frames itself, 855+
frames, copy to the screen 2.0 ms on average, 2 frames not drawn within 500 ms (login), no hang, WindowServer never crashed, up 413 s, clean shutdown.
**Slow:** most frames 40 to 250 ms apart, about 45 ms of each spent waiting for the GPU at 200 MHz.
**Known gap:** 7 draws refused by metal2vulkan (StageSize, entry weight 104953 past the bound 99109): some effect is missing.
**Second pointer:** not explained. Either IOFramebuffer draws its own into the picture or slow frames leave a trail; now counted.
**Change:** GPU clock 1000 MHz while there is work, the firmware's 200 MHz after 100 ms without (blade-gpu-clock=N, 0 = off). Log lines: "blade-gpu: N lists",
"blade-screens" (the screen's registers, read only, for a hardware pointer), "pointer moved", real CPU speed in blade-beat.
**Risk:** boot e8b06688 froze about 2 minutes after a short test at 1200 MHz; cause still unknown.
161 tests ran, 157 passed, 4 skipped.
**Staged:** `build/root-mount-nfbfxyml`, entry f281abbf (replaces 67d65a0c), NOT booted.
**Next:** install, boot, 5 to 10 minutes, shut down, `python3 -I tools/read_log.py`. Then: pointer on the chip's own cursor plane.

## 20 December, 11:37 boot (f281abbf): 1000 MHz works, the pointer still trails; cause found
**Evidence:** owner's video private/physical/20261220_114606.mp4 and private/boot-logs/20261220-114901.log. Two arrows only while moving; the kernel drew none
of its own (0), so they are the old and new place of one pointer. Up about 630 s at 950-1000 MHz under load, no freeze, no hang, clean shutdown.
**Cause:** the GPU wait fell from about 45 to about 4 ms a frame, but the best gaps stayed at 20-40 ms (about 27 frames a second). Reading of the code: our
pretend 60 Hz refresh is waited for twice a frame (frame shown, next frame started). The panel itself runs at 240 Hz (48 frames in 200 ms).
**Change:** pacing 120 Hz (xnulinux_hz=N); pointer on the chip's cursor plane (rootprobe/pointer.inc, gpu/pointer.h; blade-pointer=0 turns it off), through
IOFramebuffer's hardware pointer. First display registers we write: 0x70080/84/88, 0x70140, 0x7017c. It takes buffer blocks 960-1023, which the firmware left free.
162 tests ran, 158 passed, 4 skipped. None of them can show the pointer on the real screen.
**Staged:** `build/root-mount-p32xi3qw`, entry 6eab6975 (replaces f281abbf), NOT booted.
**Next:** install, boot, 5 minutes, shut down, `python3 -I tools/read_log.py`; look for "blade-pointer", "pointer picture", "pointer placed", frame gaps.

## 20 December: pacing raised to the panel's own 240 Hz (owner asked)
6eab6975 was never seen booted. Only change: default pacing 120 -> 240 Hz in the display pipe and the panel (xnulinux_hz=120 goes back).
162 tests ran, 158 passed, 4 skipped.
**Staged:** `build/root-mount-2vhs6w8g`, entry b6b726ad (replaces 6eab6975 or f281abbf), NOT booted.
**Next:** as above: install, boot, 5 minutes, shut down, `python3 -I tools/read_log.py`; compare the frame gaps with 20261220-114901.log.

## 20 December, 11:58 boot (b6b726ad): HARDWARE POINTER WORKS, smooth, one arrow (owner). Dragging windows flickers
**Evidence:** private/boot-logs/20261220-120315.log: pointer placed 3808 times, 46 pictures, 0 refused; up 175 s, no hang, clean shutdown.
**Dragging:** most frames 20 to 80 ms apart. The GPU is busy about 13 ms a frame (1335 ms for roughly 100 frames), the copy takes 2 ms: the rest is not
explained, so on the processor's side or waiting. Pictures were copied over the visible one: torn frames, likely the flicker.
**Change:** rootprobe/flip.inc: three hidden pictures, the chip turns to a finished one (0x7019c; blade-flip=0 turns it off); back to the firmware's
picture for shutdown and crash text. GPU memory no longer cleared twice. entry/countdown.h: no HALT typing (owner asked), 3 seconds, any key cancels.
rootprobe/darwin27/watch.inc (blade-watch=1, replaces blade-threads=60): samples WindowServer one second in four from 45 s after start, lines wR/wW;
also "memories made" and "from one shown to the next handed in".
163 tests ran, 159 passed, 4 skipped.
**Staged:** `build/root-mount-hw55p_30`, entry 8212e36d (replaces b6b726ad), NOT booted.
**Next:** install, boot, drag windows for a minute or two, shut down, `python3 -I tools/read_log.py`; name the wR/wW addresses (tools/cache_symbols.py).

## 20 December, 12:24 log (8212e36d): page flips run, owner: "getting better", dragging still flickers; symbols in System Settings missing
**Evidence:** private/boot-logs/20261220-122402.log, private/physical/20261220_121532.jpg. Clean shutdown after 296 s.
Read with `python3 -I tools/watch_profile.py LOG BUILD_FOLDER FIRST LAST` (new: names the wR/wW samples).
**WindowServer's main thread, sample by sample:** (1) each picture gets an extra full-screen colour pass on the GPU (CoreDisplay
RunFullDisplayPipe) and waits for it; (2) that pass makes a colour table anew, all threads fighting for one lock (CurrentHeadroom);
(3) the copy of a finished picture to its surface (_writeTwinsBack) waits for the translator's lowering thread, up to ~0.3 s;
(4) new shaders are translated while the screen waits (~0.9 s once).
**Cause of 1 and 2, from CoreDisplay's code, not yet proven on the Blade:** our display description (AGDC 0x711, linearization) lacked
flag 4, "can change between pictures"; one picture then falls back to the GPU and that state keeps itself.
**Change:** flag set (blade-color=0: as before); the colour tables that then come to our driver are logged (blade-color:), NOT applied,
so colours may look slightly different. blade-log now WindowServer, System*, iconservices* (for the missing symbols).
163 tests ran, 159 passed, 4 skipped.
**Staged:** `build/root-mount-emkpwfwj`, entry 4c45f5bf (replaces 8212e36d), NOT booted.
**Next:** install, boot, open Settings, drag, shut down, `python3 -I tools/read_log.py`; is RunFullDisplayPipe gone from the profile?
Then apply the tables in the pipe's colour hardware; then 3 and 4; the symbols.

## 20 December, 15:02 log (4c45f5bf): owner: "still not fixed"; the extra colour pass still runs
**Evidence:** private/boot-logs/20261220-150218.log (up at least 205 s). RunFullDisplayPipe is in the main thread's samples as before.
The colour tables (selector 7) and the matrix CoreDisplay sends are the identity (sampled places): not applying them is harmless.
**From CoreDisplay's code:** after one picture that fell back, each colour step is marked "by the GPU" (1) in the pipe's wanted state
and stays so; only a change of the surface's colour space sets it to "by the display" (2) again. The display mode is 2 (from the
samples), so that gate is open. What made the first picture fall back is NOT known.
**Change:** BladeMetal.bundle logs the pipe's state (blade-pipe:, with CoreDisplay's reasons at +0x914) and sets the stuck steps to 2,
marked changed, between pictures, at most 12 times. CoreDisplay's own check decides again. blade-pass=0: only log.
**Settings symbols:** Settings' own messages name no cause. Open lead, unproven: WindowServer draws refused by metal2vulkan as too
large (entry weight 104953, bound 99109).
163 tests ran, 159 passed, 4 skipped.
**Staged:** `build/root-mount-hsnhb5ps`, entry 0fde732f (replaces 4c45f5bf), NOT booted.
**Next:** install, boot, drag, shut down, `python3 -I tools/read_log.py`, then `grep -a blade-pipe` in the log. Reading tools: build/analysis.
**Checked before installing (owner asked):** tests/test_pipe_state.py runs CoreDisplay's own AreOperationsSupportedInHW natively on a
made-up pipe: stuck steps force the pass, after bladePipeLook it answers "no pass needed"; nothing else is changed. Not covered: what
keeps the pass on in the real WindowServer, and the screen without it. Rebuilt with two more logged values: `build/root-mount-aul7rmw1`, entry 86aa3b5c
(replaces 0fde732f, which was never installed), NOT booted.

## 20 December 2026, 86aa3b5c booted: the "stuck mark" cause above was WRONG; the real one found
**Boot (private/boot-logs/20261220-152136.log, up at least 302 s, no hang or panic lines):** the pass still ran in nearly every picture. Every
blade-pipe line: mode 2, reasons 0x200, steps 3 3 0 3 2, shown the same. No step was 1, so nothing was ever given back.
**Cause:** our answer to AGDC 0x711 for linearization (kind 4) had no plane mask at entry+4 (matrix and gamma have 1). IOPresentment
(IOPresentmentCreateLinearizationDictionary) drops an entry that names no plane, so CoreDisplay knew no linearization at all, and
SupportsLinearization(plane, true) said no: reason 0x200, a GPU pass per picture. The flag 4 added in 4c45f5bf sat on a dropped entry.
**Fixed:** plane mask 1 (blade-color=0: as before). The give-back code is removed. The plugin now logs the entries CoreDisplay kept, and
every 500 command lists how many passes ran.
**Test (tests/test_pipe_state.py):** our real answer through IOPresentment's own pack and unpack code, then CoreDisplay's own check, in the state
of the log: the old answer gives 0 entries and exactly 0x200; the new one gives 1 entry and no reason. Not covered: the real
WindowServer, and how the screen looks without the pass.
164 tests ran, 160 passed, 4 skipped, 0 failed.
**Staged:** `build/root-mount-s4r_g58x`, entry 6b7d9a2c (replaces 86aa3b5c), NOT booted.
**Next:** install, boot, drag windows, shut down, `python3 -I tools/read_log.py`, then `grep -a blade-pipe` in the log (passes should stay near 0).
After that: the twin copy wait (up to about 0.3 s), shader translation hitches on the main thread, Settings symbols.

## 20 December 2026, 6b7d9a2c booted: DRAGGING FIXED (owner: "way better no glitch when dragging windows")
**Boot (private/boot-logs/20261220-155035.log, up at least 211 s):** "2500 command lists, 0 passes". The extra GPU pass is gone.
**Refused draws:** 3 times in WindowServer, fixed_frag_lph_cph/cpf with a video (YCbCr) picture read in place, weight 104951/104953, bound 99109.
Measured on Arch on the same GPU: one such picture 1.2-1.7 s, two 1.6-2.1 s to build; all fit a 128 KB stack.
**Change (build/m2v, our own copy of metal2vulkan; the hosted trees are untouched):** bound 190000 for fragment functions only; the threads
that build pipelines get a 16 MB stack (a heavy compute test overflowed the default 2 MB, which ends the process).
Library d5504781 (was 72d2389e, kept in private/metal-old). Built with build/m2v/build-mac.sh, same exports.
**Start arguments:** blade-watch, blade-trackpad-report and "System" in blade-log are off (they cost speed). To measure again, put them back.
**metal2vulkan's own GPU tests on Arch (runtime crate):** icon, fetch and lone_fetch groups all pass. In the full set 13 tests failed: 3 pass
when run alone, 10 repeat (device row alignment/placement, a source text check, a compute shader past the old bound). Not run on the
original source, so "they failed before too" is an inference from their messages. The stack overflow test no longer overflows; whether it passes was not seen.
**Settings symbols: cause NOT proven.** They were already missing at 03:19 (photo), before any Metal, so WindowServer's refused draws are
not the cause. The symbol files are in the system image; the hosted Mac showed the symbols on 13 December. The log has no "Failed to find symbol".
Idea to test: iconservicesd keeps finished icons (/Library/Caches/com.apple.iconservices.store); the ones drawn without Metal may be kept without
their symbols. Test: in macOS `notifyutil -p com.apple.iconservicesd.clearCache.immediately` (name from the program's strings, effect not verified).
164 tests ran, 160 passed, 4 skipped, 0 failed.
**Staged:** `build/root-mount-2f9yll0z`, entry fc3c5f06 (replaces 6b7d9a2c), NOT booted.
**Next:** install, boot, clear the icons, look at Settings, shut down, `python3 -I tools/read_log.py`; grep "XCM .* FAILED" (should be 0).
After that: time in m2v per draw, waits for the GPU, the crash loops (modelmanagerd 60, xprotectd 18, rapportd 8, corespotlightd 7).

## Wi-Fi and Bluetooth (2026-12-20)
**fc3c5f06 result on the Blade:** booted 16:35-16:43 (log private/boot-logs/20261220-164417.log): 0 refused draws, 0 extra passes in 3000 command
lists. Settings symbols and speed: the user has not said. Crash loops: modelmanagerd 206, xprotectd 38, rapportd 29, corespotlightd 8.
**Card:** Intel BE200: Wi-Fi 8086:272b at 5b:00.0 (port 00:1b.3), Bluetooth USB 8087:0036 on PCH port 5 (already in the port list).
**Drivers:** the owner's own from the OCUSB stick, copied with their OK to private/opencore-wireless (SHA256SUMS): AirportItlwm-Tahoe-BE200 2.4.0 and
IntelBluetoothFirmware 2.5.3, pinned in tools/wireless_kexts.py; plus Apple's IO80211Family (1566.6) and corecapture. No missing symbols.
Lilu, BlueToolFixup and IntelBTPatcher are not used. If low-energy devices fail, look at what IntelBTPatcher does (random address, LE scan commands).
**bluetoothd:** three code changes in memory after the signature check, rootprobe/darwin27/bluetooth.inc (Intel as dongle maker, no Apple chip
needed, USB instead of PCIe); gate blade-bt=0. The bytes were compared with the program in the system image.
**Wi-Fi safety:** entry/isolate.h is unchanged; the card must be idle at handoff, its driver turns DMA on later. The NVMe port stays off.
**Open risk:** macOS 27's airportd against the Tahoe-era IO80211Family and driver: never run together here. airportd may need a network service
(networksetup -createnetworkservice).
blade-log now names WindowServer, bluetoothd, airportd: the log may hold network names and addresses, never print those.
164 tests ran, 160 passed, 4 skipped, 0 failed.
**Staged:** `build/root-mount-cfziw9vu`, entry ab4e1d6d (replaces fc3c5f06; old prefix CHECKED_), NOT booted.
**Next:** install, boot, look at Wi-Fi and Bluetooth in System Settings, shut down, `python3 -I tools/read_log.py`; grep "bluetoothd .* changed".

**ab4e1d6d result on the Blade (log 20261220-170302.log):** home screen reached. Wi-Fi: the driver attached, en0 exists and airportd uses it; both scans
ended with err 22, which the driver's setSCAN_REQ returns while the radio is not running (or a scan result is being given), so the firmware start is the suspect: NOT proven,
its messages went to kprintf (no serial line here). Bluetooth: USB chosen, but BlueTool's "boot" script (Apple firmware) failed after 9 s with result 3 and
bluetoothd then never made its dongle search (that happens at the next step, OI_HCI transport init with edx=1).
**Changes:** 4th change in bluetooth.inc (the script call answers 0); kprintf/printf/IOLog of the two wireless drivers go to blade_say
(collection_probe.wireless_log); rootprobe/wireless_report.inc (USB ids, FirmwareLoaded, AirportItlwm-Diagnostic*) at bluetoothd's start and at 60/120/180 s;
read_log.py hides hardware addresses and SSIDs. build/analysis/chain.sh does build, stage, register, test.
164 tests ran, 160 passed, 4 skipped, 0 failed.
**Staged:** `build/root-mount-h2bs2e8w`, entry 7d36db6e (replaces ab4e1d6d; old prefix WIRELESS_), NOT booted.
**Next:** install, boot, wait 3 minutes, try Bluetooth and Wi-Fi, shut down, read_log.py; grep "blade-wireless", "itlwm", "IntelFirmware", "blade-bt".

**7d36db6e result on the Blade (log 20261220-171347.log):** the earlier radio suspicion was WRONG. The BE200 firmware starts, scans run and finish
(77 passive scans), and the region went from 00 to GB, which a card normally learns from nearby routers. The scan RESULTS were refused: macOS 27's Apple80211Scan asks for request 11
with 0x8e8 bytes, IO80211Family 25G342's getSCAN_RESULT answers EINVAL (22) unless it is 0x8e0. The new 8 bytes are at the end (0x8e0..0x8e7).
Bluetooth: bluetoothd now gets past BlueTool and reports power On, then restarts itself in a loop: "Reset scan in LE_Scan: STATUS 718". Next Bluetooth item
(first place to look: what IntelBTPatcher does to the LE scan commands). Not worked on, the user wants Wi-Fi first.
**Change:** collection_probe.wifi_results: getSCAN_RESULT and getCURRENT_NETWORK take 0x8e8 (tests/test_micron.py checks both).
Join (request 20): 27 sends 0x290 bytes; key 0x3c and RSN 0xd0/0xd2 are at the same places, the kernel reads found end at 0x278. NOT proven by a join.
164 tests ran, 160 passed, 4 skipped, 0 failed.
**Staged:** `build/root-mount-smnph6o_`, entry ddbd051d (replaces 7d36db6e; old prefix HEARD_), NOT booted.
**Next:** install, boot, look for networks, try to join one, shut down, read_log.py; grep "Apple80211Scan", "itlwm".

**ddbd051d result on the Blade (log 20261220-195149.log):** NETWORKS ARE LISTED (user confirmed; 0 scan failures). Joining: password box, then endless "connecting".
airportd's [ASSOC] requests time out after 120 s; the radio never started a join (no AUTH state, only scans). Whether it waits in airportd or in the kernel's Wi-Fi
family is NOT known: the family's messages did not reach our log. bluetoothd exited 14 times while the join waited; on the hosted setup the same symptom was a wait for
bluetoothd (hosted-tahoe-status, 13 Dec), so it is a suspect, unproven. __waitForJoinResult gives up after ~10 s, so it alone is not the 120 s.
**Change (diagnosis, not a fix):** IO80211Family's IOLog and CCLogStream messages -> "blade-wcl" lines (rootprobe/darwin27/wifi_log.inc, collection_probe.WIFI_LOG); formats
naming an SSID or key are written without values, CCLogStream::log (prints keys) goes nowhere. airportd's waiting threads every 15 s, 20 rounds ("blade-airportd", aU = program
side, aK = kernel side). read_log.py also hides bluetoothd's IRK/DHK/... values.
164 tests ran, 160 passed, 4 skipped, 0 failed; 1104 shouldLog and 986 message calls checked in the collection.
**Staged:** `build/root-mount-04e15sx8`, entry 7e7843a4 (replaces ddbd051d; old prefix JOIN_), NOT booted.
**Next:** install, boot, join within ~3 minutes of the home screen, wait 1 minute, shut down, read_log.py; name the aU/aK addresses (cache_symbols, llvm-nm).

**7e7843a4 result on the Blade (log 20261220-200409.log, 312 s):** CAUSE OF THE JOIN HANG SEEN. airportd's join (and stopEAPOL) sits in mach_msg inside
EAP8021X _eapolcontroller_copy_loginwindow_config / _eapolcontroller_copy_status: a question to com.apple.network.EAPOLController, a configd plug-in that 26B131 ships for
arm64e only (no Intel slice). launchd holds the service name for configd, nobody reads it. The kernel's join manager never got a request. Names: build/analysis/wifi/waits.py.
**Change:** rootprobe/darwin27/bluetooth.inc `blade_absent`: the service names EAPOLController and captivenetworksupport (same problem, used by WiFiSettingsKit) are changed
in memory in the shared cache's client libraries (.02, .03, by cdhash, after the page's signature check), so the lookup fails and the libraries answer at once. blade-absent=0 = off.
Company (802.1X) Wi-Fi and captive login pages stay unavailable. 164 tests ran, 160 passed, 4 skipped, 0 failed. No VM run; the lookup failing quickly is read from the code, not seen.
**Staged:** `build/root-mount-o3dmrmp8`, entry f9958bff (replaces 7e7843a4; old prefix ABSENT_), NOT booted. The Wi-Fi messages and airportd samples are still in.
**Next:** install, boot, join, shut down, read_log.py; look for "blade-absent ... changed", JOIN_MANAGER transitions, itlwm AUTH.

**f9958bff result on the Blade (log 20261220-201551.log, 276 s):** user: still does not join. But the EAPOLController wait is gone: the join now reaches the kernel's join manager,
which refuses it 12 times ("unable to create join request", line 822 = the length at 0x244 is over 0x25; the message names the wrong field). Cause, read from both sides' code:
27's join record (0x290) has no 4-byte "allowed auths" at 0x1fc, so later fields are 4 bytes earlier than 25G342's (0x38c) expects, and the family read 0xfc bytes past the request.
**Change:** rootprobe/darwin27/wifi_join.inc: setASSOCIATE's call to IO80211Glue::sendIOUCToWcl goes through blade_join_send (collection_probe.wifi_join), which builds the old layout
in a zeroed buffer, logs login type numbers only ("blade-join"), and wipes the copy. 164 tests ran, 160 passed, 4 skipped, 0 failed; one call changed, checked. Not run in a VM.
**Staged:** `build/root-mount-qnetxbph`, entry 90d20d32 (replaces f9958bff; old prefix LAYOUT_), NOT booted.
**Next:** install, boot, join, shut down, read_log.py; look for "blade-join answer", JOIN_MANAGER states, itlwm AUTH/ASSOC/RUN. The driver takes WPA/WPA2 personal only (no SAE in classifyLegacyAuth of the older source).

**Note 2026-12-20:** the owner's network is WPA3. The AirportItlwm-Tahoe-BE200 binary in use (not the older source in ~/xnu86-kit) has SAE: startWCLJoin accepts upper auth bits 0x1c0f
(0x1000 = SAE), ieee80211_sae_*, iwx_sae_join. So 90d20d32 is to be tried on WPA3 as it is; fall back to WPA2/WPA3 mixed mode or a WPA2 hotspot only if the log shows SAE failing.

**Wi-Fi driver changed (owner asked, OK to download given 20 December):** AirportItlwm Fix31 Debug (2.4.0_FIX31_20261109) from github.com/Ersiter/Eric-AirportItlwm release FIX31-20261109,
zip sha256 bd84262355d1947b0e3577aa86e59ddbd4d77831c1c6b2c55f0d012c98114f17 (matched GitHub), in private/eric-airportitlwm (zip/, x/); program sha256 04d64499...; Info.plist identical
to the stick's copy (06f86dbf, still in private/opencore-wireless, pinned back in tools/wireless_kexts.py to undo). The collector script in the zip was read, not run.
164 tests ran, 160 passed, 4 skipped, 0 failed; the collection holds the new driver's code and not the old one's. Join conversion (wifi_join.inc) still in.
**Staged:** `build/root-mount-y1w42gay`, entry 4e885259 (replaces 90d20d32; old prefix ERIC_), NOT booted. Owner's network: WPA3.

**4e885259 result on the Blade (log 20261220-210409.log, 581 s):** the join record is ACCEPTED now (WCLJoinRequest: lowerAuth OPEN, upperAuth WPA3_SAE, key CIPHER_PWD). Next refusal:
"WCLJoinCandidateSelector No candidate matching request found", allow_auth=0x0. IO80211BSSBeacon::isOnRSNNetwork with SAE and no allow list (bit 30) wants a WPA3-only network
(security & 0x48080 == 0x40000); 27 sends no allow list (it picks one auth). The owner's router is "WPA3", likely WPA2/WPA3 mixed.
**Change:** wifi_join.inc sets allowed auths 0x40000100 (list valid + SAE) for SAE requests. 164 tests ran, 160 passed, 4 skipped, 0 failed.
**Staged:** `build/root-mount-_jhh88o_`, entry e6f32b2d (replaces 4e885259; old prefix ALLOW_), NOT booted.

**MILESTONE 2026-12-20: WI-FI WORKS in native macOS 27 on the Blade (owner confirmed), e6f32b2d (`build/root-mount-_jhh88o_`), WPA3 network, Eric-AirportItlwm Fix31 Debug.**
The chain of fixes: scan result size 0x8e8 (collection_probe.wifi_results), EAPOLController/CaptiveNetworkSupport names made unfindable (bluetooth.inc blade_absent),
join record converted to the 25G342 layout with the allowed-auth list set for WPA3 (wifi_join.inc). Not yet checked: captive login pages (off by design), company 802.1X (off).
**Next:** Bluetooth (bluetoothd restart loop, LE scan status 718), then System Settings symbols, then speed. Diagnostics still on (Wi-Fi messages, airportd sampler, Debug driver).

## 20 December: speed (owner: pointer feels 240 Hz, dragging a window feels 30 fps; Bluetooth and company Wi-Fi skipped)
**From log 20261220-210409.log:** GPU busy 5-9% (e.g. 929 ms in 10 s, 1000 MHz). The pipe's 5 s reports: at most ~180 pictures handed in (~36 a
second), while dragging 25-75 (5-15 a second), "from one shown to the next handed in" avg 21-30 ms: WindowServer's own time per picture, not the GPU,
not the copy (0.8 ms). Background all session: modelmanagerd killed for memory (jetsam, reason 1/7) every ~1.3 s, each with a ReportCrashService,
331 times; xprotectd and rapportd killed by code signing (reason 3/1) every ~10 s; bluetoothd's loop wrote 68,530 log lines (about 120 a second).
An earlier boot without our Bluetooth changes (170302): bluetoothd exited once, 1284 lines.
**Change:** blade-skip=modelmanagerd,xprotectd,rapportd (log_env.inc blade_skip_wanted, exec answers EPERM; launchd retries later);
blade-bt=0 (Bluetooth left alone, it was skipped by the owner); blade-log=WindowServer only; airportd sampler only with blade-airportd=1;
blade-watch=1 (WindowServer sampled one second in four, costs a little).
164 tests ran, 160 passed, 4 skipped, 0 failed.
**Staged:** `build/root-mount-izkusv8e`, entry a986a24b (replaces e6f32b2d; old prefix LIGHT_), NOT booted.
**Next:** install, boot, drag windows for a minute, shut down, read_log.py; `python3 -I tools/watch_profile.py LOG BUILD FIRST LAST` for WindowServer's time.

## 20 December: Surface Laptop Studio (2021) port requested
Owner wants macOS 27 on a Surface Laptop Studio (2021, i7-11370H class, Iris Xe): installer as a macOS app on the Blade that downloads
UniversalMac_27.2.1_26B131_Restore.ipsw from Apple (owner approved) and makes a bootable USB stick; the stick installs to the Surface's internal disk
beside Windows (owner's choice; plan: stick-only boot first, internal disk after it works). Apple's Intel Recovery has no macOS 27.
Known differences: keyboard/trackpad through the Surface Aggregator (no VoodooI2C), Iris Xe instead of UHD, Wi-Fi card unknown, BitLocker likely.
**Step 1:** tools/surface_survey.ps1 (read only, Windows) -> surface-survey.txt. Not run yet.
**Stick:** at the owner's request the 64 GB Samsung FIT (was "TAHOE", their OpenCore Tahoe recovery stick) was erased on 20 December 22:03
after a verified backup (93 files, 1.1 GB: private/tahoe-stick-backup-20261220, checksums in private/tahoe-stick-backup-20261220.sha256). Now GPT + one
FAT32 partition "BLADE" with blade-surface/surface_survey.ps1 and README.txt. To restore the old stick: format FAT32, copy the backup folder back.
**Correction (owner, 22:05):** the Surface runs macOS 26 (not Windows). New read-only checker for it: tools/surface_survey_mac.sh (OpenCore version,
boot-args, non-Apple kexts, PCI ids, input devices, disks). The Mac app can then run on the Surface's own macOS 26 and reuse its working kexts.

## 21 December: Surface Laptop Studio survey read (private/surface/surface-survey.txt; kexts in private/surface/EFI, settings files NOT copied)
macOS 26.7.4 (25G429) on OpenCore 1.0.8, SMBIOS MacBookPro16,2, i7-11370H, 16 GB, Iris Xe 8086:9A49 (Blade: 9A60), panel 2400x1600 at 120 Hz (Blade
flip code assumes 2560x1440), Wi-Fi Intel 8086:2723 (AX200 family) on ForbiddenItlwm 0.8.0 (AirportItlwm 2.4.0 also in EFI), Bluetooth off.
Keyboard + touchpad: Surface Aggregator over UART (UA00) via BigSurface 1.1.1 + VoodooSerial + VoodooInput (no Lilu needed); touch screen:
owner's own SurfaceTHC 0.5.0 (THC0 8086:A0D0). Also WhateverXe/AppleALC/VirtualSMC/NVMeFix (Lilu). NVMe: WD 15b7:5015, 2 TB: EFI, APFS container
disk1 "Storage" 1 TB EMPTY (745 KB), APFS container disk2 macOS 26 (32 GB used). No FileVault.
Plan proposed: 1) Surface kernel build, booted from the Micron carried to the Surface (no write to the Surface); 2) Mac app on the Surface's
macOS 26 + install into the empty Storage container (needs owner OK for that container).
**21 December, Surface step 1 (no Surface write, no Micron change):** efi/surface_check.c -> build/surface/SURFACE-CHECK.EFI (28 KB, builds -Werror;
NOT rehearsed in OVMF: no VM without the owner's OK). Read only: CPU signature and clock leaves 0x15/0x16 (the kernel's 0003 patch accepts only model
0x8D with ratio 120/2; the Surface's i7-11370H is model 0x8C), the low range [1 MiB, 0x8e03000) the loader needs, every PCI device with address
(for a Surface isolation table: its WD NVMe must be detached like the Blade's Arch disk), screen, ACPI tables, start-up USB controller. Writes only
\SURFACE-CHECK.TXT on the stick. Put on the BLADE stick as \EFI\BOOT\BOOTX64.EFI; the owner's OpenCore copy on the stick moved to
/surface-opencore-copy (unchanged). Owner wants, later, the Surface's 2 TB disk wiped for macOS 27 (ask again before: it removes macOS 26 + OpenCore).
**21 December 00:47, photo private? (owner's Downloads/20261221_004736.jpg):** the owner started the MICRON (ESP 3DCBF6D9) on the Surface, not the
stick. The Blade entry ran and refused safely: "Staged, Blade CPU or ART profile mismatch", XNU not started. Learned: screen 2400x1600 GOP format 1;
195 map descriptors, 15917 MiB free; range [0x100000, 0x8E03000) FREE at snapshot (same as the Blade); ACPI present; started from
PciRoot/Pci(0xD,0x0)/USB(0x1,0x0) = Thunderbolt xHCI 0:d.0 (address 0x68, the Blade's start-up controller is at 0x68 too); 8 processors.
Still needed from the stick's SURFACE-CHECK: CPU leaves, the PCI list with addresses.
**21 December, owner's choice for the Surface:** NOT on the Micron (leave it untouched). A Recovery-style USB on the 64 GB BLADE stick (owner chose it over a
128 GB drive: needs the macOS 27 system, 29 GB used, rebuilt in a container under 64 GB). Owner wants Recovery to download macOS like a real Mac.
Facts given: Apple's servers do not offer macOS 27 to Intel Macs; turning Apple's UniversalMac IPSW into the Intel system needs this whole Linux
pipeline (hao runtime, group image, kernel collection). Proposed instead: the stick carries the ready system and "Install macOS 27" copies it to the
internal disk (download later, if ever). Surface facts so far: CPU 0x806c1 ART 2/172 @38.4 MHz; isolation targets NVMe 0x100 15b7:5015, port 0x30
8086:9a09, PCH xHCI 0xa0 a0ed, THC 0x86 a0d0; boot xHCI 0x68 9a13; Eric AirportItlwm matches 0x2723; BigSurface-SLS1 + VoodooSerial (a0a8) + SurfaceTHC 0.5.0
(a0d0); VoodooI2C would also match a0e8 (drop that personality for the Surface); OpenCore adds SSDT-SLS/RHUB/RTC0 (fake EC/USBX/PNLF, RHUB off, RTC0).

## 21 December: FIRST SURFACE KERNEL BUILT (not booted; not staged anywhere; Micron untouched)
`python3 tools/root_mount.py build/system-26B131-group-5moi1w0g/disk.img --laptop --launchd --desktop --surface` -> `build/surface-mount-iukvziri`
(collection c97d31f5…, APFS-ENTRY 7c90368f…). Surface-only pieces, all behind BLADE_SURFACE or --surface so every Blade build is byte-identical:
patches/0005-surface-tigerlake-up3.patch (0003 + model 0x8C with ART 2/172, via blade_cpu.archive(surface=True) -> build/surface-cpu);
efi/art.h Surface profile; entry/isolate.h Surface table (NVMe 0x100, root port 0x30, PCH xHCI 0xa0, touch 0x86; GPU 0x10);
efi/collection_entry.h boot xHCI 8086:9A13; rootprobe/blade_usb.inc Surface port lists (9A13 1-5, A0ED 1-10 + 13-16, guessed: not verified);
tools/surface_kexts.py (BigSurface 1.1.1 + VoodooSerial + BigSurfaceHIDDriver + its VoodooInput 1.1.4, SurfaceTHC 0.5.0; no VoodooI2C);
tools/surface_stage.py (stick layout: ESP 512 MiB, root 57 GiB, partition 7AEC3B2B…). Graphics: no BladeGPU match (9A49), so software drawing.
Not done: OpenCore's SSDT-SLS/RTC0/RHUB are not injected (fake EC, USBX, PNLF, RTC0); the container is still 100 GB (must shrink to 57 GiB);
the Recovery-style installer; Wi-Fi download (owner requires it).
164 tests ran, 160 passed, 4 skipped (earlier runs had one known timing race in test_copy_readback: O_DIRECT read after a buffered write).
**21 December, owner's final Surface design:** the USB stick holds the kernel, loader and installer and works as the boot menu (like OpenCore);
Recovery = Apple's genuine macOS 26 Recovery started by the owner's OpenCore from the stick; "Install macOS 27" downloads Apple's macOS 27 over
Wi-Fi and installs to the 2 TB drive (erases it: ask first); after the first macOS 27 start from the stick, the loader files are copied onto the
internal drive's EFI so it starts without the stick. Needed: NVMe driver in the Surface collection and NO NVMe isolation once the root is internal;
a macOS-native port of the image pipeline (IPSW + hao runtime -> Intel macOS 27) runnable in Recovery (no Python there).
Proposed first proof (before the long installer work): copy the ready macOS 27 container into the empty 1 TB "Storage" partition (owner allowed
its use 21 Dec) and start it from the stick.

## 21 December 01:30: SURFACE RECOVERY STICK WRITTEN (not booted yet)
`tools/root_mount.py ... --laptop --launchd --desktop --surface --recovery` -> build/surface-mount-9gc344vl (collection f8b5e244…), then
`tools/surface_write.py --write` (stage in build/surface-stage, entry b9ab613b…, ESP 4549ff68…): the 64 GB Samsung FIT (090c:1000) now has
GPT 1 BLADE-EFI FAT32 1 GiB (EFI/BOOT/BOOTX64.EFI + EFI/BLADE27/FLAT.BIN), 2 Recovery HFS+ = Apple BaseSystem 25G83 (from the TAHOE stick's
BaseSystem.dmg, qemu-img convert), 3 BLADE-DATA FAT32. Readback of GPT, ESP and Recovery matched.
Recovery build: BLADE_RECOVERY (guard accepts USB 090c:1000 and the HFS+ partition as root media; vfs_mountroot tries hfs; loader checks the HFS+
header; boot log to /blade-boot.log on the Recovery partition if writable; 27-only Wi-Fi rewrites left out of the collection), loader may start
from the Thunderbolt xHCI (0x68, 9A13) or the PCH xHCI (0xa0, A0ED, then not isolated but stopped as the boot controller). Args include -v.
164 tests ran, 160 passed, 4 skipped. Not done: SSDTs from OpenCore, USB port numbers unverified, the installer itself.
**Next:** owner boots the Surface from the stick (Volume Down + Power), photographs where it stops.
**01:30 boot (photo Downloads/20261221_012958.jpg):** "Verified collection and boot arguments ready" (Surface clock profile and HFS+ Recovery
check pass), then "blocked by an unknown bus master, storage or boot USB": the stick was on the PCH xHCI (Pci 0x14, port 4), so the Thunderbolt
xHCI 0:d.0 stayed an unlisted bus master. Fixed: it is now a Surface isolation target too; whichever controller the drive is on is skipped
(iso_skip) and stopped as the boot controller. Stick rewritten (loader only changed), readback matched. 164 tests ran, 160 passed, 4 skipped.
**01:40 boot (photo 20261221_014016.jpg):** countdown passed, "Preparing hardware and XNU handoff", then "isolation refused by touch controller
0:10.6" (its firmware driver stays bound after DisconnectController); everything was restored. Fixed: new ISO_QUIESCE action for it (try to detach,
bus mastering off regardless). Stick rewritten, readback matched; 164 tests ran, 160 passed, 4 skipped.
**01:54 boot (photo 20261221_015426.jpg):** froze silently after "Preparing hardware and XNU handoff" (no cancel line). Unknown which step:
isolation (touch controller with bus mastering off under a live firmware driver is a suspect), boot USB stop, ExitBootServices, or early kernel
(XNU's early marker goes to serial only). Stick rewritten with Surface-only progress lines (each isolation target, boot USB controller, leaving
firmware) and a green bar painted on the framebuffer after ExitBootServices, just before the jump into the kernel. 164 tests ran, 160 passed, 4 skipped.
**02:0x boot (owner):** GREEN BAR SEEN: the loader isolated everything, left the firmware and jumped into the kernel; the kernel then stops before
its first console text. Clock data (ARTFrequency 38.4 MHz, patch 0005 for model 0x8C 2/172), screen address (0x4000000000, same as the Blade)
and the reserved range all check out. New Surface-only diagnostic kernel surface-mount-vvpf02eb: rootprobe/surface_marks.c wraps
kernel_debug_string_early (each early step's name written on the screen, 8x16 console font at 2x, numbered) and panic (red bar + message),
through PML4 slot 492 of IdlePML4 with uncached 2 MiB pages; the originals are renamed in copies of kdebug.o/debug.o (llvm-objcopy), Blade
builds unchanged. Stick rewritten, readback matched; 164 tests ran, 160 passed, 4 skipped.
**02:04 boot (photo 20261221_020446.jpg):** all isolation steps listed, boot USB stopped, green bar, then NO kernel step text: the stop is before
i386_init's first kernel_debug_string_early (inside vstart, pal_i386_init, tsc_init or rtclock_early_init). New diagnostic kernel
surface-mount-344lkedd also wraps PE_init_platform (captures the boot args), serial_init, pal_i386_init, tsc_init, rtclock_early_init,
cpu_data_alloc, cpu_desc_init/load, cpu_syscall_init (yellow line before, green "done" after; renamed in copies of their objects and inside
intel-acpi.a); drawing also works on the boot page tables when they lie inside the kernel image. Stick rewritten; 164 tests ran, 160 passed, 4 skipped.
**02:1x boot:** still only the green bar. Found: (1) my marks refused to draw on XNU's BootPML4 (it is in __HIB below kaddr) and before
PE_init_platform (no boot args yet): fixed (any root below 4 GiB; Surface GOP constants as fallback). (2) XNU's early exception handler
vstart_trap_handler is a bare hlt, so any fault before the master IDT freezes silently. Surface builds now replace it (renamed in locore.o):
red bar + RAX/RCX/RDX, trap frame, CR2, bytes at the faulting RIP. Owner's Surface OpenCore config (TAHOE backup, PlatformInfo not read):
Cpuid1Data 0x000A0655 (Comet Lake spoof), ProvideCurrentCpuInfo, AppleXcpmCfgLock + AppleXcpmExtraMsrs (locked MSRs), DisableIoMapper,
boot-args -v keepsyms=1 debug=0x100, csr 0x803. Kernel surface-mount-sz9zpuam on the stick; 164 tests ran, 160 passed, 4 skipped.
**02:3x boot:** screen marks work: "1 serial_init" (yellow) and nothing after. XNU probes fixed UART MMIO addresses (0xFE036000, 0xFE034000,
0xFE410000) in vstart before PE_init_platform, so boot-args (mmio_uart=0) cannot reach it (PE_state.bootArgs is still NULL then). The Surface
build's serial_init now returns 0 without probing (no serial console). Kernel surface-mount-qo_qc9yy on the stick; 164 tests ran, 160 passed, 4 skipped.
**Desk checks while waiting for the next Surface boot (no device touched):** Blade GPU code matches only 8086:9A60, so it stays off the Surface's
9A49 (plain firmware framebuffer). The 27-only changes are harmless for Apple's 26 Recovery: the sandbox rewrite only touches profiles with
27's operation count, the policy hook only one call, BLADE_VOLUME_GROUP only feeds kern.bootuuid, the boot log quietly does nothing when its
file cannot be opened on the read-only HFS+ root. BaseSystem 25G83 sets up its own writable area: launchd's built-in BaseSystem boot tasks run
mount -P 1, /usr/libexec/rc.temporaryDataVolume ("restore-datapartition", the Data volume that /private points into) and /etc/rc.cdrom.
**02:5x boot:** "1 serial_init skipped (no serial port)" and nothing more: the stop moved past the UART probe, to before the PE_init_platform
wrapper's first line. The collection is MH_FILESET without LC_DYLD_CHAINED_FIXUPS, so kernel_collection_slide returns at once. New kernel
surface-mount-xowqxkzt: a Surface-only copy of i386_init.c (10 blade_mark() calls, light blue) around vstart's steps (slide check, PE_set_kc_header,
kernel_collection_slide, adjust_mh_addrs, PE_init_platform, Idle_PTs_init, cpu_data_alloc), replacing i386_init.o in intel-acpi.a. Stick rewritten;
164 tests ran, 160 passed, 4 skipped. Owner asked for the debug text on the stick: not possible this early (no USB driver, controllers stopped);
later stages will log to BLADE-DATA.
**03:0x boot:** "1 vstart: serial" only; the serial_init wrapper's line right after it never appeared. In every run only ONE line has ever
shown, so the second draw may be what fails (or the kernel stops right after the first line, wherever it is). Kernel surface-mount-vf2jstke:
blade_mark draws twice ("(again)"), and a refusal in blade_screen is shown as [code] on the next drawn line (2 bad video data, 3 unknown CR3
root, 4 slot 492 taken by someone else, 5 window too big). Stick (now /dev/sda, found by model and USB ID) rewritten; 164 tests ran, 160 passed, 4 skipped.
**03:1x boot:** only "1 vstart: serial", no "(again)": the second draw never shows, so the drawing code is at fault (the kernel may be further).
Suspects: uncached (PCD|PWT) 2 MiB window on the GOP aperture far too slow, or the stack protector epilogue. Kernel surface-mount-4jfzjg65:
write-back window + wbinvd after each line and each red bar, -fno-stack-protector for surface_marks.c, a 10x10 square per blade_write call at
the right of the top bar (drawn first). Stick rewritten; 164 tests ran, 160 passed, 4 skipped.
**03:2x boot:** same single line with the write-back window. Kernel surface-mount-xl2rfygz prints the TSC time of each line's ~27,000
background writes ("clear ms N") on that line, to tell a very slow framebuffer from a dead machine. Stick rewritten; 164 tests ran, 160 passed, 4 skipped.
**03:4x boot:** "1 vstart: serial clear ms 3", one square, frozen: the framebuffer is fast (27,000 writes in 3 ms), so either the CPU stops
right after the first draw or the panel freezes (panel self refresh suspected). Kernel surface-mount-0kwfqxub: the first line also shows
SRD_CTL A (0x60800), PSR2_CTL A (0x60900) and DC_STATE_EN (0x45504) read from 00:02.0 BAR0 (found by port-I/O config reads, mapped
uncached read-only use), then animates 100 yellow squares at 20 ms each inside the same call. Stick rewritten; 164 tests ran, 160 passed, 4 skipped.
**10:2x boot:** all 100 animation squares drew (CPU + screen fine for 2 s inside the first call); SRD_CTL 00100001, PSR2_CTL 00004811
(both enable bits clear: no PSR), DC_STATE_EN 0. CAUSE FOUND: after the first use the CPU sets Accessed in our PML4 slot entry, so every later
blade_screen saw root[SLOT] != mine and refused (code 4) silently: only the first line could ever draw; the kernel may have run far past it.
Kernel surface-mount-plkytb2w compares with A/D masked; animation removed. Stick rewritten; 164 tests ran, 160 passed, 4 skipped.
**10:35 boot (plkytb2w): BIG STEP.** 23 lines: serial skip, the whole slide, PE_init_platform(FALSE) done, Idle_PTs_init, then
PANIC "Unsupported CPU" (cpuid.c:964, cpuid_set_cpufamily gave UNKNOWN) even though build/surface-cpu has patch 0005 (0x8C needs ART 2/172).
Kernel surface-mount-tuhpqh5t: the panic screen adds raw CPUID 0 eax, 1 eax, 0x15 a/b/c, MSR 0x1a0 (limit-CPUID bit 22) and XNU's
cpuid_info() max_basic/family/model/denominator/numerator/cpufamily. 164 tests ran, 160 passed, 4 skipped. Stick written on the third try (the first two timed out at the disk permission prompt).
**11:13 boot (tuhpqh5t):** the panic screen looped (PANIC / Unsupported CPU over and over): the diagnostic's cpuid_info() reruns
cpuid_set_info on first use, which panics again. Kernel surface-mount-iosvdg62: raw CPUID only (leaf 0 max + vendor, leaf 1 signature,
leaf 0x15, leaf 0x16, MSR 0x1a0), and a second panic halts instead of recursing. 164 tests ran, 160 passed, 4 skipped. Stick written and read back (slow, ~25 min).
**11:43 boot (iosvdg62):** raw CPU values: max leaf 0x1b, signature 806c1 (model 0x8C), leaf 0x15 = 2/0xac(172)/38.4 MHz, MSR 0x1a0 =
0x850089 (no CPUID limit), GenuineIntel, leaf 0x16 3300/4800/100 MHz: exactly what patch 0005 expects. REAL CAUSE: acpi_archive() put
kernel_flags' rebuilt cpuid.o (compiled from build/blade-cpu/cpuid.c = Blade-only patch 0003) over the Surface one, so the Surface kernel
never had the 0x8C case. Fixed in tools/root_mount.py: Surface builds compile build/surface-cpu/cpuid.c with the same kernel_flags command
(+APPLE +NO_SSE), check the same symbols/allocator records and the 172 compare, and link that. Kernel surface-mount-h21x2tgq.
tools/surface_write.py --write --boot-only: checks the GPT, restores any changed Recovery 4 KiB blocks, writes only changed 1 MiB ESP blocks,
reads back; ~50 s instead of ~25 min. Found the stick's HFS+ Recovery modified 2026-12-21 11:41:04 (78 files, 15 folders: a running macOS
indexed it); restored 66 blocks, Recovery sha256 4467ac83... again. 164 tests ran, 160 passed, 4 skipped.
**11:58 boot (h21x2tgq): RECOVERY ROOT MOUNTED ON THE SURFACE.** Past the CPU check: all CPUs started, USB up (stick at 5 Gbps, camera,
Intel Bluetooth enumerated), boot-uuid-media disk0s2 (Recovery), "hfs: mounted macOS Base System on device root_device", then our own
checkpoint panicked "root is not read-only APFS" (mount_checkpoint.inc only knew APFS). Fixed: root_mount.py declares blade_root_type
("hfs" for --recovery, else "apfs"); the panic names the type found. Kernel surface-mount-q75xaltm; 164 tests ran, 160 passed, 4 skipped;
stick updated with --boot-only (69 MiB changed; Recovery untouched by that boot).
**12:04 boot (q75xaltm): LAUNCHD RUNS APPLE'S RECOVERY ON THE SURFACE.** Root check passed (hfs); launchd (Mac OS version 25G83) ran its boot
tasks (mount-phase-1, data-protection, detect-installed-roots, select-boot-mode, commit-boot-mode, auto-pivot-root, allow-non-platform-code)
then "restore-datapartition" (/usr/libexec/rc.temporaryDataVolume, RequireSuccess) exited 71 -> launchd panic. The script (read from the
image) mounts tmpfs at /System/Volumes/Data (bs_data_size, default 2560 MB) and /Volumes; our collection had no tmpfs.kext (only names in
BOOT_PROVIDERS/DESKTOP_PROVIDERS are taken). Fixed: --recovery adds 'tmpfs' to the providers. Kernel surface-mount-v1h4yk2b (tmpfs in the
collection); 164 tests ran, 160 passed, 4 skipped; stick updated with --boot-only.
**12:11 boot (v1h4yk2b): restore-datapartition PASSED (tmpfs).** launchd now starts services; com.apple.notifyd exits with exit(1) after
30-70 ms, respawned every 10 s (throttle), nothing else visible. blade_say lines on the laptop only go to a buffer for boot_log.inc, which
cannot write on the read-only Recovery root. New boot-arg blade-console=1 (threads.c) also printf()s them; Recovery args add
blade-console=1 blade-trace=notifyd blade-log=notifyd. Kernel surface-mount-pv705sxh; 164 tests ran, 160 passed, 4 skipped; stick updated (--boot-only).
**12:15 boot (pv705sxh), video:** blade-console works. notifyd reads its profile (com.apple.notifyd.sb, system.sb, dyld-support.sb) then
"sandbox initialization failed: Invalid argument", exit 1. Cause: the 25G342 Sandbox kext's profile_init refuses any operation count but
200 (byte 4) with EINVAL; Apple's 25G83 Recovery compiles 198. Name tables compared (25G342 kext 206 names, Recovery's kext 204): 25G342
added qtn-exec, qtn-exec-no-quarantine as operations 150, 151; nothing else. Recovery's own profile_init (found in the image) puts nodes at
roundup8(ops+396); ours at roundup8(ops)+400: same place or 8 bytes later. New: sandbox_layout_recovery (198->200, insert at 150) and
sandbox_profile_grow_plan/grow (rootprobe/darwin27/sandbox_profile.h); x27_profile_init grows in place or into a new 'sbox' smalloc-format
buffer (IOMallocData, tag 0x73626f78 + size header) and frees the old one (the profile owns its buffer from profile_init on; uninit frees
it by its header). New entries 150/151 take the profile's default entry; message-filter numbers >= 150 move up by 2; MIG bitmaps unchanged.
Host test tests/sandbox_grow.c (all 8 alignments, refusal, pass-through) in tests/test_sandbox.py. Kernel surface-mount-gg6b20fv;
165 tests ran, 161 passed, 4 skipped; stick updated (--boot-only).
**12:28 boot (gg6b20fv), video: SANDBOX FIX WORKS.** notifyd stays up; dozens of Recovery services start (diskarbitrationd, syslogd,
opendirectoryd, securityd, coreservicesd, recoveryosd, WindowServer...). Then: securityd aborts (SIGABRT, no reason text) 4 times in a row;
recoveryosd "Failed to establish login.keychain with OSStatus -50", then runs /sbin/reboot itself ("System shutdown initiated by:
reboot<-recoveryosd"): an orderly restart. Also seen, not fatal: mount_recursive (CDIS) "Failed to mount enclosing file system ... logarc
device, no device info" (no parent Recovery volume: we boot BaseSystem from a partition), pmset autorestart -1, logd never registered
("failed lookup com.apple.logd: No such process"), several mach-lookups denied "Sandbox restriction" (coreservicesd -> diskarbitrationd,
osanalyticshelper -> opendirectoryd): to check whether 25G83 vs 25G342 filter numbering also differs (the kext has no filter names).
Stick args now trace securityd (blade-trace=securityd blade-log=securityd,recoveryosd); stick updated (--boot-only, 2 MiB).
**12:36 boot, video (14 s):** only the shutdown itself was filmed; the securityd trace had scrolled away. recoveryosd honours
ROS_SLEEP_ON_FAILURE (RecoveryOS.framework, source unknown). Instead, kernel surface-mount-gzmmgmhr: with blade-console=1 the shutdown hook
(power_off.inc) skips the forced-power-off timers, prints the last ~6000 bytes of blade_say lines (threads.c blade_log_tail) after all
programs ended, and stays on instead of restarting (hold the power button). Blade builds unchanged (no blade-console). 165 tests ran,
161 passed, 4 skipped; stick updated (--boot-only).
**12:44 boot (gzmmgmhr): HOLD WORKS** (screen kept, no restart), but the tail was all shutdown kills (signal 9/15). Seen: locationd and
wifiFirmwareLoader exit status 1. Kernel surface-mount-i8fh5hky: blade_say also keeps a 16 KB "notable" ring (trace, log, crash, why,
and exits other than clean or killed by 9/15); the held screen prints its last 6000 bytes. 165 tests ran, 161 passed, 4 skipped; stick updated.
**12:52 boot (i8fh5hky): securityd's own reason is visible.** It enters its sandbox (converted rules accepted), logs "starting in
installmode", then aborts: "terminating due to uncaught exception of type Security::UnixError: UNIX error exception: 22" (a system call
answered EINVAL). Then recoveryosd: login.keychain -50, reboot. The file-call trace does not show the failing call. Kernel
surface-mount-xzlumn8m: trace.inc also reports every other failing unix call of a traced program (number, error, three args).
165 tests ran, 161 passed, 4 skipped. Stick updated 12:5x (--boot-only, 67 MiB).
**12:59 boot (xzlumn8m):** every failing unix call of securityd shown: none returns 22 (only csrctl 483 EPERM, ioctl 54 EACCES on
dtracehelper, 286 ESRCH, __mac_syscall 381 ENOENT, misc ENOENT). So EINVAL comes from a call finishing through unix_syscall_return
(waiting calls: psynch etc.) or from securityd itself. Kernel surface-mount-45ymdvof: blade_trace also on the 64-bit
unix_syscall_return path; crash frames print as "blade-crash-frames ... region <start of the region holding the first non-cache
frame>" and are kept in the notable ring. 165 tests ran, 161 passed, 4 skipped; stick updated.
**13:08 boot (45ymdvof), video: CAUSE LOCATED.** blade-crash-frames region 0x1061b5000; securityd x86_64 slice (Recovery 25G83, copied
to build/analysis only) at file 0x1000162d4 does `UnixError::throwMe(22)` when IORegisterForSystemPower (stub 0x100069818) returns 0,
right after mach_port_move_member: securityd's PowerWatcher cannot open the power manager. IORegisterForSystemPower = registry path
IOPower:/IOPowerConnection/IOPMrootDomain, IOServiceOpen (RootDomainUserClient), interest notification (no unix calls, so the trace saw
nothing). securityd.sb allows iokit-open of RootDomainUserClient, so suspects: the 25G83 -> 25G342 filter numbering (never compared;
the error-159 denials fit too) or the open itself. Kernel surface-mount-wq4r1sdw: security/mac_iokit.c reports every refused
iokit-open / iokit-open-service as "blade-deny <proc> <check> type <n> error <e>" (notable ring). 165 tests ran, 161 passed, 4
skipped; stick updated.
**13:14 boot (wq4r1sdw): CONFIRMED "blade-deny securityd iokit-open-service type 0 error 1".** The 25G342 kext checks
iokit-open-service as operation 66 (hook_iokit_check_open_service: cred_sb_evaluate 0x42; user-client open 0x41), and the
Recovery's tables have it at 67. The earlier note "nothing else differs" was WRONG: 25G342 also moved qtn-user from 60 to 152 (next
to the new qtn-exec pair), so Recovery ops 61-152 are one lower in 25G342 (138 names move). sandbox_table.h now holds both
directions by name (sandbox_recovery_to_donor, 204 names; sandbox_recovery_from_donor, 200 ops, qtn-exec pair = default entry);
sandbox_profile.h uses op_map/op_source when set (entries copied aside first, message-filter numbers by name). tests/sandbox_grow.c
checks the named moves. tests/test_micron.py test_copy_readback flaked once (wrote 'x' over a random byte that could already be 'x');
now flips the byte. Kernel surface-mount-n44jubvm; 165 tests ran, 161 passed, 4 skipped; stick updated (second try, UDisks timeout).
**13:3x boot (n44jubvm): APPLE LOGO on the Surface** (owner report): the text console gave way to graphics, so securityd no longer
stops Recovery and recoveryosd went on to the WindowServer step. Waiting to hear whether it moves on (language chooser) or stays.
**Same boot: APPLE'S RECOVERY RUNS ON THE SURFACE with our kernel** (owner 2026-12-21): keyboard, mouse AND built-in trackpad
work in it. Next: owner looks (no changes) at Disk Utility (is the 2 TB WD drive listed?) and the Wi-Fi menu.
Same boot: Wi-Fi CONNECTED in Recovery on the Surface (owner). Disk Utility answer pending.
Owner: Surface trackpad moves but its force (haptic, no physical button) click does not register in Recovery. Our stick uses
BigSurface-SLS1 1.1.1 (from private/surface/EFI; that copy also holds BigSurface 1.1.0 with VoodooGPIO); both default to tap-to-click
(Clicking 1, FirstClickThreshold 1, ForceSuppressed). The copy has no config.plist (owner's config on the BLADE stick: not opened),
so which BigSurface macOS 26 loads, and its boot-args, are unknown. Asked owner whether pressing clicks in their macOS 26 and whether
tapping clicks in Recovery.
Owner asked to look at the config: read private/tahoe-stick-backup-20261220/EFI/OC/config.plist (old TAHOE stick, 12-20 16:17;
PlatformInfo NOT read). Enabled: Lilu, AMFIAnchor(+Injector), VirtualSMC, NVMeFix, BigSurface-SLS1 (+VoodooGPIO, VoodooSerial,
VoodooInput, BigSurfaceHIDDriver), AirportItlwm, XHCI-unsupported; off: WhateverXe, AppleALC, Bluetooth kexts, USBToolBox. boot-args
"-v keepsyms=1 debug=0x100"; no kernel patches; no trackpad settings. iGPU framebuffer-patch-enable + stolenmem; dGPU (1D.0) disabled.
So macOS 26 uses the same trackpad driver as our stick (VoodooGPIO is listed but not inside our copy of BigSurface-SLS1).
Same boot: Disk Utility in Recovery lists the Surface's internal 2 TB drive (owner). Recovery on the Surface: input, Wi-Fi, disk all OK. Next: choose install target (ask owner).
**Surface install of macOS 27 (owner chose 2026-12-21: ERASE THE WHOLE 2 TB DRIVE; transfer over Wi-Fi from this laptop).**
Recovery 26's "Reinstall macOS Tahoe" would install 26: not used. New: tools/surface_install.py prepare (packs the Micron's 26B131
container, disk.img at sector 133120, 107162370048 bytes padded to 25550 x 4 MiB, into build/surface-install/system.tar.gz with
gzip -1, sha256 in manifest.json) and serve (HTTP on the LAN address port 8027, only /install27.sh and /system.tar.gz, stops when the
Surface reports /done). tools/surface_install27.sh runs in Recovery's Terminal: one internal PCI-Express SSD > 1.5 TB, server
reachable, shows diskutil list, needs "ERASE"; then partitionDisk 1 GPT "Free Space" (EFI s1) + addPartition s1 %Apple_APFS%
%noformat% 100 GiB (forms from Recovery diskutil's own help), curl | tar -xOzf | dd bs=4m, read back + sha256 (Recovery has curl,
tar/bsdtar, dd, diskutil, sha256; no gzip/python), reports partition offset and UUID. Rehearsed on Linux with stub tools (good
copy, refusal, bad copy). Container grows into the free space later. Next: Surface 27 boot build for the internal partition, account.
**Changed the same day (owner): no second laptop at install time; everything on the stick** (owner: the project is meant to be shared).
tools/surface_install.py is now prepare + stick: BLADE-DATA (FAT32) gets blade27/system.tar.gz.NNN pieces of 3900 MiB, manifest.json
and install27.sh, read back after a fresh mount. install27.sh (run `sh /Volumes/BLADE-DATA/blade27/install27.sh` in Recovery's
Terminal) checks all pieces are there before touching any disk, then the same disk checks, ERASE, layout, cat | tar -xOzf | dd,
read-back sha256, and writes blade27/result.txt (partition offset, UUID). Network serving removed. Rehearsed again with stubs (good
copy, missing piece stops before any diskutil call). For sharing, the pack must later come from the user's own Apple download
(stick maker + IPSW -> Intel 27 pipeline): not done; today it is made from the private image.
**Owner: "what is the point of Recovery if I must type in Terminal?"** So, like a real Mac: Recovery's main window gets an "Install
macOS 27" button. Its button list is one plist in the BaseSystem, stored once and uncompressed; surface_write.recovery_button()
swaps its first entry (Restore from Time Machine, 439 bytes) for Install macOS 27 (BundlePath /Volumes/BLADE-DATA/blade27/Install
macOS 27.app, same length, space-padded), so no file or volume structure changes; stage() writes build/surface-stage/recovery.raw
(Apple's partition + that change) and the writer now checks/repairs the stick against it. The button opens tools/surface_installer/
main.m (AppKit, built with mac-clang against MacOSX26.1.sdk, -Werror, ad-hoc signed; surface_install.py app): shows the drive
(install27.sh --check), ERASE field, Erase and Install button, progress bar (install27.sh --install ERASE prints @@STEP/@@PROGRESS/
@@DONE/@@STOPPED), cannot be closed while running. Terminal command kept as fallback. surface_install.py extras puts app + installer
beside existing pieces. Not yet on the stick or tried: whether Recovery shows a button for an app outside the BaseSystem and runs an
ad-hoc signed app from BLADE-DATA.
**14:2x STICK READY for the Surface install:** BLADE-DATA/blade27 has 5 pieces (17546 MiB, pack sha 0f... see manifest), install27.sh
(three modes), Install macOS 27.app; all read back after a fresh mount and matching (surface_install.py extras; the first `stick`
run stopped at a placeholder check that mistook @@STEP for an unfilled field: fixed, regex). Recovery block 69406 (button entry at
partition byte 284287176) written by surface_write --boot-only and read back; kernel still n44jubvm. 165 tests ran, 161 passed, 4 skipped.
**14:19 boot: the Recovery button and the installer window WORK** (photo): Install macOS 27 opened from BLADE-DATA, --check ran and
stopped safely: "expected exactly one internal drive, found:" (none). Cause: no NVMe driver in any of our collections (by design
until the owner chose to install). root_mount: providers get IONVMeFamily for --surface builds only (Blade never); firmware isolation
of the NVMe stays (parks it before the handoff; the driver resets it). Kernel surface-mount-_941hifh (IONVMeController linked);
165 tests ran, 161 passed, 4 skipped; stick updated (--boot-only, 75 MiB; Recovery with the button unchanged).
Touch screen (owner wants it "the same as Apple's OLED MacBook with touch"): the stick has the owner's SurfaceTHC 0.5.0 (THC a0d0,
IOHIDDevice subclass; mentions VoodooInput). macOS 27 has AppleMultitouchDriver 1010.4 with personality AppleMultitouchHIDService
(0x0D,0x04) = HID Touch Screen, MultitouchSupport, BackBoardHIDTouchEventProcessor, PencilKit; the 25G342 Intel AppleMultitouchDriver
9461.1 already has the same (0x0D,0x04) personality. Apple's service expects Apple's own multitouch reports, so "like Apple's" means
presenting the Surface panel in that form (as VoodooInput does for trackpads). Not started; untested whether touch works in Recovery.
Owner: touch screen does NOT work in Recovery (SurfaceTHC 0.5.0 loaded in the collection; isolation quiesces THC 0:10.6 before the handoff; OpenCore's SSDTs have nothing for touch). Asked whether touch works in their macOS 26 and which SurfaceTHC; deferred until after the install.
14:32 owner: Install macOS 27 found the internal drive (NVMe driver fix works) and is ERASING the 2 TB drive (owner's choice); macOS 26 + OpenCore on it are being removed.
**Owner goal (2026-12-21): native Software Update** (e.g. 27.2.1 -> 27.3 from System Settings, like a real Mac). Facts: Apple's
servers offer macOS 27 only to Apple-silicon Macs, and every 27 version needs the IPSW -> Intel conversion (hao runtime, Intel cache,
our kernel/collection checks). So it needs our own update step that fetches Apple's file, converts on the Mac, and stages it; making
it appear in Software Update is a further step. After the Surface runs 27 well. Not started.
**14:41 first install run (owner, photo): found WD PC SN740 2.0 TB, erased, wrote all pieces, then STOPPED "the copy does not match"
(got 40cc6b27...).** Disk now: new GPT, EFI + 100 GiB APFS partition with an unverified copy; macOS 26 gone (owner's choice).
Likely causes, both fixed in install27.sh: (1) Recovery recognises the new APFS container as soon as dd closes the raw partition
and mounts it, which changes it before the read-back; now block 0 (the container signature) is written as zeros, checked with the
saved copy, then put in place, checked, and the disk unmounted; (2) dd from a pipe can do short reads; now perl writes whole 4 MiB
blocks and the count must equal BLOCKS. On a failed check: per-GiB sha256 + mount table go to blade27/check.txt. Rehearsed (good,
bad sha -> block 0 stays zero, short copy). 165 tests ran, 161 passed, 4 skipped. Stick not yet updated.
14:46 owner photo after the failed run: diskutil list disk0 = EFI 209.7 MB, Apple_APFS Container disk1 107.4 GB, 1.9 TB free: Recovery attached the copied container as disk1 (confirms it was picked up after the copy; matches cause 1). Waiting for the stick to update install27.sh (surface_install.py extras).
14:50 stick updated (surface_install.py extras): fixed install27.sh (block 0 held back, perl whole blocks), app, 5 pieces all read back and matching; unmounted. Owner to run Install macOS 27 again.
**14:59 second run STOPPED "writing to /dev/rdisk0s2 failed"** (perl's own message was not shown). Cause, most likely: the first
run's container sits exactly where addPartition puts the new APFS partition, so Recovery attached it again at once (as disk1 in
the 14:46 photo) and held the partition. Fix: s2 first made %Apple_HFS% (nothing claims it), its first 4 MiB zeroed, freed
(eraseVolume free none), then added as %Apple_APFS% at the same offset (checked); writer errors now shown in the message.
Rehearsed (good run, unwritable disk, writer error). 165 tests ran, 161 passed, 4 skipped.
15:03 stick updated with the HFS-first erase fix (extras: all read back and matching).
**15:32 third run STOPPED: "Can't locate Fcntl.pm in @INC (@INC: /Library/Perl/5.34/... only)"**: Recovery's perl has NO modules.
So the 14:59 stop was this too (its message was not shown then), not the old container; the HFS-first erase steps did run cleanly
this time (step 1 passed) and stay. Fix: open "+<" instead of sysopen/Fcntl, no `use` at all; rehearsal perl stub now hides every
module (BEGIN{@INC=()}). 165 tests ran, 161 passed, 4 skipped.
15:36 stick updated with the no-module perl writer (extras: all read back and matching).
15:55 owner: INSTALL DONE on the Surface (fourth run, no-module perl writer): macOS 27 copied to the internal WD SN740 and checked. result.txt on the stick has the partition offset/UUID. Next: Surface 27 boot build from the internal partition.
**First macOS 27 boot from the Surface's INTERNAL drive, staged:** result.txt (copied to build/surface-install/result.txt): partition
2 of the WD at byte 209735680, 107374182400 bytes, ID 93FFE3A2-.... root_mount --internal RESULT: binding = writable root
(container superblock + ID, as the Blade's Micron desktop builds), ROOT_START 409640, PART_SECTORS 209715200 (bigger than the
container, 209301504), BLADE_INTERNAL_ROOT; efi/system_probe.h: nvme_partition() = exactly one block device whose path has an
NVMe namespace node, no USB node, and GPT partition 2 with that start, size and ID; kernel matches the volume UUID as before,
partition UUID = the internal one. Kernel surface-mount-78x3l3l4. surface_write --system internal: INTERNAL_ARGS (desktop args
+ -v + blade-console=1, no blade-watch), written --boot-only. The stick now starts 27, NOT Recovery (switch back: surface_write
--system recovery --write --boot-only). No account yet. 165 tests ran, 161 passed, 4 skipped.
**16:04 FIRST 27 BOOT FROM THE INTERNAL DRIVE (video 20261221_160423):** loader found the internal partition, countdown, kernel ran;
IONVMeController "Successfully initialized NVMe drive", disk0s2 container mounted (checkpoint xid 792), "AppleFileSystemDriver:
publishing boot-uuid-media=disk1s1 (Macintosh HD)" = ROOT FOUND ON THE INTERNAL NVMe; root-hash check "Invalid argument (22)" (as
with our unsealed copies), AirportItlwm found the AX200 (cc-a0-68). Then the screen went dark (~25 s into the video, video ends at 30 s).
Unknown yet: whether the dark screen is WindowServer taking the panel (iGPU 9A49 ≠ Blade 9A60) or a stop. Asked owner what it shows now.
16:2x owner: after the dark screen the Surface RESTARTED by itself (no hold screen). Stick switched back to Recovery (_941hifh) to copy private/var/db/blade-boot.log from the 27 Data volume to BLADE-DATA.
16:28 Recovery check: /Volumes/Macintosh HD - Data/private/var/db exists but NO blade-boot.log: 27 stopped before the Data volume was mounted (early userspace or kernel). Stick: 27 internal again with --text-only (blade-skip adds WindowServer,loginwindow) so the text stays to the end.
16:3x second internal boot (--text-only, video 20261221_162933): dark again ~31 s in WITHOUT WindowServer, then the Surface
restarted; last visible lines: AirportItlwm loading AX200 firmware (same driver ran fine in Recovery). Hypothesis: system sleep
(lid read as closed, or idle) -> no working sleep/wake -> firmware restart. kernel-cpp/IOPMrootDomain.cpp patched (Surface only):
checkSystemSleepAllowed refuses and prints "Blade Native 27: system sleep refused (reason N)" unless blade-sleep=1. Kernel
surface-mount-9b_pov9z, 165 tests ran, 161 passed, 4 skipped; stick written (--system internal --text-only).
Owner: Recovery "Shut Down" never powers off = the blade-console=1 hold screen (by design for now; later only after a problem).
**16:37 photo: the real stop = OUR OWN PANIC "Blade Native 27: unverified external ancestry" (probe.inc:141)** (the red mark 166
in every earlier video; the sleep idea was wrong, the sleep refusal stays as harmless). The root guard required the root to be
behind the USB drive (Micron / FIT). Fix: BLADE_INTERNAL_ROOT (root_identity.h, internal builds only): partition, then
IONVMeController once, any USB on the way refuses; other builds unchanged (an NVMe alone is refused there). tests/root_guard.cpp
now compiled both ways. Kernel surface-mount-epdvy5t0, 165 tests ran, 161 passed, 4 skipped; stick written with graphics on (not
--text-only).
16:44 owner: "it booted": macOS 27 STARTS FROM THE SURFACE'S INTERNAL DRIVE (kernel surface-mount-epdvy5t0). Asked what is on screen (login screen? pointer/trackpad/keyboard?).
owner: at the 27 login screen on the Surface, keyboard and trackpad WORK.
Owner: no iGPU acceleration (expected: BladeGPU matches only the Blade's 8086:9A60; the Surface has 9A49, Tiger Lake UP3 96 EU,
same Xe-LP generation; its panel is different). Planned after the account.
set_account.py --surface: same window, saves BLADE-ACCOUNT.BIN to the stick's BLADE-EFI (found by its partition ID on the FIT
stick); the internal loader reads it (BLADE_WRITABLE_ROOT). Not run yet (stick in the Surface). 165 tests ran, 161 passed, 4 skipped.
16:47 owner ran set_account.py --surface (account file on the stick's BLADE-EFI). Waiting for the first login.
16:52 **OWNER LOGGED IN: macOS 27 DESKTOP on the Surface, from its internal drive** (software drawing, no iGPU acceleration). Next: iGPU 9A49 (BladeGPU + Mesa + panel), normal start (no hold, 27/Recovery choice), touch, grow the container to the 2 TB.
16:53 owner: Wi-Fi WORKS on macOS 27 on the Surface (AX200, AirportItlwm, 27 join record).
17:00 owner: shutdown hold on 27 is annoying -> INTERNAL_ARGS without blade-console=1 (staged; write when the stick is back). Diagnose script + COMMANDS.txt put on BLADE-DATA/blade27.
17:01 stick: 27 internal without blade-console (written). diag.txt was NOT on the stick (diagnose.sh not run or could not write).
17:03 stick write: macOS 27 had mounted and changed the stick's Recovery partition (5143 blocks); boot-only repair limit raised to 1 GiB (blocks restored, whole partition re-checked); restored; ESP written without blade-console. TODO: stop 27 mounting the stick's Recovery.
17:23 Surface click pressure: owner's numbers ForceThreshold 400, touch peak 138, click peak 436 -> BigSurfaceHIDDriver copy in build/surface-kexts with levels 170/210/260 (5 bytes; tools/surface_kexts.py lighter_click). Internal kernel rebuilt. Touch: gestures work, one finger does not (SurfacePointer IOHIDDevice). Owner asks iGPU (9A49) next, Blade BladeGPU as reference.
17:30 Surface iGPU: BladeGPU matches 8086:9A49 in --surface builds (BLADE_GPU_ID/MATCH/MODEL in gpu_test.inc), Metal name 'Intel Iris Xe Graphics', 120 Hz; flip.inc + pointer.inc read the screen size from PIPESRC (were 2560x1440 only), display flip side checks rowBytes==width*4. Built surface-mount-3n3kpfs5 (+ click 170/210/260). 165 ran, 161 passed, 4 skipped. NOT booted. XeGfx (rodgod-rr) read only: RPL-tested, macOS 26, PolyForm NC parts; not used.
17:31 stick written: surface-mount-3n3kpfs5 (iGPU + click). Recovery again changed by 27 (1645 blocks), restored.
17:46 Start Without USB: install27.sh --startup + app button copy EFI/BOOT/BOOTX64.EFI + EFI/BLADE27/FLAT.BIN to disk0s1 (only if s2 = result.txt partition); rehearsed on Linux with fake diskutil (match + wrong-drive stop). Click 150/180/230. docs/SURFACE-GUIDE.md. README now Surface-first. Owner asked to update GitHub.
17:48 stick: kernel surface-mount-wxjgja73 + installer with Start Without USB written and read back. GitHub pushed 05f79be (native = default), description set.
18:01 Surface: loader accepts grown partition (BLADE_INTERNAL_ROOT: size >=, container blocks >= and <= disk); install27.sh --grow (startup then diskutil apfs resizeContainer s2 0) + app button 'Use the Whole Drive' (rehearsed: grow, no-grow stop, wrong drive). SURFACE_DISKS AppleDiskImages2 msdosfs exfat cd9660 udf (dmg error 153; FAT). Kernel surface-mount-xzt2rect in stick startup/; stick ESP = Recovery (_941hifh). 165 ran 161 passed 4 skipped. NOT run on the Surface yet.
18:14 Start-up picker (efi/picker.c + tools/picker_art.py, own drawings via rsvg-convert + Noto Sans): starts MAC.EFI unless Alt/Esc/space held 0.5 s or started from USB; shows Macintosh HD / Options (RECOVERY.EFI on any drive) / Shut Down / Restart; keys, touch (absolute pointer), trackpad (simple pointer). Loaders take BLADE_FLAT_PATH (FLAT.BIN / RECOVERY.BIN). image.make_esp_files (fsck + Linux read-back OK). Stick ESP: picker + MAC.EFI/FLAT.BIN (xzt2rect) + RECOVERY.EFI/RECOVERY.BIN (_941hifh). Speed: no -v, no blade-trace/blade-log, no blade-console in Recovery. Startup files now 3 (picker, MAC.EFI, FLAT.BIN); rehearsed. Picker NOT run anywhere yet (no VM run without owner OK). Written to stick.
18:32 Surface: picker WORKS on the Surface (owner). Use the Whole Drive failed: s1 197 MiB full (old FLAT.BIN + FLAT.BIN.new); owner clears via Recovery Terminal. Script: frees old FLAT.BIN when space short; never newfs a formatted s1 that did not mount (FAT mount hangs inside our 27 even with msdosfs). Not yet on the stick.
18:47 Surface: Use the Whole Drive DONE (picker on internal ESP), but MAC.EFI from NVMe stopped: 'blocked by unknown bus master, storage or boot USB' (loader required a boot USB). Fix: BLADE_INTERNAL_ROOT with no boot USB isolates every target (ISO_NO_BOOT_USB), policy tests added. Stick rewritten (MAC.EFI b49d3780...).
18:55 Surface: Start Without USB stopped 'no room' (105643 KiB free, 0.5 MiB files): FAT free count wrong after the earlier full copy; owner ran fsck_msdos -y in Recovery -> 196 MiB free. Script now runs fsck_msdos when short of room (not yet on the stick).
18:57 MILESTONE: macOS 27 STARTS ON THE SURFACE WITHOUT THE USB STICK (owner, 2026-12-21; picker on internal ESP, ISO_NO_BOOT_USB loader). Owner now works from macOS on the Surface.
18:58 Final update of the day: README (starts without the stick, picker, 2 TB), HANDOFF.md (state + stick note), pushed.
19:43 Owner's fix script (from the other AI, ~/Downloads/blade-surface-fix.sh, reviewed): click 145/155/190; probe.inc starts msdosfs + exfat at IOFindBSDRoot (BLADE_SURFACE launchd, not Recovery). Build surface-mount-ls835sn8, tests 165/161/4 skipped. Stick written (startup + ESP + installer with fsck). Not yet booted. Not committed.
19:48 Stick dropped off twice during the write (19:42, 19:45; moved to another port). Boot partition and installer files rewritten and read back OK (kernel surface-mount-ls835sn8). BLADE-DATA had a dirty FAT flag (no root for fsck).
19:57 Surface (kernel ls835sn8, installed via Start Without USB): lsvfs lists msdos + exfat (were missing). Mount test pending.

## 2026-12-21 evening (built on the Surface; nothing below has been started on the hardware yet)
- **App crashes:** the graphics memory limit (4096 MB, uncommitted change) was full; opening the device then aborts. Default is now 6144 MB, opening waits up to 10 s, and `blade-gpu-holds:` lists the biggest holders each minute. What fills it is not known yet.
- **HiDPI:** macOS uses Apple's own override for product 717, not ours in /Library/Displays, and the kernel dropped pictures that were not panel-size. The driver now offers about 1440x960, 1500x1000 and 1680x1120 HiDPI itself; BladeMetal scales on the GPU (tested off-screen only).
- **Native touch:** `touch/kext` (BladeTouch) makes the panel a HID touch screen (0x0D/0x04) with `displayUUID`, which macOS 27's direct touch needs (feature flag already on in 26B131). SurfaceTHC gets a two-byte patch so one finger goes the same way. `blade-touch=0` brings the fake trackpad back. Check: `bash tools/check_touch.sh`. Pen: not done.
- **Rebuild:** `bash tools/rebuild.sh [SystemVersion.plist]` builds and puts install files in `build/surface-ready-<build>`. The kernel holds the version file byte for byte and panics on any other macOS, so the kernel for an update must be installed before the first restart into it.
- Tests on the Surface: 46 passed, 3 failed, 86 errors, 10 skipped, the same as without these changes; the errors looked at were missing files or tools on this Mac. `tests/touch_report.cpp` passes.

## 2026-12-21 19:00 first run of the native-touch kernel on the Surface
- **Works (owner):** the kernel starts, HiDPI 1440x960 (2880x1920 drawn). **Touch:** WindowServer sees every finger, no app gets one.
- **Cause (SkyLight's own log):** for an IOFramebuffer screen `-[WSDisplayRenderSpace geometryForDisplayUUID:]` answers
  4294967295 x 4294967295, so touches land millions of points off the screen. Not the touch driver, not the Mac model.
- **Fix (kernel surface-mount-agkzs0zi; the owner confirmed touch works after the 18:58 start):** `touch/touch_size.h` in BladeMetal.bundle gives that blank answer the size of the
  picture on the screen; filled-in answers stay. Off with boot argument `blade-touch=0`. `tests/touch_size.mm`: all checks passed.
- Python tests: 55 run, 40 errors, 4 skipped, the same tests as before the change (missing files and tools on this Mac).
- New: `updater/` (Blade Updater: list, download, check, kernel; conversion and install are not automatic), `tools/update_stick.sh`.
- After that start: check_touch.sh all YES, no new WindowServer crash report in the first 3 minutes. Not yet reported one by one: scroll, pinch, long use, pen (not supported).

## 2026-12-21 19:12 flicker and touch accuracy at the larger sizes (built, NOT yet run on the hardware)
- **Flicker (owner):** old pictures at 1440x960 and up, none at 1200x800. Gone with /var/tmp/xnu-cpu-metal-wait-frames (owner's test).
  The boot log shows CoreDisplay shrinks and swaps its own frames there; bladeFit's were thrown away by the kernel (wasted work).
- **Touch off target (owner):** at 1440x960 WindowServer's touch places are whole steps of 1200/32768 and 800/32768: the plugin gave touch
  the panel's size (2400x1600), because surfaces of both sizes are drawn there. Taps land at 5/6 of the way from the top left.
- **Change:** BladePanel publishes BladeScreenSize; the plugin takes touch's size from it, waits for every frame when it is larger than the
  panel, and prepares no picture of its own while CoreDisplay swaps. 1200x800 is unchanged. Kernel surface-mount-je9q2_j_.
- `tools/screen_log.sh` saves the screen driver's lines from the boot log. Backup: build/before-flicker-20261221.
- Same fixes built for 27.3.1: `build/surface-ready-26C91` (trial, never started; tied to the present system volume). Version file: build/versions/SystemVersion-26C91.plist.
- **19:20 start (surface-mount-je9q2_j_, 27.2.1), owner: "all good".** Touch: 78 of 78 checked places at 1440x960 are whole steps of the right size. The plugin
  follows each size change; no WindowServer crash in the first 3 minutes.
- **Open (owner, for after 27.3.1):** some flicker is left when a menu is moved very fast; size not stated, cause not known. First questions: also at
  1200x800? Then tools/screen_log.sh right after it shows ("drawn into while shown", "never drawn", gaps); the picture is copied to the screen with dblbuf=no.

## 2026-12-21 19:40 dashes and black flicker while dragging (built for 27.2.1, NOT yet run on the hardware)
- **Owner's video (20261222_032453.mp4), 0.97 s:** the top ~50 rows are short horizontal dashes of another picture; while dragging, the same in the bottom rows under
  the Dock. Doubled text in the video may be the phone's exposure. Owner also reports black flicker (not in the video for certain).
- **Likely cause:** flip.inc asks IOBufferMemoryDescriptor for write-combined memory but draws through getBytesNoCopy(), which is the allocator's own address
  (IOBufferMemoryDescriptor.cpp: IOMallocAligned, cache mode only in the memory entry). The kernel's memcpy is rep movsb: the picture stays in the cache
  (tests/blade_copy.cpp: 0% of lines written out, 100% with movnti). The display chip does not look into the cache.
- **Change:** metal/kext/blade_copy.h (movnti + sfence) for the three copies to the screen. About 0.2 ms more per picture. Kernel surface-mount-1480hij6.
- If black flicker stays: look at display buffer underruns (pointer.inc gives the pointer part of the buffer) next.
- agy's build/27.3.1/efi-26C91 does not have this fix. swap_to_27.3.1.sh needs shasum, which the stick's Recovery (26.6.2) lacks: it stops at step 1.

## 2026-12-21 20:00 the dashes stayed; two more fixes (surface-mount-xlod6gvp, 27.2.1, NOT yet run on the hardware)
- **surface-mount-1480hij6 ran from 19:41:** the owner's video 20261222_034233.mp4 still shows the dashes. Its first 0.6 s: a still desktop, and a black dashed
  strip at the top that changes from refresh to refresh. A stale picture cannot do that. **The cache theory was not the cause** (the copy stays, it does no harm).
- **New suspect:** the screen chip runs dry at the start of a refresh. rootprobe/supply.inc: counts it (PIPE_STATUS 0x70058 bit 31), raises the level 0 mark
  to 12 rows, turns levels 1 to 5 off (some battery). blade-supply=0 only counts. Log lines "blade-supply:". Offsets checked against Linux 6.12.
- **WindowServer crashed 3 times (19:43:54, 19:45:21, 19:45:55), as at 17:57:** newTexture 2880x1920 OutOfMemory(Device), then StartComposite's assert. The
  6144 MB limit was full. Now WindowServer alone may go 1024 MB past the limit (gpu_may_take, tests/screen_memory.cpp). What fills it is still open:
  at 19:04 mediaanalysisd held up to 1338 MB, iconservicesagent 626 MB, most programs about 280 MB.
- Tests: supply_mark, screen_memory, blade_copy, touch_size passed; Python 55 run, 40 errors, 4 skipped, as before. build/surface-ready-26C91 does not have these two.

## 2026-12-21 20:10 graphics memory: smaller blocks (surface-mount-z0pvit4b, 27.2.1, NOT yet run on the hardware)
- surface-mount-xlod6gvp (screen supply, WindowServer's own 1 GB) is running since 19:57. Its log has not been read yet: whether the strip is gone and the dry
  count are open.
- **Cause of the memory use:** metal2vulkan's Memory::new takes min(heap/16, 64 MB) per kind of memory, and from 64 MB up it keeps spare blocks ready. In the log a
  program goes from 26 MB straight to 282, 346, 412 MB. The source is not on this laptop, so tools/metal_bundle.py small_blocks() changes the five places
  in our copy at build time (16 MB) and corrects the ad-hoc page hashes. private/metal is untouched. The tests for "64 MB or more" stay: no spares.
- Checked: tests/test_small_blocks.py (only 5 bytes and the hashes differ, every page hash right); the library loads with dlopen; it is in FLAT.BIN.
  Python 56 run, 40 errors, 4 skipped (one more test, same errors). Not checked: drawing with it, and speed (a picture over 8 MB now gets its own block each time).
- **Touch:** WindowServer crashed for lack of memory at 17:57 on a kernel without touch (touch first installed 18:32, together with HiDPI). TouchReports stood
  still for 10 s while WindowServer used 220-370% CPU. **That CPU use is not explained.** build/surface-ready-26C91 has none of the three latest changes.

## 2026-12-22 01:30 the strip: pictures copied before they are finished? (surface-mount-20zoh86q, 27.2.1, NOT yet run on the hardware)
- **The dry screen chip was not the cause:** blade-supply counted 0 of 6144 while the owner still saw the strip. rootprobe/supply.inc only counts now.
- surface-mount-z0pvit4b (16 MB blocks) starts and draws (since 01:09); the owner still sees the strip. Its memory use has not been read yet.
- **New suspect, from our own 19:12 change:** above the panel's size displayFenced answers NO, so no picture was marked XnuDisplayPending and the kernel's
  waitDrawn did not wait (about 60 us per 5 s; where the mark was still used it once waited 201 ms). In the video one broken strip stays for about 0.25 s, so it is in
  the picture. Not proven: which CoreDisplay call hands a picture in unfinished.
- **Change:** tools/metal_bundle.py _bladeMarked marks surfaces of the panel's size or more from commit until written. Proof to look for: "xnudisplaypipe: waited at
  most" rises well above 10 us at 1440x960 and the strip is gone. The engine's end-of-list flush was read and is complete (tiles, L3, colours, data).
- Tests: supply_mark, screen_memory, blade_copy, touch_size passed; Python 56 run, 40 errors, 4 skipped, as before.

## 2026-12-22 01:25 owner on surface-mount-20zoh86q (27.2.1): "ok better now"
- Said after about 2 minutes on it. Whether the strip is fully gone, and the "waited at most" proof, are still open (no log saved from this kernel yet).
- **Memory, measured on the kernel before it (same 16 MB blocks):** 1406 MB in 30 connections, against 3274 MB in 32 with 64 MB blocks. No WindowServer crash since 19:46.
- WindowServer still uses about 260-400% CPU in the first minutes after a start. Not explained.
- build/surface-ready-26C91 rebuilt with all of it (surface-mount-ws0_rbf8). Never started.

## 2026-12-22 01:40 27.3.1: next steps agreed with the owner's request "back this up on usb and help me install 27.3.1"
1. Stick: `update_stick.sh --new` (the laptop already runs that kernel, 20zoh86q, so the plain form refuses). 2. agy's stage_27.3.1.sh (adds Stage2731 and
   Preboot/Cryptexes-26C91; 27.2.1 stays). 3. Look over the staged copy: owners, setuid bits, symbol/profile matches. 4. Our own switch script, not agy's: theirs needs
   shasum (Recovery has none) and carries an older kernel. Use build/surface-ready-26C91 (surface-mount-ws0_rbf8).
- agy's script keeps every folder in /usr/share/firmlinks. agy's out/ has no libhao_async_contract.dylib (27.2.1 has it; hao's README calls it optional).
- Mounting the stick's Recovery (disk2s2) read-only from 27.2.1 hung for 2 minutes; stopped. Which commands it has was not listed again.

## 2026-12-22 02:10 Owner's direction: macOS files stay as Apple made them, the translator (hao) comes from the EFI
- Replaces the staged 27.3.1 route (owner: "no go"). Also set aside: a second container for 27.3.1. Apple's servers offer 27 only to Apple silicon; no spoofing.
- What hao changes on disk: 973 programs get an Intel slice; dyld is replaced; ~1,900 small files are added (usr/lib/hao, 3 display/loader libraries, 1 LaunchDaemon).
  Also needed: Apple's own x86_64 library cache (6.9 GB, from the Rosetta part of the IPSW), too big for the EFI; dyld has a /System/Cryptexes/Rosetta path (not tried).
- **Built, not in the kernel:** rootprobe/translator_view.h (shows a reader Apple's file + slice), tools/translator_pack.py (the pack), tests/translator_view.cpp,
  tests/test_translator_view.py. On 27.2.1: 962 of 973 programs put together byte for byte as hao_fat does (11 not on this macOS or unreadable). About 1.8 MB packed.
  The "Apple originals" in the test were made by taking the slice out again; not yet compared with a fresh Apple image.
- Next: (1) hook the view into file reads, page-ins and size/attribute calls in the kernel, off unless a boot argument is set; (2) the added files and dyld from
  memory; (3) the Rosetta cache path; (4) try on a scratch copy of the system, started from the stick. A pack fits one macOS version.
- Owner agreed (02:15): our updater downloads Apple's file; afterwards look into showing it in System Settings.

## 2026-12-22 02:30 Translator from the EFI: the design changed before any kernel code was written
- Showing "Apple's file + slice" to every reader is wrong for the kernel: the file has one page cache (ubc_info), filled at Apple's offsets by apfs itself.
  translator_view.h stays only as proof that Apple's bytes + a slice of about 34 KB are all that is needed. The pack's data (stubs, paths, sizes) is still right.
- New design, from reading the source, nothing run: Apple's file is never shown differently; only the START of a program changes.
  1. A small read-only file system in memory holds the stubs (universal file, slice at 4096, where no Apple slice sits), libhao, dyld and the other added files.
  2. exec_activate_image: for a listed ARM-only program the kernel maps the stub's file, but p_textvp stays Apple's file; the stub's signature blob is also added there.
  3. hao opens the program's own path for the ARM code, which Apple's file has. It compares device + inode with its mapped header (main.c, PROC_PIDREGIONPATHINFO),
     so the memory file must answer with Apple's file's numbers, set at exec.
  4. Lookups of /usr/lib/hao and the 3 display/loader libraries go to the memory files. launchd needs all this before the Data volume is there: hence memory.
- Open: signature checks with one blob on two vnodes; dyld's Rosetta path for the Intel cache; hao rejecting files by their storage (its "protected storage" rule).

## 2026-12-22 Translator from the EFI: kernel part written and linked, NEVER STARTED
- rootprobe/translator.c (memory files, program start), rootprobe/translator_files.h (the pack's format, tested outside the kernel), tools/translator_files.py,
  tests/translator_files.cpp, tools/trial_translator.sh. Hooks in tools/root_mount.py: VNOP_LOOKUP, exec_activate_image, exec_mach_imgact, load_init_program.
- Off unless blade-translator=1. A normal tools/rebuild.sh build has the code but no pack, so it stays off. Pack: 1,908 files and folders + 973 programs, 4.6 MB.
- Trial kernel for 27.3.1: build/surface-mount-bqy5n4nr (name in build/trial-translator.name). Built, not staged, not on the stick, not installed. All 4 hooks are in it.
  It is now the newest surface-mount folder: do NOT use STAGE_ONLY=1 with rebuild.sh, which takes the newest.
- Fixed before any start: the slice's signature would have overlapped the ARM code's signature on Apple's file (EALREADY); the slice is now at 1 GiB.
- Intel library cache: when dyld does not find dyld_shared_cache_x86_64* in Cryptexes/OS, the kernel gives the one in Cryptexes/Rosetta.
- Not covered yet: hao.aot.plist (speed only), listing the memory folders, universal programs whose Intel slice hao replaces.
- Tests: tests/translator_files.cpp passes. The full test suite was not run after these changes.
- Next: first start from the stick on 27.2.1 (memory files only), then a clean 27.3.1 in volumes of its own in the same container; the kernel could then point
  Preboot/Cryptexes to a second folder, so no partition has to shrink.

## 2026-12-22 02:35 Clean 27.3.1 next to 27.2.1: script written, not run
- Owner: skip the 27.2.1 test, only 27.3.1 matters.
- Apple's image build/27.3.1/payload/filesystem.dmg is clean: 946 of the 947 listed programs on it have exactly the bytes the slices were made for (1 needs root to read).
- tools/new_system.sh (owner runs it, USB unplugged): rehearsal on a disk image, then two new volumes "macOS 27.3.1" + " - Data" in the same container with asr (keeps the
  System/Data links), Preboot/Cryptexes-26C91 with Apple's OS, App and Rosetta parts, and build/27.3.1/new-system.json for the kernel (--override-binding). Not run yet.
- Kernel: blade-cryptexes=26C91 gives that system its own Cryptexes folder. Compiled alone; the trial kernel bqy5n4nr does not have it. Next build must.
- **The BLADE stick blocks macOS's disk service:** mounting BLADE-DATA (exFAT, over LIFSv2) at 02:11:11 never ends; every later attach/mount by diskutil waits for ever.
  Direct mount_apfs works. This probably also stopped agy's stage script. Do disk work with the stick unplugged, after a restart.
- After the script: build with BLADE_TRANSLATOR and --override-binding, loader arguments blade-translator=1 blade-cryptexes=26C91 and WITHOUT blade-setup-done=1
  (the new system has no account: Setup Assistant must run). Then the stick's "Macintosh HD" entry becomes the trial; the laptop keeps the good kernel.

## 2026-12-22 03:00 tools/new_system.sh: rehearsal passes, real run not done
- Owner's first run stopped in the rehearsal (asr cannot open an image that is attached already). The real drive was not touched.
- Unsealed system volumes: diskutil -groupWith refuses them, firmlinks cannot be written (com.apple.fs.firmlink: EPERM), and asr into a paired volume DELETES its Data partner.
  So: tools/pair_image.py marks a private copy of Apple's image (build/new-system/system-26C91.dmg) as System + empty Data in one volume group; asr then copies both as a pair.
  Only the two volume records differ from Apple's image. fsck_apfs: OK.
- asr needs --no-personalization --no-bless, and always targets a volume made a moment before, empty and unpaired.
- bash tools/new_system.sh --rehearse (no sudo): passed, 63 s; readable listed programs byte-identical, links and file rights kept. Not covered without root: the protected part of
  the Data template, 1 program, and the whole copy to Preboot (functions tried on app.dmg only).
- Result file is now build/new-system/result.json (not build/27.3.1/new-system.json), version plist build/new-system/SystemVersion-26C91.plist.

## 2026-12-22 02:45 Clean 27.3.1 is on the disk; its trial kernel is built, NOT STARTED
- Owner ran tools/new_system.sh: done. System FB4C0A37-5086-4754-9C0E-F267CC631655 (disk1s7), Data = group B7133BDB-DC9A-4DEF-9B4E-77B04F3BCD89 (disk1s8), Preboot/Cryptexes-26C91.
- Kernel build/surface-mount-lu1kdh_6 (tools/trial_translator.sh, now with --override-binding build/new-system/result.json): translator pack, Cryptexes redirect.
- Start-up files build/trial-26C91 (tools/trial_stage.py): -v, blade-translator=1, blade-cryptexes=26C91, no blade-setup-done. The old volume's ID is not in them.
- tools/trial_stick.sh puts them on the stick (good kernel kept in EFI/BLADE27/GOOD; --back undoes it). tools/trial_log.sh fetches the log afterwards. Neither has been run.
- Checked: display profiles and x86_64 cache UUID match 26C91; the sandbox table is the same as 26B131's.
- Tests: 152 run, 53 passed, 86 errors, 3 failures, 10 skipped. Errors seen are mostly missing Linux-side files. Failures: test_refused (expects a Linux user list),
  test_driver_core_under_real_mesa (GNU realpath, Mesa sources), test_isolate (hash of a file built with another compiler). tests/translator_files.cpp did not compile
  in a quick try with the plain toolchain; it was not repeated with the right one (translator_files.h is unchanged since it passed).

## 2026-12-22 First start of the clean 27.3.1: stopped at launchd, errno 86. Fixed kernel built, NOT STARTED
- Photo: loader, kernel, NVMe, volume choice (disk1s7) and the 26C91 version check all worked. Then "Process 1 exec of /sbin/launchd failed, errno 86" (EBADARCH).
- By reading the source (the translator's own message did not go to the screen, so the photo does not show it): bladetr was registered as a local file system
  without VFS_TBLGENERICMNTARGS, and mount_common refuses those for kernel mounts (EINVAL). The translator stayed off and the ARM launchd was tried as it is.
- Also fixed before they could show: (1) ip_vattr->va_data_size still was Apple's size, so the slice at 1 GiB would be refused (EBADMACHO); (2) the Cryptexes redirect
  answered EPERM to mkdir, dyld (libignition) makes that folder first and needs EEXIST; (3) reclaim dropped an fsref never taken: panic at shutdown.
- Translator messages now also go to the screen. New trial: build/surface-mount-mxd6s5w6, staged in build/trial-26C91, not on the stick yet.
- tests/translator_start.cpp (pack of the built kernel against the real 27.3.1 programs): 946 of 947 pass, 1 unreadable without root; every one was refused under bug (1).
- 30 ARM-only programs of 27.3.1 have no slice: kernels and DriverKit drivers for Apple hardware, and usr/libexec/rosetta/runtime.

## 2026-12-22 Second start of the clean 27.3.1: launchd ran, no library cache. Fixed kernel built, NOT STARTED
- Photo: launchd (Intel slice from the translator) and hao's dyld ran, Preboot was mounted. Then "map(dyld_shared_cache_x86_64): shared cache file not in
  expected directory", so "Library not loaded: /usr/lib/libSystem.B.dylib" and the panic.
- Cause: vm_unix.c maps a cache only when its folder is in scdir_path; the redirect gives the file from Cryptexes/Rosetta. That folder is now in the list.
- "failed to open preboot group directory: 2" / "ignite() returned 2" is not the cause: kern.bootuuid is set later by us; dyld falls back and found the cache.
- Checked on 27.2.1: the compressed x86_64 cache files map and read the same (9 files, 60 pages each).
- New trial: build/surface-mount-b504il3z, staged in build/trial-26C91, not on the stick yet. Not handled: the DriverKit Intel cache in the Rosetta part.

## 2026-12-22 Third start of the clean 27.3.1: over 20 boot tasks ran, init_featureflags failed. Fixed kernel built, NOT STARTED
- The Intel library cache loads from the Rosetta part (last fix works). Then "init_featureflags: failed to mmap shared memory: 22" and launchd panicked.
- Cause: hao rounds a translated program's mmap up to 16 KB pages, our kernel kept shared memory in 4 KB pages and refuses a map past the end.
  27.2.1: 3980 flags = 31872 bytes, 32768 both ways, fits by luck. 27.3.1: 4124 flags = 33024 bytes, 36864 kept, 49152 asked. Rule reproduced on 27.2.1.
- posix_shm.c now keeps and maps whole 16 KB; the size fstat reports is unchanged. New trial: build/surface-mount-zkt8br8l, staged, not on the stick yet.

## 2026-12-22 03:26 Clean 27.3.1 (26C91) REACHED THE LANGUAGE SCREEN on the Surface (seen by the user)
- Kernel build/surface-mount-zkt8br8l from the stick, on Apple's unpatched system volume; the translator is only in the kernel. No setup done yet; not installed on the internal EFI.
- Reports from that start (about a minute long): Language Chooser, WindowServer and 200 processes ran, 7 GB free.
  Open: locationd crashed 10 times (calls through a null pointer, "Invalid workloop owner, possible memory corruption"); it also crashed on 27.2.1 (12-21 15:52).
  MenuBarAgent crashed 3 times in _libsecinit_appsandbox. Causes not known. ReportCrashService went over its own memory limit once.
- Not checked: keyboard, trackpad, touch, Wi-Fi, sound, picture glitches, how that start ended. blade-boot.log is on the new Data volume (needs tools/trial_log.sh).

## 2026-12-22 Setup went back to the language screen each time. Cause found, fixed kernel built, NOT STARTED
- After Continue, SetupAssistantSpringboard asks mbsystemadministration for a home on a memory disk (ram://512m). Our 26.x AppleDiskImages2 refused it:
  "Incompatible client: expected ABI version 9 actual 11" (error 153). The helper quit (255) and loginwindow started setup again. Every .dmg would fail on 27.3.1 the same way.
- 27.2.1 and 27.3.1's diskimagescontroller/diskimagesiod compared in assembly: create (0x840 bytes), connect (0x440), command layout, completion are the same.
  11 only adds "persistent attach" (flag 4 of a new device, calls 5 to 8). rootprobe/darwin27/disk_images.inc takes 11 for 9, drops that flag, answers call 5 with success.
  So on 27.3.1 a disk image does not survive a crash of its helper, as on 27.2.1. 27.2.1's version 9 goes through unchanged. Surface builds only (DISK_IMAGES in collection_probe.py).
- New trial: build/surface-mount-i6gqblfn, FLAT 31065b5b..., staged in build/trial-26C91, not on the stick yet. The memory disk itself was not tried: 27.2.1 here skipped setup.
- Tests: 153 run, 54 passed, 3 failures, 86 errors, 10 skipped: the earlier result plus the new tests/test_disk_images.py. efi/build.sh stops here ("Build differs from approved diagnostic").
- Still open: MenuBarAgent crashes about every 10 s in _libsecinit_appsandbox at the setup screens; may not matter there, not known.

## 2026-12-22 04:00 Setup still went back to the language screen: the disk helper wants one port more. Fixed kernel built, NOT STARTED
- Seen on the Surface (kernel surface-mount-i6gqblfn): the version fix works ("Driver's ABI version: 9, Controller's ABI version: 9", the 512 MB memory disk was made).
  Then diskimagesiod: "Can't register notification port" (0xe00002c7 in the helper, "type < getMaxPorts()" in the kext), and setup quit with 255 as before.
- Cause: 27.3.1's helper registers depth + 1 = 17 wake-up ports, 27.2.1's registers 16. This was missed in the first comparison. Our kext uses 0 to 15 only.
  disk_images.inc now accepts the one extra port and releases it; all other ports go to the kext as before.
- New trial: build/surface-mount-544zp6a1, FLAT 7878c0da..., staged in build/trial-26C91, not on the stick yet. Steps after this one have never run here.
- Tests: 153 run, 54 passed, 3 failures, 86 errors, 10 skipped, as before; tests/test_disk_images.py now covers the ports too.
- MenuBarAgent: SIGILL in _libsecinit_appsandbox.cold.6 at its start, as root at the login screen. No such report on 27.2.1. Cause not known.

## 2026-12-22 Metal 4 in System Information, the right graphics chip, and a start-up menu on the USB stick (built, NOT yet run on the hardware)
- Found on the running 27.2.1: Metal already answers yes for Metal 3 and Metal 4 (supportsFamily 5001, 5002), but System Information shows no Metal line. Its
  SPDisplaysReporter asks Metal only when the graphics chip's own registry entry (GFX0) has a "model"; ours had none. blade_gpu.inc now sets it ("Intel Iris Xe
  Graphics"); that name and Metal's must both contain "Intel".
- Bug: the Mesa library has the Blade's chip number built in (8086:9a60, UHD, GT1; its stand-in for libdrm), so on the Surface it took the Iris Xe (9a49, GT2) for the
  smaller chip. tools/gpu_payload.py for_chip() changes that number in --surface builds; the Blade's build is unchanged. Any effect on speed or glitches: not measured.
- **Not full Metal 4** (as in xnulinux-intel): no ray tracing, no machine learning encoder; those calls give an error.
- Kernel surface-mount-4cs8w6jc in build/surface-ready-26B131. The kernel in use before it (surface-mount-20zoh86q) is kept in build/surface-good-26B131.
- USB menu: tools/menu_stage.py makes build/usb-menu, `sudo bash tools/usb_menu.sh` backs up the stick's EFI folder to build/stick-backup-* and installs it (--undo).
  Choices: 27.2.1 safe copy (MAC.EFI, chosen first), 27.2.1 new graphics (TEST.EFI), 27.3.1 trial (NEW.EFI, surface-mount-544zp6a1), Options. Each loader opens its own
  kernel file. trial_stick.sh now runs usb_menu.sh; update_stick.sh --new is switched off. The laptop's own picker is not changed.
- tests/test_picker.py runs efi/picker.c with pretend firmware (keys, taps, one or several systems); tests/test_gpu_chip.py checks the chip number and signature.
- Tests: 157 run, 58 passed, 3 failures, 86 errors, 10 skipped (the 3 and 86 as before).
- Owner asked to have the Mac appear as the OLED MacBook Pro. Not done: hw.model goes to Apple's servers with updates and accounts (project rule), and no such
  model was found in 27.2.1's CoreTypes.

## 2026-12-22 The OLED MacBook Pro's model name, on the owner's word (built, NOT yet run on the hardware)
- The owner was told that the model name also goes to Apple (updates, account) and asked for "the full model" all the same. This sets aside the project rule for this
  one name. Off unless the boot-arg `blade-model=` is given; only the USB menu's MODEL.EFI gives it. Serial number, UUID and processor type are not changed.
- 27.3.1's CoreTypes-0047 has com.apple.macbookpro-dynamic-island-2026-14 = Mac17,11 / Mac17,13 and -16 = Mac17,10 / Mac17,12. That this is the OLED one is an
  inference: macOS's list does not say OLED. 27.2.1 does not know them. Used: Mac17,11.
- rootprobe/darwin27/model.inc: AppleACPIPlatformExpert::getModelName (hw.model, hw.product); probe.inc sets model, compatible and the name of the registry's root.
- Kernel surface-mount-s65ax7nq (replaces 4cs8w6jc, same graphics changes) in build/surface-ready-26B131, as TEST.BIN in build/usb-menu.
- Tests: 158 run, 59 passed, 3 failures, 86 errors, 10 skipped (the 3 and 86 as before). The owner had put the first menu on the stick (04:28); it must be put on again.
- 04:43 owner: the safe copy and "New graphics" both work from the stick (not checked by us: whether System Information showed Metal 4). The safe copy put its own graphics
  library back (seen on the disk, 04:42:44). build/surface-oled-26B131 (tools/oled_stage.py): the main-drive files with blade-model, for after the OLED test.

## 2026-12-22 04:47 WORKS ON THE SURFACE: Metal 4 in System Information, the right graphics chip, and the OLED model name (USB menu, MODEL.EFI, surface-mount-s65ax7nq)
- Read on the running system: hw.model and hw.product Mac17,11; "Chipset Model: Intel Iris Xe Graphics", "Metal Support: Metal 4"; Metal device "Intel(R) Iris(R) Xe
  Graphics (TGL GT2)" (was UHD, TGL GT1). Model Name says only "Mac", as 27.2.1 does not know Mac17,11. Network and BladeTouch are there.
- Crash reports since the start: corespotlightd and managedcorespotlightd, which also crashed on the older kernel. Not installed on the main drive yet.

## 2026-12-22 05:00 Sound and microphone (looking, nothing built)
- Surface: HD Audio controller 8086:a0c8 (class 0403 80, HDAS), nothing drives it. 25G342 has no AppleHDA. CoreAudio in 27.2.1 still has the code for IOAudioFamily
  drivers (HALS_IOA1*), and IOAudioFamily is in our collection. Which codec it has is not known yet.
- The owner's Razer stick (private/razer-efi, copied by tools/razer_sound.sh + fat_read.py; config.plist not read): AppleALC 1.9.9, SimpleHDA 1.0.2 (needs Lilu; carries
  Apple's AppleHDA 600.2, never redistribute) and TGLDmic 0.5.0 (BSD-3, Intel's signed SOF firmware; matches a0c8; needs `-tgldmic` and a HAL plug-in). All 368 names
  TGLDmic needs are in our kernel and IOPCIFamily.
- Plan: VoodooHDA (BSD-2, source) for speakers and headphones, TGLDmic for the microphone, first from the stick's test choice.
- tools/razer_sound.sh reads the FAT32 stick directly: macOS's own FSKit mount hung on it (also on BLADE-DATA). Test: tests/test_fat_read.py.

## 2026-12-22 05:15 Sound and microphone BUILT, NOT STARTED YET
- tools/sound_kexts.py: VoodooHDA 3.6.8 (CloverHackyColor d9e642d, BSD-2) compiled with our kext build, no IOGraphicsFamily, matches HDAS; TGLDmic 0.5.0 = the owner's file.
  Both are in every Surface desktop build from now on (not Recovery). Kernel build surface-mount-n722cwf2, in build/surface-ready-26B131.
- USB menu (build/usb-menu, not on the stick yet): TEST.EFI = speakers, TGLDmic only looks; MODEL.EFI = the same kernel with `-tgldmic`. Both with blade-model=Mac17,11.
- tools/mic_plugin.sh (--build done, install is the owner's step, --undo), tools/check_sound.sh (reads only). The main drive runs the OLED version since 04:50;
  its kernel is also kept in build/surface-metal4-26B131.
- Open: which codec the Surface has, and whether its speakers need separate amplifiers.
- The laptop crashed at about 05:00 during a rebuild (cause unknown, no report); the second build at low priority went through.
- Tests: 162 run, 3 failures and 86 errors (the same as before), 10 skipped.

## 2026-12-22 SOUND AND MICROPHONE WORK ON THE SURFACE (owner: "both works"), microphone too loud
- Codec: Realtek ALC274 (10ec:0274), subsystem 8086:7270. Speakers pin 23 -> DAC 2, headphones pin 33, built-in microphone pin 18 (digital) -> ADC 7, jack pin 25 -> ADC 8.
  No separate amplifier driver was needed.
- macOS shows two built-in microphones: VoodooHDA's "Microphone (Digital)" (chosen by default) and "Internal Microphone (TGLDmic)" (24 dB of 0-36).
- Cause of the loudness: VoodooHDA's input slider moved only OSS "mic" (jack boost). The built-in microphone's controls are "monitor" (boost, was +20 dB) and
  "rec" (ADC, was +27.75 dB), so the slider did nothing. Fixed in tools/sound_kexts.py EDITS: slider = recording level, start 60% (+11.25 dB), boost +10 dB.
  Built, not started yet. macOS remembers the old slider place (8%), so it has to be moved to about 60% once.
- The first sound kernel is kept in build/surface-sound1-26B131; the OLED version without sound in build/surface-oled-nosound-26B131.
- tools/mic_volume.c (build/sound/mic-volume): lists microphones and volumes, never records.
- TGLDmic removed again: its DSP ran once, then every start failed ("FAIL DMA alloc, <4GB contiguous"), nothing could be recorded from it, and the built-in
  microphone works through the ALC274. Its plug-in comes off with `sudo bash tools/mic_plugin.sh --undo`. USB menu: TEST.EFI = new sound, MODEL.EFI = the same with the OLED name.

## 2026-12-22 05:30 SOUND AND MICROPHONE DONE (owner: "all good"), on the main drive since 05:26
- Read on the running system: VoodooHDA with the new levels, TGLDmic gone, the built-in microphone's slider now -17 to +30 dB and at 10.7 dB (macOS shows 35 %),
  which is almost the built-in starting level (60 of 100 = 11.25 dB), so that stays. Kernel surface-mount-15c9qbxn; kept in build/surface-sound-good-26B131.
- Not tested: headphones, the headset's microphone, sound after sleep. tools/mic_plugin.sh was removed with TGLDmic.
- **The "crash" at 05:00 was WindowServer, not the kernel:** report 04:59:47, 12 minutes after its start, an assertion in SkyLight's MetalContext::StartComposite during a
  kernel build. Same place in the program as the earlier stops from full graphics memory; that this one has the same cause is likely, not proven.
- WindowServer still uses 310-445 % processor time two minutes after start. Open, next.
- Tests: 162 run, 3 failures and 86 errors (as before), 10 skipped.

## 2026-12-22 05:50 WindowServer's processor use: the cause is narrowed down
- Idle (12 minutes after start, nothing touched, the screen may have been off): 0.4 % of one core. It is the drawing that costs.
- `sample` while a window is dragged (build/ws-sample.txt, 43 samples): 33 of the main thread's 43 are in CoreDisplay's RunFullDisplayPipe > CombineLUTs, on all cores, fighting for
  the lock in Display::CurrentHeadroom. The same picture as on the Blade on 20 December, whose fix (plane mask, flag 4) is in this build too.
- Likely cause here, not proven: the scaled desktop. The owner uses 1680x1120 (3360x2240 pixels) on the 2400x1600 panel, and CoreDisplay shrinks each picture in that pass.
- Next: tools/drag_test.sh at 1680x1120 and at 1200x800 (exactly the panel, no shrinking).

## 2026-12-22 05:48 CONFIRMED: the scaled desktop is what loads the processor
- tools/drag_test.sh, a window dragged for 10 s: 1680x1120 (3360x2240 pixels) 337 % of one core, 1200x800 (2400x1600, exactly the panel) 47 %. Owner: 1200x800 is smoother.
  The first line in build/drag-test.txt (362 %) was without dragging, only a Terminal window changing.
- For now: use 1200x800. It also needs about half the memory per picture (3.84 against 7.53 million pixels), so WindowServer's stops may get rarer; not shown yet.
- To fix: at larger sizes CoreDisplay shrinks each picture in RunFullDisplayPipe and makes its colour tables anew each time. Ideas, not tried: let CoreDisplay hand over
  the large picture (as a display that can scale) and shrink it in our own plugin (bladeFit), or keep the tables between pictures.

## 2026-12-22 06:05 27.3.1: trial kernel rebuilt with today's fixes, NOT STARTED
- build/surface-mount-zb8zfjt5, FLAT c41dd0ae..., in build/trial-26C91 and as NEW.EFI/NEW.BIN in build/usb-menu (not on the stick yet). It has the disk helper's extra port
  (never run so far), VoodooHDA, and the right graphics chip number. The earlier trial is kept in build/trial-26C91-surface-mount-544zp6a1.
- MenuBarAgent: its SIGILL is libsecinit giving up because it got no container (disassembled: the reply holds an error; cold.6 prints it and stops). The error itself is not in
  the report. The trial's loader now has blade-log=MenuBarAgent,containermanager,secinitd, so it should be in the start-up log (sudo bash tools/trial_log.sh from 27.2.1).
- Tests: 162 run, 3 failures and 86 errors (as before), 10 skipped.

## 2026-12-22 14:45 27.3.1: ONE cause for the setup loop, the login loop and the MenuBarAgent crash. Fixed kernel built, NOT STARTED
- Seen: with setup skipped (tools/skip_setup.sh) loginwindow closed and restarted about every 10 s. Its log: "AuthorizationCreate failed with error: -60008"; authd:
  "PID 157 failed to create code ref -67049" (bad object format). authd refused mbsystemadministration the same way 9 ms before setup quit (likely the cause); tccd and secinitd too.
- Cause: Security's KernelCode::identifyGuest asks csops 6 (PIDOFFSET) and opens the program's file there. Our answer was the slice's place (1 GiB), which Apple's file does not have.
  27.2.1 is not affected: its programs hold an Intel part on the disk.
- Fix: csops 5 and 6 (and CDHASH_WITH_INFO) answer with the place and cdhash of Apple's own ARM part (blade_translator_own in rootprobe/translator.c, hooks in kern_proc.c by root_mount.py).
  Pack format BLTRFS02 holds them. 43 of 973 compared with codesign: all equal. usr/libexec/security_authtrampoline has none (readable by root only).
- The disk helper's extra port worked on the hardware: the memory disk was made and diskarbitrationd looked at it.
- Kernel surface-mount-71tj6hh1, FLAT d2ba8569..., in build/trial-26C91 and build/usb-menu (NEW.*), not on the stick yet. Tests: 168 run, 3 failures, 86 errors (as before), 10 skipped.
- Reading the trial's full log without sudo: copy private/var/db/diagnostics and uuidtext of the new Data volume to X.logarchive, tools/trial_syslog_info.py X.logarchive,
  tools/trial_syslog_names.py X.logarchive build/27.3.1/work/embed-26C91/stubs, then log show --archive. The second makes messages of translated programs readable.

## 2026-12-22 27.3.1: the translator in the kernel now takes ANY ARM program. Kernel built, NOT STARTED
- Seen with 71tj6hh1: 27.3.1 reached the login and the desktop (Finder, Dock). Terminal refused ("not supported on this Mac"), most Dock icons blank, MenuBarAgent crashes at times.
- New: rootprobe/translator_make.h makes the Intel slice of an ARM-only program when it starts, from the program itself: name, entitlements, flags, versions, libraries, fingerprint of
  the ARM part. translator.c uses it for every program that is not on the list of 973 or has another size than the listed one (a later macOS). No list, nothing written to the disk.
  The slice's file is marked like a deleted open file, so memory and the volume are free again when the last process ends. A refusal is in the start-up log with 1000 + BTM_E_*.
- Checked outside the kernel: 971 of 973 slices say the same as hao-embed's (tests/translator_make_compare.py). Different: WindowServer (a list of libraries), security_authtrampoline
  (unreadable). 28 lose Apple's launch limits. Really run on 27.2.1 with such a slice: dns-sd, iconv, macoserror, textutil, afinfo of 27.3.1 and an ARM program compiled for the test.
  Damaged programs: 1500 copies each of four, nothing read or written outside (address sanitizer).
- Apps refused: LaunchServices asks two small functions of its own (translated? translator there?). darwin27/opener.h finds them by their code in the library cache and changes the page in
  memory after its signature check: both say yes. One match in 6.9 GB. blade-opener=0 leaves it. "Start the ARM part" (posix_spawn) now also starts what there is.
- Not done: no ahead-of-time translation for programs that are not prepared, so a new app's first start is slow. A program with the size of a listed one but other contents still gets the
  listed slice, and hao refuses it. Libraries without a bridge in hao still do not work. An app over 1 GiB (its main program) is not taken.
- Security, as before: the start-up arguments switch AMFI's checks off, so an ad hoc signed program can claim Apple's private entitlements. Use this system with software you trust.
- Kernel surface-mount-sjb86jq_, FLAT 9515d871..., in build/trial-26C91 and build/usb-menu (NEW.*), not on the stick yet. The one that reached the desktop: build/trial-26C91-surface-mount-71tj6hh1.
- Tests: 173 run, 3 failures, 86 errors (the same as before), 10 skipped; the 5 new ones pass. Test program for the trial: build/arm-test/arm-hello, plain ARM, refused by 27.2.1 ("Bad CPU type").

## 2026-12-22 27.3.1: translations made ahead of time, and readable by sandboxed programs. NOT STARTED
- All 973 Apple programs of 27.3.1 translated here with its own runtime in 15 s: 967 files, 3.7 GB, build/ready-26C91/aot (hao --check: all valid but VoiceOver Utility, whose helper has the
  same UUID and so the same file name; and security_authtrampoline, unreadable).
- sudo bash tools/ready_apps.sh puts them on the 27.3.1 data volume in /Library/Apple/usr/lib/hao/aot, with a job (local.blade.translate, tools/translate_ahead.sh) that translates Apple's
  programs again after an update and new apps when /Applications changes. --check looks, --undo removes. Tested on a pretend volume only.
- Why there: a sandboxed program may not read /private/var/db/hao (shown with sandbox-exec; true of 27.2.1 too, so its sandboxed apps get no saved translations). translator.c now
  answers names in /usr/lib/hao/aot, where hao looks first, from /Library/Apple.
- Gain, a test program with 48,000 blocks: start 0.15 s without, 0.05 s with. Small tools: none to see. So a new app's first start without it is slower by tenths of a second, not more.
- Kernel surface-mount-1y7dnku3, FLAT a7eb90d3..., in build/trial-26C91 and build/usb-menu (NEW.*), replaces sjb86jq_ (never started), not on the stick yet. The folder is in its file set (2882 entries).
- Tests: 176 run, 3 failures, 86 errors (the same as before), 10 skipped.

## 2026-12-22 27.3.1: every program ran without hao's definitions, because their folder could not be listed. Fixed, NOT STARTED
- Trial of 1y7dnku3 (16:46-16:51 GMT): the kernel made the Intel part of XProtectPluginService by itself, and the job found 973 programs translated. Still wrong: blank icons, Finder at 72% CPU,
  a very slow Applications folder; MenuBarAgent and corespotlightd crash. Terminal: no start of it is in the log, so whether opener.h works is still unknown.
- Icons: iconservicesagent refused every caller. It asks IconServices' _ISProcessIsRoot; the Intel answer is one byte with rubbish above it (0x6000 here), the ARM code reads the whole register
  and takes itself for root. The definition that cleans the answer exists for 27.3.1. Shown on 27.2.1 with a small ARM program: 0 with the definitions, 0x6000 without.
- Cause: hao lists /usr/lib/hao/if first and uses no definition (and no call thunks) if the list is empty, without a message. translator.c answered lookups in its folders but had no readdir.
  So this was true of every program in every 27.3.1 trial. It fits MenuBarAgent's crash too (hao guesses at an argument it has no definition for); not shown for that one or corespotlightd.
- Now: blade_tr_op_readdir, blade_tf_next. Test: tests/test_translator_list.py runs the kernel's own function outside the kernel (1900 names, five buffer sizes). hao's checker takes all 1894
  definition files (50,730 records). Saved translations are the same with and without definitions, so build/ready-26C91 stays as it is.
- The cause of the blank icons is also described by Long0823-1/Linux-Subsystem-for-macOS-ARM-Support (patches/hao-runtime-narrowret-iconservices.patch); nothing was copied from it. Its
  hao-runtime-probe-mask-query.patch is the next thing to look at if MenuBarAgent still crashes in read_words.
- Kernel surface-mount-k4020rj7, FLAT 9ef6500f..., in build/trial-26C91 and build/usb-menu (NEW.*), not on the stick yet. The one before: build/trial-26C91-surface-mount-1y7dnku3.
- Tests: 177 run, 3 failures, 86 errors (the same as before), 10 skipped.

## 2026-12-22 27.3.1: folder list works on the laptop (icons, speed); menu bar crash found. Kernel surface-mount-ckmtgsej, NOT STARTED
- Trial of k4020rj7 (17:09-17:12 GMT): app icons in Finder and the Dock show, the owner calls it responsive, Terminal is in the Dock. Missing: the menu bar, and the Finder icon in the Dock.
- Menu bar: MenuBarAgent crashed about every 10 s in SLSCopyLegacyCursorData. 27.3.1's copy looks up six functions that 27.2.1's does not use; hao has no definition for them. The function
  returns a 40-byte record, whose address goes in another register on Intel than on ARM, so hao gave it the connection number as the address.
- tools/more_definitions.py adds four definitions (two in SkyLight, two in QuartzCore) in a copy, build/more-26C91/out; build/27.3.1/out is unchanged. trial_translator.sh runs it.
  The crash was repeated on 27.2.1 with a small ARM program and is gone with the new lines. tests/test_more_definitions.py: every argument arrives in its place (echo library).
- Open: MenuBarAgent also died in read_words (hao_probe_read8, a read whose failure should be caught), once in this trial; cause unknown. The Finder icon in the Dock; cause unknown.
  corespotlightd still crashes (doesNotRecognizeSelector); managedcorespotlightd has crash reports on 27.2.1 too.
- The one before: build/trial-26C91-surface-mount-k4020rj7. Tests: 178 run, 3 failures, 86 errors (the same as before), 10 skipped.

## 2026-12-22 27.3.1: menu bar and Terminal work, a plain ARM program ran on the laptop; apps are not found for links. Kernel surface-mount-o7mmhv2p, NOT STARTED
- Trial of ckmtgsej (17:27-17:32 GMT), owner's photo: menu bar with Terminal's menus, clock and Wi-Fi; Terminal works; ~/arm-hello (ARM only) printed its line, so the kernel translator
  works on this laptop for a program that was never prepared. No new MenuBarAgent crash report.
- Wrong: "There is no application set to open the URL x-apple.systempreferences:..." from the menu bar. LaunchServices answers -10814 to such searches. Its _LSIsCPUTypeSubtypeRunnable
  asks dyld's macho_for_each_runnable_arch_name, which has no ARM kind on Intel; so ARM apps are an "unsupported format" for links and files, and their links are left out of the stored list.
- darwin27/opener.h: blade_search_page changes 4 bytes there in memory (one match in the whole cache, 0x924d7ae). tools/app_list.sh puts the stored lists aside once (--undo).
- Open: the Finder icon in the Dock is blank (elsewhere it shows); corespotlightd crashes; read_words crash of MenuBarAgent not seen this time.
- The one before: build/trial-26C91-surface-mount-ckmtgsej. Tests: 180 run, 3 failures, 86 errors (the same as before), 10 skipped.

## 2026-12-22 27.3.1: Wi-Fi does not join (cause found), Finder icon still blank. Kernel surface-mount-1f_mbwk0, NOT STARTED
- Trial of o7mmhv2p (17:43-17:47 GMT), owner: Wi-Fi does not connect; the Finder icon stays blank after `killall Dock`. The app list was made anew (17:44-17:45).
  Whether links and files open now: not reported; the log has one -10814 from CoreServicesUIAgent (17:46:25).
- Wi-Fi: the change that makes EAPOLController/CaptiveNetworkSupport unfindable (needed for every join on 27.2.1) goes by 26B131's library hashes, so 27.3.1 never got it
  (no "blade-absent" line in build/trial-log.txt). In 27.3.1 both helpers are arm64e only and both names are in the libraries. The wait itself was not seen in the log (airportd's lines have no text).
- opener.h: blade_absent_page finds the names by text, one match each in the whole cache (.02 0x148484d2, .03 0x24521622); messages "blade-opener: EAPOLController absent".
  The join record (0x290) and scan record (0x8e8) sizes in IO80211 are the same as in 27.2.1, so the driver's conversions should fit.
- Tests: 181 run, 3 failures, 86 errors (the same as before), 10 skipped. The one before: build/trial-26C91-surface-mount-o7mmhv2p.
- Finder icon, a lead and not proven: iconservicesagent logged a fault at 17:45:35 GMT in -[ICRFinalizedIcon _IS_imageWithCompositingDescriptor:debugResourceVariant:] (IconServices),
  the drawing of a layered icon from an app's Assets.car. The report does not say which app's icon it was.

## 2026-12-22 27.3.1: Safari is not shown. Kernel surface-mount-vf0i7q9f, NOT STARTED (replaces surface-mount-1f_mbwk0, never started; has its Wi-Fi change too)
- Safari is on the disk (Preboot/Cryptexes-26C91/App, Intel and ARM) and the link in Applications is right, but it is not in LaunchServices' list. The Dock's file has it under
  .../Preboot/Cryptexes-26C91/..., while macOS knows it only under .../Preboot/Cryptexes/App/System/Applications. The path lookup was already renamed; the folder's own name (getattrlist) was not.
- translator.c blade_translator_name, used by vnode_getattr and build_path_with_parent: the folder is called Cryptexes there too. That this is why Safari is missing is likely, not proven.
- Needs tools/app_list.sh again (a new list). tests/test_cryptex_name.py.

## 2026-12-22 27.3.1: Wi-Fi WORKS, Safari opens; web pages do not load (cause found and fixed). Kernel surface-mount-1lu0tfi0, NOT STARTED
- Trial of vf0i7q9f (18:07-18:12 GMT), owner: Wi-Fi works, Safari is there and opens; no page opens.
- com.apple.WebKit.Networking crashed at every start in AuxiliaryProcess::initializeSandbox. Seen again on 27.2.1 with sandbox-exec: 27.3.1's NetworkProcess.sb is refused (EINVAL), 27.2.1's
  is accepted. New in 27.3.1: a rule for asr-parser-enter with two linked conditions (filters 111, 110). The 25G342 Sandbox kext has no such operation; sandbox_profile_adapt dropped only a
  rule's first condition, and none at all in a profile with extra tables.
- sandbox_profile.h sandbox_dead_filters: unsupported conditions that only a removed operation leads to become a plain deny. Never an allow; refused as before if anything retained leads to them.
- Checked with 27.3.1's 623 rule files (27.2.1's libsandbox): 588 converted before and after, 3 only now (WebKit network, blastdoor-ids, facetimemessagestored), 0 refused, 32 did not compile in
  the check. The running kernel's sandbox accepts the converted WebKit rules, and they do refuse a write to the home folder.
- The one before: build/trial-26C91-surface-mount-vf0i7q9f.

## 2026-12-22 27.3.1: WEB PAGES LOAD (owner: "all working"), trial kernel surface-mount-1lu0tfi0 from the stick
- Works on the laptop: Wi-Fi, Safari with pages and search, menu bar, Terminal, plain ARM programs. Opening files by double-click was asked about and is covered by the owner's "all working" only.
- Open: blank Finder icon in the Dock, corespotlightd crashes. Not checked on 27.3.1: sound, microphone, touch, iMessage, FaceTime, sleep, long use.
- tools/install_main.sh: puts this kernel on the laptop's own start-up partition, which has room for one; 27.2.1 then starts from the stick. It checks the stick's 27.2.1 first, makes a backup,
  and puts the old kernel back if the copy fails; --undo. tests/test_install_main.py. NOT RUN YET.

## 2026-12-22 One command to make 27.3.1 the laptop's system (owner: "install 27.3.1 on top of this main drive"). NOT RUN YET
- tools/upgrade_main.sh: checks the stick, copies the owner's files, apps and developer tools from 27.2.1's Data volume to 27.3.1's (about 115 GB), compares every file, then tools/install_main.sh.
  27.2.1 is only read. Not moved: macOS settings, keychain, Photos library. Tests on pretend volumes: tests/test_upgrade_main.py.
- After the owner confirms 27.3.1 with their files: remove the 27.2.1 volumes (ask first; the stick's 27.2.1 entries stop working then).

## 2026-12-22 18:53 GMT 27.3.1 IS THE LAPTOP'S SYSTEM: starts from the main drive without the stick, with the owner's files (kernel surface-mount-1lu0tfi0)
- Owner ran tools/upgrade_main.sh; checked from inside 27.3.1 (26C91): files, Claude Code, saved toolchain, Wi-Fi, Metal shown, VoodooHDA's speakers and microphone listed, BladeTouch loaded.
- Since the start: corespotlightd crashed 7 times in 3 minutes, managedcorespotlightd and locationd once, /usr/bin/curl once. Default sound output is the headphone jack, not the speakers.
- /usr/bin/git, python3 and clang fail (xcrun: libxcrun has no Intel part); ~/.local/blade-toolchain works. Tools that ask for 26B131 (usb_menu, install_main, app_list) do not run here yet.

## 2026-12-22 11:15 (Pacific) touch on 27.3.1: causes found, kernel being built, NOT yet run
- **Owner:** on 27.3.1 from the main drive sound and microphone work, touch does not.
- **Cause 1:** SurfaceTHC stopped with "Unexpected panel configuration". The panel's SPI word is 0x0de323e8, the driver wants 0x0de3a3e8. Only bit 15
  differs; Linux's ithc driver has no meaning for it. `tools/surface_kexts.py` now compares the low byte (read modes, clock).
- **Cause 2:** 27.3.1 names the screen FFFFFFFF-FFFF-FFFF-FFFF-FFFFFFFFFFFF; the stored ID leads to no screen (asked ColorSync and SkyLight).
  `tools/touch_kext.py` uses that name for 26C91. Why macOS gives it is not known.
- **mount:** `/sbin/mount` would not start: it kept the system volume's number from early in the start (1000009, now 100000a).
  `rootprobe/translator.c` reads it again at each start of a program.
- **Laptop crash:** last log line 11:02:24, new start 11:04:33. No panic text was saved and the log shows no cause. Shortly before, a test had started five
  Apple programs paused, read their memory map and killed them; it had finished. Not proven, not to be repeated.
- **RAM (16 GB):** 5.7 GB is file cache (given back when needed), 4.7 GB is locked by the kernel: drivers 2.8 GB now, 4.4 GB at most since the start,
  page tables 0.5 GB, 0.8 GB from the start-up. No swap, pressure level normal. The graphics driver's own list needs `sudo bash tools/screen_log.sh`.
- **Built:** surface-mount-ecav06pg, in `build/trial-26C91` (FLAT 94f06836…). Checked in the file: new panel check once, old one gone, new screen ID in, old one gone. NOT yet run.
- **Tests on 27.3.1:** 193 run, 3 failures, 85 errors, 10 skipped: the known ones (190 before, plus 3 new for touch, which pass).
- `tools/install_main.sh` also runs in 27.3.1 now and calls mount_msdos itself, as `mount` does not start on the present kernel. Its 7 tests (with upgrade_main) pass; not yet run for real in 27.3.1.
- **Graphics memory (screen_log):** 2.1 GB steady, 2.9 GB at most, 38 programs. WindowServer 668 MB, Activity Monitor 332, Siri AI 168, Terminal 152, iconservicesagent 138.
  Flat over two minutes at the end: no leak seen in that time. Next idea: smaller blocks than 16 MB per program (`BLOCK` in tools/metal_bundle.py).

## 2026-12-22 11:20 (Pacific) MILESTONE: touch works on 27.3.1
- **Owner:** "touch works", on surface-mount-ecav06pg from the main drive (start 11:18:48). SurfaceTHC: Receiving, 257 reports. `mount` starts again.
- The screen's new ID is what this proves. The panel gave the old SPI word (0x0de3a3e8) this time, as in the 11:07 start, so the accepted second value
  (0x0de323e8) has not been met yet on this kernel: a start where it appears is still to be seen.
- `tools/install_main.sh` ran for real in 27.3.1. `tools/remove_old.sh` (looks at, then deletes 27.2.1's two volumes) is written and tested on pretend folders; not run.
- Crash reports since the start: corespotlightd and managedcorespotlightd, as before.

## 2026-12-22 11:45 (Pacific) 27.2.1 removed; smaller graphics memory being built, NOT yet run
- The owner ran `tools/remove_old.sh --wipe` ("done"): the volumes Macintosh HD and Macintosh HD - Data are gone. The stick's 27.2.1 entries no longer work;
  its 27.3.1 entry (surface-mount-1lu0tfi0) is the way in if the laptop's own start-up breaks. Preboot (23.3 GB) still holds 27.2.1's part.
- **Where graphics memory goes:** every program held about eleven blocks of 2 MB (Mesa's state pools and slabs) plus metal2vulkan's 16 MB blocks.
- **Change:** `tools/gpu_payload.py` small_pools: five bytes in Mesa (pools start at what they ask for, slabs at 256 KB, 2 MB rounding from 2 MB up instead of
  1 MB; without the last one a growing pool would bind one piece over the next). `tools/metal_bundle.py` BLOCK 16 -> 4 MB. tests/test_small_pools.py.
  Mesa's source is not on this laptop: read from the disassembly of our own build. Not tried on the GPU.
- To compare: 2.1 GB in 38 programs (screen_log, 11:12), kernel drivers 2.7 GB (zprint).
- **Built:** surface-mount-5emyexo2 (FLAT 028db359…), staged in `build/trial-26C91`; file sums, pools and blocks checked in it. The owner chose to install it without
  the test suite. NOT yet run. Kernel before it (touch works): surface-mount-ecav06pg, in `build/trial-26C91-surface-mount-ecav06pg`.
- **Second laptop crash:** between 11:27:52 (build finished) and the 11:28 start. No cause in the saved log. First one 11:02-11:04. Both 9-10 minutes after a start,
  both during my work (inspection of programs; kernel build and a test run). The 11:07 start ran 11 minutes without one. Cause open.
- New: `tools/backup_efi.sh` (the laptop's present kernel onto the stick, first choice; 27.2.1 entries removed), tests/test_backup_efi.py; `install_main.sh` then checks
  the stick against `build/stick-safe`. Only tried on pretend folders.

## 2026-12-22 11:42 (Pacific) smaller graphics memory runs (surface-mount-5emyexo2, start 11:38:51)
- The owner backed up the EFI to the stick (`tools/backup_efi.sh`, done), installed, restarted. The bundle on the drive has the new bytes. Touch driver: Receiving.
- **Graphics memory:** 998 MB in 36 programs at 3 minutes (before: 2107 MB in 38). Activity Monitor and Siri AI (500 MB before) do not show in this list, so like for like
  about 1600 -> 1000. Per program: dock.extra 112 -> 45, NotificationCenter 90 -> 28, ControlCenter 58 -> 18, WindowServer 664 -> 647.
- **Locked by the kernel:** 3.4 GB (before 4.7); drivers 1.5 GB (before 2.7). Page tables 0.5 GB, unchanged.
- Too early to call it stable: 3 minutes. Both earlier crashes came 9-10 minutes after a start.
- **Open:** compressor and swap counters are 0 since the start; never seen to work under load on this kernel. Possible cause of the crashes, not tested.
- **GPU:** the owner's log: busy 0-18%, 1000 MHz with work, 0 hangs. At the owner's wish `blade-gpu-clock=1350` is staged (same kernel, only MAC.EFI differs). NOT yet run.
  Above the limit in register 0x145998 the driver ignores it and stays at 200 MHz, so the limit in the log ("max N MHz") is to be read before installing.

## 2026-12-22 11:55 (Pacific) 1350 MHz setting runs; a wrong undo found and fixed before it was used
- Start 11:50:19 with blade-gpu-clock=1350 (chip's limit in the log: 1350). Measured speed under load: not read yet.
- **Mistake:** `install_main.sh --undo` took the backup with the highest name. That was main-backup-20261222-183103 (named in GMT), 27.2.1's kernel, whose volumes are
  deleted: the laptop would not have started without the stick. Now: the newest by time that holds 26C91. Test added.
- **Measured (owner, 11:53):** 1100 MHz in all five lines with 1350 asked (1000 before): the chip's own firmware holds it there. Busy 334-2523 ms per report.

## 2026-12-22 12:05 (Pacific) Safari and video are laggy: first measurements (kernel 5emyexo2, 1350 setting)
- During a video: GPU 5-19% busy, WindowServer 43% CPU, WebKit 91%; new frames about 10 a second in the slow part, 46 at best. The GPU is not the limit.
- **A loop costs about one core (trustd 40-49%, mediaremoted 40%, mediaremoteagent, logd): 81717 log lines in 6 s.** mediaremoteagent connects to mediaremoted,
  which checks its entitlements (trustd evaluates the signature each time) and rejects it, "Peer connection was rejected by the listener"; it tries again at once,
  about 390 times a second. Both are ARM-only programs, started through the translator. Why the check fails: not known yet.
- WebKit's programs are ARM-only stubs too. Video decoder hardware is not connected; VTDecoderXPCService hardly runs.

## 2026-12-22 12:07 (Pacific) Safari: slow JavaScript, cause found. Kernel surface-mount-rhtgpar0, built and staged (1350 setting kept), NOT yet run
- Same loop: 340-415 ms in a Safari page, 18 ms in our own Intel program, 316 ms there with JIT off. Not http/Enhanced Security (a file page is as slow), not the sandbox.
- **Cause:** the entitlement com.apple.security.cs.single-jit lets a process have one MAP_JIT area; the translator's code cache takes it, so JavaScriptCore gets none.
  Proven with an ARM test program: only that entitlement makes it slow (317 against 19 ms); all of WebContent's entitlements without it and cow-defeatured: 19 ms.
- **Change:** kern_exec.c (via root_mount.py): vm_map_single_jit is skipped when p_textoff is the translator's slice (1 GiB). Intel programs keep the limit.
  This removes one of Apple's hardening limits from translated programs. Seen in the compiled code at both places. tests/test_single_jit.py.
- The translator itself still interprets in WebContent (cow-defeatured); the page engine is native Intel code, so this matters less. Not changed.
- Safari's own measurements at 1200x800: scrolling and 30 moving blurred discs 60 pictures/s; canvas 42 (WebKit.GPU 211% CPU); WebGL missing; VP9 "not smooth", no AV1,
  nothing "power efficient": video is decoded by the processor.
- The trustd/mediaremoted loop stopped by itself before 12:05; it starts after boot. Cause open.
- Tests: 204 run, 3 failures (test_account, test_isolate), 85 errors, 10 skipped: the old ones. Files: build/safari-test.

## 2026-12-22 12:12 (Pacific) Safari JavaScript fix WORKS (kernel surface-mount-rhtgpar0, started about 12:09); owner: "better"
- Loop in a Safari page: 5124 -> 222 ms. Every page process looked at (3) now has its 1 GB JIT area. The object/sort/JSON test did not change (701 -> 733 ms).
- Measured 2 minutes after the start with load 54: scrolling 60/s; canvas 38 (42 before); one 2.8 s freeze during the blur test and 0.5 s while idle, not seen
  before. Start-up load is a likely reason, not proven: repeat when quiet. Touch receiving, no swap used.
- Still open: video decoded by the processor, WebGL missing. The USB "Backup" is still surface-mount-ecav06pg.

## 2026-12-22 12:20 (Pacific) Hardware video decoder: started (owner: "connect the video decoder")
- What is there already: Mesa's H.264 decode commands for this chip are in our library (_anv_h264_decode_video), with a debug switch "video-decode"; macOS loads decoders
  from /Library/Video/Plug-Ins (VideoToolbox names that folder), so nothing of Apple's has to change. Missing: the kernel side and a plug-in between the two.
- **Step 1, written:** the video engine (VCS0, 0x1c0000) in rootprobe/blade_gpu.inc + gpu/engine.h (gpu_run_video) + gpu/drm_core.h. Numbers checked against Linux 6.12's
  i915. It is woken only when a program asks for a decode queue; it then stays awake (power: to do). Its lists run in the same order as the others, one at a time,
  so a hung video list stops the desktop for up to 2 s; after 3 hangs video is refused, the desktop's count is separate. blade-video=0/1/2: off, on request (default), listed for all.
- Tests: tests/test_gpu_video.py (commands, who gets a queue): pass. Check on the chip: build/video-check (gpucheck/video_check.c), for the owner to run. NOT yet run.
- Next: 2. decode one H.264 picture off screen and compare with macOS's own decoder; 3. the plug-in; 4. HEVC/VP9.
- Built and staged: kernel surface-mount-egge8e28 (12:2x), 1350 setting kept, NOT yet run.
- Tests for egge8e28: 206 run, 3 old failures (test_account x2, test_isolate), 85 errors, 10 skipped. A fourth, the screen-register check, did not know the video
  engine's block; it now allows exactly that block (0x1c0000-0x1c3fff) and passes. The driver core under the real Mesa (tests/gpu/run.sh) still needs Arch: not run.
- egge8e28 runs since 12:21:04 (Pacific), desktop normal, no graphics hang in the log up to 12:23:26. Result of video-check: not seen yet. screen_log.sh now also copies blade-video lines.

## 2026-12-22 12:24 (Pacific) Step 1 WORKS: the chip's video engine runs our lists (kernel surface-mount-egge8e28)
- Log: boxes off 0xe00fa (box 0 and 2 are there), awake at once, lists finish in 11 us each, idle reported, no hang. The program's own printout was not pasted by the owner.
- 12:35: Mesa offers a video queue here with ANV_DEBUG=video-decode and the engine listed: H.264, HEVC, AV1, VP9 (0xf), 4096x4096. No rebuild of Mesa needed so far.
  For tests the engine is added to the list by build/list_engine.dylib (video/list_engine.c); the kernel stays at blade-video=1.
- **Step 2, written:** video/h264.h (parser, references, picture order; whole frames, 8 bit 4:2:0), video/decode.c (Vulkan), video/decode_check.c (pixel by pixel against
  macOS's decoder). Clips made with Apple's encoder: 640x368 60 pictures, 1920x1080 40, with B pictures and 5-8 slices; the parser reads both. tests/test_h264.py passes
  (200000 random or damaged pieces). **The chip has not decoded a picture yet:** tools/decode_test.sh, for the owner to run.
- decode_test stopped twice before any decoding: (1) macOS drops DYLD_INSERT_LIBRARIES when perl is started with it; (2) ANV_DEBUG is read once per loaded library, and
  macOS's decoder had loaded Metal's copy first. **For the plug-in: it needs its own copy of libvulkan_intel.dylib** (another file), as programs have Metal loaded already.

## 2026-12-22 12:33 (Pacific) Step 2 WORKS: the chip decodes H.264, every pixel equal to macOS's own decoder (kernel surface-mount-egge8e28)
- tools/decode_test.sh, run by the owner: 640x368 60 pictures and 1920x1080 40 pictures (I, P, B, 5-8 slices): 0 bytes differ, no hang, laptop fine.
- Time for a 1920x1080 picture, copy to normal memory included, one at a time: chip 1.98 ms, macOS's software decoder 5.11 ms (640x368: 0.35 and 1.05 ms).
- Not tested: other encoders' streams (web video), long references, missing frames, size changes, 4K, HEVC, VP9, AV1, use while the desktop is busy.
- Next, step 3: the plug-in for VideoToolbox.

## 2026-12-22 Step 3, the plug-in: built and chosen by macOS, not yet run on the chip through it
- tools/build_video.sh -> build/video-plugin/BladeVideo.bundle (video/plugin/BladeVideo.c). Own copy of Mesa plus video/plugin/adapter.c, which shows the video engine to that copy
  only: **no new kernel, no change for the desktop**. If the plug-in refuses, macOS falls back to its own decoder by itself (seen).
- macOS sends H.264 and VP9 to VTDecoderXPCService (may load outside plug-ins, may read /Library/Video/Plug-Ins, already has our graphics open), unless the program has the permission
  com.apple.developer.videotoolbox.client-sandboxed-decoder. **WebKit.GPU (Safari) has it, so Safari decodes by itself** and its sandbox forbids reading
  /Library/Video/Plug-Ins and running code from /Library/GPUBundles. BladeMetal is not loaded there; a likely reason for missing WebGL (not proven).
  Safari therefore needs a further step, probably in our kernel (a narrow exception for these two folders).
- VTRegisterVideoDecoder needs VTRating > 200 to win over Apple's. Test: tools/plugin_test.sh (owner), result build/plugin-test.txt; BLADE_VIDEO_LOOK=1 stops before any work.
- 12:51: first run through macOS's video system: started, 60 of 60 pictures of the small clip, same sum as macOS's decoder, 0.85 ms each (macOS 1.07). The test said FAIL only because
  the plug-in did not list the property "using hardware"; added, and the test now judges by who started. 1920x1080 through the plug-in: still to run.
- 12:52: ALL PASS through macOS's video system in the test program, "decoded by THE CHIP": 640x368 (0.86 ms, macOS 1.09) and 1920x1080 (6.00 ms, macOS 7.80; includes the test's own sum over
  every pixel). Next: `tools/plugin_test.sh films` (six real films from macOS, other encoders and odd sizes; build/clips), then `tools/install_video.sh` (refuses without that pass,
  takes the plug-in out again if macOS does not use it; tried on a pretend folder only).

## 2026-12-22 12:54 Step 3: films ALL PASS, but NOT installed: macOS did not load the plug-in from the folder
- tools/plugin_test.sh films: ALL PASS (six real films, plug-in c8480f79bc45e32d), given to macOS by the test program itself.
- tools/install_video.sh: the helper went on using the processor, so the installer removed the plug-in again (build/install-video.txt). /Library/Video/Plug-Ins is empty.
  The same happens in the test program when it names a folder (VTRegisterVideoDecoderBundleDirectory), so it can be studied without installing.
- **Why the folder is ignored (very likely):** VideoToolbox gives /Library/Video/Plug-Ins to CoreMedia with option bit 0, which goes with kFigRegistryAppleCodeSignRequirement ("anchor apple", or
  Apple-issued with an identifier com.apple.*). Our bundle is signed by nobody. Read from the code; the place of the check itself was not found. The installer cannot work as it is.
  Other way in: BladeMetal.bundle is already loaded in the helper and could register the decoder with VTRegisterVideoDecoderWithInfo, as the test program does (untested there).
- **Safari draws without our driver (proven by the log):** `com.apple.WebKit.GPU deny(1) file-map-executable /Library/GPUBundles/BladeMetal.bundle/Contents/MacOS/BladeMetal`.
  Its rules allow reading that folder, not running code from it. So Safari's graphics process has no Metal: a likely cause of the lag and of WebGL = null.
  Idea: our kernel allows running code from /Library/GPUBundles (root-owned files only) for WebKit.GPU only. Not written; ask the owner first. Opening BladeGPU may be refused next.

## 2026-12-22 13:01 Kernel surface-mount-x_i0ezr8 staged, not yet started: Safari's graphics program may use our driver
- rootprobe/darwin27/safari_gpu.inc: only com.apple.WebKit.GPU (Apple's platform binary) may run root's files in /Library/GPUBundles/BladeMetal.bundle/Contents and open the BladeGPU service.
  Log lines "blade-safari: runs ..." / "may not run ...". tests/test_safari_gpu.py: 16 cases. Tests: 209 run, the same 3 failures and 85 errors as before.
- To check after the restart: BladeMetal loaded in WebKit.GPU, sandbox denials, WebGL and the speed page (build/safari-test). Next obstacle could be the sandbox's filter on method numbers.
- The owner agreed to the exceptions and to register the video decoder from the graphics driver afterwards (step 2, not begun).

## 2026-12-22 13:04 surface-mount-x_i0ezr8 runs: BladeMetal loads in Safari's graphics program, but found no GPU
- Cause: Mesa's door to the kernel opens /dev/null (read and write) only for a file number; Safari's sandbox forbids it. Shown with Safari's own rules around build/video-caps.
- Fix in the driver, not in the rules: gpu_payload.for_safari opens /usr/lib read-only. Under Safari's rules: 0 devices before, 1 after. In every later kernel build.
- tools/install_driver.sh puts that one file in place without a new kernel (tries it on the chip first, --undo). Owner to run. Open: the sandbox's filter on method numbers.

## 2026-12-22 13:13 SAFARI DRAWS WITH THE GPU (kernel surface-mount-x_i0ezr8 + driver file 195b53219ca2, installed by the owner)
- com.apple.WebKit.GPU has the driver loaded and BladeGPU open. About 45 s of processor time in the first half minute (setup), then 1-3%.
- Speed page (build/safari-test/after-gpu.txt; before -> now): canvas 38 -> 60 fps, WebGL none -> WebGL 1.0, JavaScript objects 733 -> 442 ms, loop 222 -> 185 ms, scroll 60 -> 60,
  longest pause in any part 60 ms (2.8 s once, soon after a start). One run each; the earlier run was with other load, so the JavaScript gain is not surely from this.
- Still: 915 refused sigaltstack calls in 6 minutes and a refused texture log (harmless, cost unknown); H.264 "efficient: false", as video is still decoded by the processor.
- Next (agreed): register the H.264 decoder from BladeMetal, in Safari and in the shared helper.

## 2026-12-22 13:19 H.264 in Safari through our driver: built and rehearsed, not yet run on the chip or installed
- BladeMetal offers the decoder (BladeVideo_Register, rating 400) only in com.apple.WebKit.GPU and VTDecoderXPCService (tools/metal_bundle.py, "bladeVideoOnce"). Without that addition the
  rebuilt driver is byte for byte the installed one. The video files are not in the kernel's payload; a later kernel's driver has the hook and does nothing without them.
- The switch for Mesa is private now (video/plugin/system.c gives the decoder's copy its own getenv); setenv is gone. After a chip failure the decoder refuses until the program ends.
- video/safari_box.c puts a test program under Safari's own rules (without the method-number filter): the decoder loads, finds the engine, and refusing falls back to macOS's decoder.
- tools/install_safari_video.sh: eight clips on the chip under those rules, then five files, then metal-check; undoes itself on failure, --undo. Owner to run.
- Trap: a signed file built again in place is killed ("Code Signature Invalid"): remove it first.

## 2026-12-22 13:22 SAFARI DECODES H.264 ON THE CHIP (installed by the owner with tools/install_safari_video.sh; same kernel, no restart)
- Installer: eight clips under Safari's rules, every pixel equal; metal-check fine. In Safari (13:21): "the chip decodes 1600x600" from WebKit.GPU, libblade_video.dylib loaded there.
- Test pages build/safari-test/video (Siri film 1600x600, 30 a second): 357 pictures shown in 12 s, picture moves, no error, 25 of them more than 50 ms after the one before.
  Safari's graphics program 11% of a core. mediaCapabilities 1080p: H.264 efficient true (was false); VP9 smooth but not efficient; HEVC not efficient.
- **WindowServer takes 63% of a core while this one video plays**, not compared with before; next thing to look at. The shared helper (QuickTime) was not seen using the chip yet.
- Untested: YouTube and other sites' H.264 (streams in pieces, size changes, seeking), 1080p and 4K in Safari, long play. Next format: VP9.
- 13:26 WindowServer, screen 2400x1600: 67% of a core while the film plays, the same at 800 and at 200 wide; 17% when it is stopped. So a fixed price per screen change, not per pixel.
  tools/look_windowserver.sh (sudo, sample) shows where the time goes; owner to run.

## 2026-12-22 13:40 WindowServer's load: cause found, kernel surface-mount-agunwpq7 built and staged (FLAT f10a09ec), NOT STARTED
- **Corrects 13:26:** the film at two sizes had the same source, so it did not show "not per pixel". A 200x75 box changing colour in Safari (2400x1600 screen): 30 a second 67% of a core,
  60 a second 106%, nothing moving 17%: about 15 ms of processor time for each new picture. The film (30 a second) 69%: video is not the cause.
- **Where (exact thread times, ps -M, 60 a second):** eight helper threads take about 85% of it, mostly in the kernel, with about 33,000 thread switches a second. `sample`: they run
  CoreDisplay DisplayPipe::AddEOTF > dispatch_apply > CombineLUTs > Display::CurrentHeadroom (one lock), under BuildTransactions, for every picture.
- The rounds are the length of macOS's gamma table: 256, CoreDisplay's _get_gamma_count default when the framebuffer has no IOFBGammaCount (CGDisplayGammaTableCapacity says 256).
  Not the 1024 in our pipe's capabilities. Our pipe ignores the table (selector 11 only answers success).
- **Change (tools/metal_bundle.py, PANEL):** IOFBGammaCount = 16 (blade-gamma=N, 0 leaves it out). "blade-wsaa: N" in the log: the state WindowServer reports, 40 lines at most.
- Open: why the table is made anew each time. Suspect, NOT shown: DisplayPipe::Commit marks all colours as changed while the framebuffer's WSAA state is 2 to 4 (changing over).
- **The first build of it, surface-mount-q5q9rygj, was FAULTY and never offered:** tools/gpu_payload.py changed Mesa (for_safari) after its signature was renewed, so the kernel would have put
  a graphics driver with a stale signature into macOS (possibly no picture). Now for_safari comes first, and build() stops unless codesign --verify passes for every program file.
  It lies in build/faulty/. The kernels from before for_safari (up to x_i0ezr8) do not have the fault.
- The driver's files unpacked out of the finished kernel: all signatures good; all are the installed ones, except Mesa, which differs in the signature only. The decoder's four files are not touched.
- Going back to x_i0ezr8 or older rewrites the driver with their own files: Safari then draws and decodes on the processor until install_driver.sh and install_safari_video.sh are run again.
- Tests: 211 run, 3 failures, 85 errors, 10 skipped (the same old ones). After the start: tools/ws_load.sh (before: 67 / 106 / 17%), sudo bash tools/screen_log.sh.
- A tool to read WindowServer's memory was refused by the permission check; not used.

## 2026-12-22 13:46 WORKS: WindowServer's load is less than half (kernel surface-mount-agunwpq7, installed by the owner, running)
- IOFBGammaCount 16 is live. tools/ws_load.sh, before -> now (a few minutes after the start, two runs): box 30 a second 67 -> 40, 30%; box 60 a second 106 -> 44, 48%; nothing moving 17 -> 2, 9%.
  The film: 69 -> 29%; 351 pictures in 12 s, 16 late by more than 50 ms (before 357 and 25); decoded by the chip.
- `codesign --verify` on BladeMetal inside the bundle complains of missing resources; the file is the built one and passes by itself. Harmless.
- metal-check, started by me two minutes after the start (load 38), printed no result; probably cut off by my 60 s limit, not shown. To be run once more by the owner.
- blade-wsaa lines not read yet (sudo bash tools/screen_log.sh).

## 2026-12-22 13:55 VP9 on the chip: decoder written, NOT yet run on the chip
- video/vp9.h (headers), decode.c (blade_decoder_vp9), vp9_check.c, tests/test_vp9.py (passes), tools/vp9_test.sh (the owner's chip test).
- Clips and the right pixels were made by Safari itself (makevp9.html, refvp9.html); macOS gives ordinary programs no VP9 decoder (-12906).
- Found by reading Mesa 26.3.1 and libvpx: VP9 needs 19 memory areas (we allowed 16); no old motion data after a key picture.
- Known limits: profile 0 (8 bits, no HDR); size changes only at a key picture. Mesa picks the loop filter's step from the picture's level, not each segment's: could be slightly wrong in some films.
- Next: chip test, then the plug-in for Safari (how WebKit picks a VP9 decoder is still to be read), then real sites.

## 2026-12-22 WORKS in our check program: VP9 on the chip (owner's run 13:52)
- tools/vp9_test.sh: ALL PASS. 238 VP9 pictures on four clips (640x368, the same with hidden key pictures, 322x242, 1920x1080), every pixel equal to Safari's own decoder; 1080p 1.1 ms each with the copy. H.264 still right.
- Plug-in: BladeVideo.dylib now offers VP9 too. Checked without chip work: macOS asks ours before another VP9 decoder and falls back to that one when ours refuses (10 bits, over 4096).
  macOS asks nobody for VP9 until the program calls VTRegisterSupplementalVideoDecoderIfAvailable, which WebKit does itself.
- tools/install_vp9.sh (--undo) made and rehearsed on a copy; NOT yet run: VP9 through macOS's video system on the chip, in Safari, and on YouTube are untested.
- Tests: 212 run, 3 failures, 85 errors, 10 skipped (the same old ones; test_vp9 is new and passes).

## 2026-12-22 13:58 WORKS: YouTube's VP9 decoded by the chip in Safari
- Owner ran tools/install_vp9.sh (six clips equal under Safari's rules, installed) and says YouTube works. Log of Safari's graphics program: "the chip decodes VP9 854x480", then 1280x720; no failed picture, no refusal, no crash report of Safari.
- Not shown yet: 1080p and more on YouTube, processor load and late pictures during YouTube, long play, other sites. HDR and over 4096 go to Safari's own decoder (the HDR refusal was tested in the check program only).
- Trap: in zsh `log` is a built-in; use /usr/bin/log.

## 2026-12-22 14:01 YouTube at 1080p, measured (kernel agunwpq7)
- The log: "the chip decodes VP9 1920x1080", no failed picture. Average of 24 s: WindowServer 32%, all WebKit programs together 12% of one core; the whole processor 75% idle. Memory 70% free, no swap. Late pictures not counted.
- Not from the video: trustd 48%, mediaremoted 42%, mediaremoteagent 14% and the log programs about 15%: the old loop of refused connections (400 a second) is back, 19 minutes after the start. tools/look_loop.sh saves the log to find the cause.

## 2026-12-22 The trustd/mediaremoted loop: cause found, nothing changed yet
- mediaremoteagent connects to mediaremoted's com.apple.mediacontrol.xpc about 400 times a second. mediaremoted (Swift, near 0x1003b5f48) asks MSVBundleIDForAuditToken for the caller's bundle id;
  nil -> reject("Client has no bundle identifier"). The function looks at the entitlement com.apple.application-identifier, then the Info.plist in the signature. The agent has neither (only "application-identifier"),
  so nil. Each question makes trustd check the signature again (about 8 ms).
- The Intel and ARM versions of that function ask for the same key, the signature checks pass: not the translator. Whether a real Mac loops too is not known; a web search found no report.
- To try (owner): launchctl bootout gui/501/com.apple.mediaremoteagent (until the next login). If good: launchctl disable gui/501/com.apple.mediaremoteagent. No Apple file changed.
- build/loop.logarchive was deleted after reading.
- 14:03-14:09, tried: helper stopped (bootout, by the owner): trustd and mediaremoted 90% -> 0. But the owner then reports: play/pause key does nothing, and Control Centre's button plays but does not pause (volume keys work).
  Whether these worked before is not known for the key. bootstrap alone only registers the helper; I started it with launchctl kickstart (14:08:40): running, and the loop is back. So the helper is the loop's trigger. Do NOT make the stop permanent until pause is explained.

## TO DO LATER (owner, 2026-12-22 14:14: "skip this, add it on the list")
1. **Play/pause key does nothing.** build/media-keys showed that the key arrives (page 12, code 0xcd), so keyboard and driver are fine. macOS's program for it, com.apple.rcd (ARM only, on demand
   through com.apple.rcdevent.matching), had never been started (runs = 0). Next: who should send that event, and why it does not.
2. **Control Centre's Now Playing button plays but does not pause** (reported while mediaremoteagent was stopped; with it running again the owner has not said). Test after a restart.
3. **trustd/mediaremoted loop, about one core** while mediaremoteagent runs. Cause above. Stopping the helper ends the loop, but not to be made permanent before 2 is answered.
- Terminal has Input Monitoring permission for the test: remind the owner to switch it off.

## 2026-12-22 Battery status: driver built, NOT yet run (kernel surface-mount-40w9q1a8, staged in build/trial-26C91)
- Before: macOS saw no battery at all. The controller driver in use (BigSurface-SLS1 1.1.1) serves only keyboard and touchpad; the older BigSurface's battery part needs Lilu and VirtualSMC, which we do not load.
- New: battery/kext (BladeBattery), an IOPMPowerSource beside the keyboard on SurfaceSerialHubDriver. Every 5 s it asks the controller (group 2, target 1, instance 1): 0x01 present, 0x03 state/rate/left/voltage, 0x0d charger;
  0x02 (design, full, cycles) every 5 min. Layouts from Linux's surface_battery.c. Questions only: nothing that changes charging. No good answer = no battery shown; a minute without answers = "not installed".
  Boot argument blade-battery=0 keeps it away. Not in Recovery kernels. Built by tools/battery_kext.py; copy of the old root_mount.py in build/root_mount.py.before-battery.
- Checked: the driver's call lands on getResponse in the finished file; graphics files are the same as agunwpq7's. Tests: 222 run, 3 failures, 85 errors, 10 skipped (the 10 new ones pass, the rest as before).
- Unknown until run: every number, menu bar, charger plug/unplug. This kernel refuses sleep, so at an empty battery macOS cannot put the laptop to sleep: it would just go off.
- Look: pmset -g batt; ioreg -rn BladeBattery -w0; log lines "blade-battery:".

## 2026-12-22 14:24 CRASH at start of kernel surface-mount-40w9q1a8 (battery); cause fixed, new kernel ycn_8uh8 NOT yet run
- Photo: kernel trap while the start-up text ran; the panic screen showed only the message's template, no address. The owner started the USB's kernel (agunwpq7) and is back on the desktop.
- Cause, from Apple's source and the finished file (not from the address): IOKit calls init(OSDictionary *), IOPMPowerSource makes its lists only in init(void). BladeBattery overrode neither, so `properties` was null and the
  first setPSProperty() trapped. Fix: BladeBattery::init(personality) calls IOPMPowerSource::init(), then IOService::init(personality). In the finished kernel vtable slot 0x268 was IOService::init, now BladeBattery's.
- rootprobe/surface_marks.c: the panic screen is cleared first and shows the real message (address, registers) and up to 16 return addresses. Splitting tried in a program; the screen itself is untested.
- tools/install_main.sh no longer keeps a kernel listed in build/faulty as "the one before" (--undo would bring the crash back). 40w9q1a8 is in build/faulty.
- Tests: 224 run, 3 failures, 85 errors, 10 skipped (same old ones).

## 2026-12-22 14:38 WORKS: battery status (kernel surface-mount-ycn_8uh8, on the laptop's drive)
- Owner: "done working". Log 14:35:31: 96%, charging, 3943 of 4127 mAh (new 4948), 12950 mV, 728 mA, 791 cycles. Charger pulled: powerd says Battery Power at 14:36:39; 14:37:53: 94%, -1886 mA (about 23 W), 1:33 left.
- So the missing init(void) was the cause of the crash. The new crash screen has not been needed, so it is untested.
- Not shown yet: charger back in, 100%, low-battery warning, an empty battery, lid closed on battery. Sleep is still refused by this kernel: at empty the laptop would just go off.
- The USB's first choice is still agunwpq7 (no battery) until tools/backup_efi.sh is run.

## 2026-12-22 14:55 Apps that crash: Maps, Find My, Weather, Journal have one cause; kernel surface-mount-d3ut_i53 built, NOT yet run
- Cause (reproduced, read from hao's own fault message on stderr): VectorKit, md::MercatorCameraContext's constructor +0x5d7, `movapd 0x328(%r14), %xmm2` with an address that ends in 8. Intel answers #GP to old-style SSE
  instructions on addresses that are no multiple of 16; Rosetta does not mind (inferred), so Apple's Intel library keeps the fault. hao repairs this in its IntelCommpage kext, which we do not have.
- Fix: rootprobe/sse (decoder and instruction list from hao, MIT licence kept): user_trap's general-protection case carries out that one instruction and goes on. trap.c is compiled again by root_mount.trap_object;
  tools/sse_thunks.py makes the arithmetic routines. Refused as before: debugger watchpoints, single step, unmasked float exceptions, addresses from rsp, AVX. Boot argument blade-sse=0: off.
  Log: "blade-sse: NAME: address not a multiple of 16 at ..." once per place, 16 places.
- Checked: 221 instruction forms x 18 values equal to the chip's own results in a program (tests/test_sse_repair.py); the kernel part (saving and putting back the vector registers) is untested until it runs.
- Tests: 226 run, 3 failures, 85 errors, 10 skipped (the same old ones).
- Sweep, each app open for 8 s in the background: the others opened and did not crash (their windows were NOT looked at). Left out: FaceTime, Photo Booth, Phone, Messages, Mail, Home, iPhone Mirroring, Siri, Automator, Script Editor and a few tools.
- **Shortcuts** does not start: AMFI "Hardened Runtime relaxation entitlements disallowed on System Extensions". Its networkextension entitlement together with the starter's allow-jit and disable-library-validation. Next.
- **corespotlightd / managedcorespotlightd**: an unknown selector in -[SPCoreSpotlightTask _makeSIQueryWithQueryString:queryContext:], then _Unwind_RaiseException calls an unconverted pointer (0x20019008070c10).
  The unwind pointers of all cache libraries (2346) are right in an ordinary process, so not our cache mapping. Open.
- The Razer's list of failing apps was not found in this project.

## 2026-12-22 14:57 WORKS: Maps, on kernel surface-mount-d3ut_i53
- Owner: "it workes". Log 14:55:50: "blade-sse: Maps: address not a multiple of 16 at ... carried out" at 16 places (the log's limit, so other programs do not appear). No crash report of Maps, Find My, Weather or Journal since this start.
- Not confirmed one by one: Find My, Weather, Journal. corespotlightd and Shortcuts are open as above.

## 2026-12-22 17:45 Finger taps on the Dock, slider follows the light (RAN, kernel `surface-mount-r0z035x1`: the owner confirms finger taps on the Dock and automatic brightness)

- The Dock ignored finger taps although WindowServer sent them to it: it takes only contacts of type finger (2), ours were hand (3). IOHIDEventDriver says finger only if the report has "touch valid" (usage 0x47) = 1. `touch/kext/touch_report.h` now has that bit, also on lifting. Tests: `tests/test_touch_report.py`; `touch/TouchRaw.m` shows raw touches in a strip.
- Slider at 100% while automatic brightness had set the light to 78%: the backlight driver now keeps both numbers equal.
- Open: WindowServer 170-260% of a core at 1600x1067 while things move (1-57% at 1200x800).

## 2026-12-22 17:15 Automatic brightness again, three sizes, no 60 Hz (RAN, kernel `surface-mount-9d0js46k`: sizes right, panel read, profile made, automatic brightness decides and learns; seeing it dim and brighten is unconfirmed by the owner)

- Automatic brightness: the sensor was accepted, but DisplayALSManager gives up without the display parameter `usable-linear-brightness` (min, max). The panel driver now publishes it (16 to 1024). Check: DisplayServicesHasAmbientLightCompensation, was 0.
- Dippy: only 1200x800, 1600x1067 and 2400x1600; the 60 Hz code is removed (`rootprobe/refresh.inc` became `rootprobe/panel.inc`, which only reads the description).
- The panel's description began right (00 ff ff ff) and then failed. Now read as Linux does: the place once, then straight on; two fallbacks. Log lines `blade-panel:`.

## 2026-12-22 16:55 Automatic brightness, 60 Hz, sizes, graphics name, colour profile (RAN, kernel `surface-mount-ikdy179n`: graphics name works; 60 Hz not offered, automatic brightness off, panel not read)

Kernel `surface-mount-ikdy179n`; the eight graphics parts are those of `surface-mount-ywmhmi7f`. Nothing below has run on the laptop.

- Automatic brightness: `BladeLightEvents` (light/kext) offers the reading as a HID event service, usage page 0xFF00, usage 4: what CoreBrightness takes for the built-in screen's sensor. Boot argument `blade-autobright=0` leaves it out.
- 60 Hz: `rootprobe/refresh.inc` reads the panel's description (EDID over AUX) and offers 60 only if the panel names a fitting timing. Slower clock (link M/N) or longer wait (VTOTAL), as i915 does. The rate is measured afterwards; wrong: back to 120. `blade-60hz=0` leaves it out. Log lines `blade-refresh:`.
- Sizes (Dippy's list): 1200x800, 1600x1067, 1920x1280, 2400x1600. The last two larger ones are drawn at 3200x2134 and 3840x2560.
- Graphics "UNKNOWN" in About: SPDisplaysReporter looks for screens below the graphics chip. The panel now has the chip as second parent; its path stays. Shown by simulation (an interposed ioreg walk), where the Intel name got its screen.
- Colour profile: the driver publishes `BladePanelEDID` without serial numbers; `tools/panel_profile.py` makes the profile from it. Never publish it as IODisplayEDID: touch goes by the display's present UUID.
- Mac picture: `tools/about_picture.py` makes an app that declares a type for this model with the Surface's picture. In place in ~/Applications; delete the app to undo.

## 2026-12-22 16:50 Photo Booth upside down, ControlCenter crash with the camera (RAN: both work)

Kernel `surface-mount-ywmhmi7f`. Against `surface-mount-4n_6p4tr` only the graphics plug-in and 53 bytes of hao's libhao.dylib differ.

- Upside down: Core Image asks a texture `isDrawable` (is it a window's picture) and turns the picture if so. macOS says it in the texture's description; our plug-in always answered no. Now it passes the answer on (`PLUGIN` in `tools/metal_bundle.py`). Core Image's own plan (CI_PRINT_TREE=1) then has the turn.
- ControlCenter (right side of the menu bar: Wi-Fi, battery, clock): its camera module calls a MenuBarClient function with 48 values, 40 of them on the stack. hao copies 16 unless the values are packed; the last 24, all types, were stale words. Reproduced with a small ARM program: wrong from the 25th value.
- Fix: `tools/translator_fix.py` changes the finished library in place (keeps the layout it already read when there are more than 16 values), called by `tools/more_definitions.py`. The library's build number stays, so finished translations stay valid: ControlCenter's and Photo Booth's come out byte for byte as the installed ones.
- ControlCenter's exact call, against Apple's function: the corrected library takes all 40. NOT tried: ControlCenter itself, and the picture on the screen.
- Known limit, as before: more than about 64 stack values, or a callee whose end is not known.
- Tests: 235 run, the same 3 failures, 85 errors, 10 skipped. New: `tests/test_translator_fix.py`.

## 2026-12-22 16:20 Photo Booth without video (RAN: video, but upside down)

Kernel `surface-mount-4n_6p4tr`; only the graphics plug-in changed against `surface-mount-r8ujql9a`.

- Seen by the owner on r8ujql9a: Photo Booth opens and stays open, no video. The camera's pictures do reach it.
- Cause: Core Image refused each picture ("texture usage must include MTLTextureUsageShaderWrite", "The destination is nil"). macOS asks for a window's picture with usage 0 (unknown: anything); our plug-in made that "read and draw" and said so.
- Fix (`PLUGIN` in `tools/metal_bundle.py`): usage 0 on a surface now includes writing, for five formats (not BGRA8 sRGB) and not in WindowServer. A later user of the surface that only reads or draws gets the same texture.
- Tried privately, stopping before the chip: the installed plug-in gives both messages, the new one neither. NOT tried: the drawing itself, and Photo Booth.
- Tests: 233 run, the same 3 failures, 85 errors, 10 skipped.
- Open, found on the way: ControlCenter crashed 21 times between 15:42 and 16:05, around uses of the camera, also with the kernel before; it starts again by itself. Swift's metadata check, reached from MenuBarClient+0x7231, jumps to 0xa9125bf6a91157f5, which is ARM code read as an address. Not fixed.

## 2026-12-22 16:10 Photo Booth's effects, slower light readings (RAN: Photo Booth opens; light sensor works, 20,282 lux with a torch)

Kernel `surface-mount-r8ujql9a`. The one before (`surface-mount-tyjmm7uz`) ran: camera works in QuickTime Player, brightness slider works (both seen by the owner), light sensor reports, but always 0 lux and 200 times a second.

- Graphics plug-in: passes on the compiler options Core Image adds, and says what a stitchable function takes and returns (`metal/function_facts.h`, read from the library's RFLT/AIRR block; input numbers as Apple's own code gives them: struct 29, value 18, pointer 28, texture 2, sampler 3).
- Tried privately with the finished plug-in, not installed, stopping before anything went to the chip: FishEye, Stretch and MirrorEdge compile; complete pictures with a plain filter, FishEye and MirrorEdge are planned and their pipelines built. NOT tried: drawing them, and Photo Booth itself.
- Light sensor: asks for a reading every 200 ms; publishes the raw report (`BladeLightRaw`) and the highest value (`BladeLuxHighest`) to find out why it says 0.
- Tests: 232 run, the same 3 failures, 85 errors, 10 skipped. New: `tests/test_function_facts.py` (also 40,000 damaged files under address and undefined-behaviour checks).

## 2026-12-22 15:35 Camera pictures and light sensor, second try (RAN: camera works)

Kernel `surface-mount-tyjmm7uz`. The first one (`surface-mount-831wgheb`) ran: macOS listed the camera but no picture came, and the light sensor answered but sent no reading.

- Camera: the USB library of 27.3.1 sends two numbers when it asks for a buffer (request 10); our USB driver is 26.7's and accepted one, so every request was refused. `usb_buffer` in `tools/collection_probe.py` lets both request lists take two (only for build 26C91). Every other request of the library has the counts the driver expects.
- Light sensor: this controller counts its lists of choices from 1 though its description says 0. We had written "send nothing" and an undefined power state; now "send all" and "full power". If nothing comes in ten seconds the driver asks once for regular readings.
- Tests: 230 run, the same 3 failures, 85 errors and 10 skipped as before.
- The log helper is now `tools/apple_log.py`; `tools/read_log.py` is again the older script of that name.

### Photo Booth closes when opened: cause (fix: section above)
Its FishEye and Stretch effects take the first kernel of `[CIKernel kernelsWithString:]`, and that list is empty: no Core Image kernel written as text compiles on our driver. Two gaps in the graphics plugin:
1. `xcmCompileArguments` drops `additionalCompilerArguments` (Core Image sends two `-D` settings there). With them put into the text by hand it compiles.
2. `XcmFunction` has no `returnType` and `arguments`. For these functions Apple asks its compiler service, which wants a real GPU plug-in and aborts without one. The same facts are in the compiled library's `RFLT` block (a flatbuffer marked `AIRR`: names and types); it needs a decoder that builds the objects. Work files: `build/photo-booth-work`.

## 2026-12-22 15:20 Camera and ambient light sensor: kernel surface-mount-831wgheb built, NOT yet run
- **Camera** = USB (UVC) 045e:0c1e: interfaces 0/1 colour, 2/3 infrared. macOS sees it on USB; AVFoundation lists no camera. UVCAssistant runs, starts its search (setupMatching) and finds nothing: it searches IOUSBHostInterface with
  the property CameraAssistantBundleID (constant in UVCFamily), which Apple's UVCService.kext writes in its probe (read in the KDK's copy: it sets the properties and returns 0). Our kernel has no UVCService.
  Fix: camera/kext BladeCamera writes the same properties on interfaces 0 and 1. No DriverKit needed. Not known: whether pictures then flow.
- **Light sensor**: light/kext BladeLight asks the controller (group 0x15, instance 6, from Linux's surface_aggregator_registry, not yet seen here), parses the HID description, sets reporting state and power, registers for the reports.
  Results in the registry without sudo: `ioreg -rc BladeLight -l` (BladeLightState, BladeLux in thousandths, BladeLightDescriptor6, BladeLightFeature). macOS does NOT use the reading yet: auto-brightness is the next step
  (Apple's x86 AppleHIDALSService.kext + AppleHIDALS.plugin take a HID light sensor, usage 0x20/0x41, vendor 0x05ac or LG).
- **Brightness**: rootprobe/backlight.inc is running ("native backlight set to 166"); whether the slider changes the picture has not been confirmed by the owner.
- Boot arguments blade-camera=0, blade-light=0. Tests: 229 run, 3 failures, 85 errors, 10 skipped (the same old ones). Checked in the finished kernel: eventReceived in vtable slot 266 as in the keyboard's driver; graphics files unchanged.
- To read UVCAssistant's log ("compose failure"): take senderProgramCounter from `log show --style ndjson` and look the format string up in the x86 cache.

## 2026-12-23 Speed at 1600x1067: kernel surface-mount-160isycr (FLAT eea07691)
- Measured (ws_load.sh, 1600x1067): box 30 a second 497% of a core, 60 a second 501%. The "nothing moving 293%" beside it was wrong: Terminal was drawing. Truly still: idle (sample, 4 s).
- Read in CoreDisplay's code: RunFullDisplayPipe makes a colour table of min(16384, the device's maxTextureWidth1D) entries times 3, on all threads, one lock. Ours answered 16384 (checked with a program).
  That it is remade for EVERY picture is taken from the earlier drag sample (33 of 43), not counted here.
- Change: CoreDisplay inside WindowServer is told 256 (tools/metal_bundle.py, xcmDev_maxTextureWidth1D). Tested with a stand-in library; not on the screen. Exact for 8-bit; with Night Shift and a plain 2.2 profile the darkest shades up to 6 of 255 off (computed).
- Open: Commit marks all colours changed while the WSAA state is 2 to 4. The state arrives as 'wsrv', not 'wsaa': the old blade-wsaa line could never show it. Corrected; read it after the start (sudo bash tools/look_speed.sh).
- Tests: 244 run, 3 failures, 85 errors, 10 skipped (the same old ones). Only gpu3.z (BladeMetal) differs from r0z035x1.

## 2026-12-23 02:00 WORKS: 1600x1067 needs a fifth of the processor time (surface-mount-160isycr installed by the owner, running)
- tools/ws_load.sh at 1600x1067, before -> now (one run, 3 minutes after the start, load 33 from start-up): box 30 a second 497 -> 69% of a core; 60 a second 501 -> 114%; nothing moving 14%.
  The page's 539 changes are its own count, not pictures seen on the screen. How it feels: owner to say.
- Shown: the only state macOS ever sent is 'wsrv' 80000013 = To_Accelerated + Transactional ("changing over"); 1 (running) never came. So Commit marks all colours changed for every picture, at every size.
- Next for speed: what ends that state. CoreDisplay's _displayConnectChange sets the "finish at the next update" mark (MPPriv+0x3e4) when the state is 0x13, and UpdateWSAAState then sends 0x11.
  Our screen driver never sends a connect-change notice; whether that is the missing piece is NOT shown.

## 2026-12-23 Bluetooth and AirDrop: findings (nothing built yet)
- Chip: Wi-Fi 8086:2723 (AX200 firmware cc-a0), Bluetooth USB 8087:0029; IntelBluetoothFirmware attached. blade-bt=0 is still on.
- 27.3.1's bluetoothd has an Intel slice (cdhash 77adffdf..., so the 26B131 changes in bluetooth.inc do not touch it). The same places, read by hand: maker compare 0x102c36, connection "PCIe" 0x16d382,
  BlueTool "boot" call 0x3a5ca5 (to be confirmed), "no Apple chip" 0x1f8bf6 or 0x1f8c09 (not decided).
- github.com/Ersiter/Eric-BlueToolFixup (2.8.1, 7 Dec 2026): byte patterns for bluetoothd of macOS 14 to 27 with Intel chips (LE advertising, scan, address). It is a Lilu plug-in; we would only use the patterns.
- CORRECTION: AirDrop on Intel exists. github.com/Ersiter/Eric-AirportItlwm: boot argument -itlawdl, experimental, table names our chip 2723 and macOS 27; transfers seen on BE200 only. kgp's
  AirportItlwm-Tahoe 2.1.0 Beta 1: both directions on BE200 and AX210. Our Fix31 driver does NOT have it (no -itlawdl in the file). Bluetooth LE must work first. No report with AX200 or with macOS 27.
- WSAA: only a wake of the display (displayDidWake) or an "online" connect change marks the state as to be finished; the next picture then sends 0x11. Test without a build: display sleep and wake.
- 02:11: `pmset displaysleepnow` does nothing: macOS holds the screen for asleep already (IODisplayWrangler, framebuffer and AppleBacklightDisplay all at power state 0, no activity tickle since the start). So the wake that ends
  state 0x13 never came. Next: tools/wake_test.sh (owner), then find why the wrangler gets no tickle at the start or from keys and touch.

## 2026-12-23 02:20 Bluetooth on the Surface: built, NOT yet run (surface-mount-qlxt1_34)
- rootprobe/darwin27/bluetooth.inc: 19 changes for 27.3.1's bluetoothd (its Intel half runs; hash 77adffdf...), each checked against the installed program by tests/test_bluetooth.py. blade-bt=1 is now in the start-up arguments.
- bluetooth/kext (BladeBluetooth): IOUSBHostDevice::deviceRequest goes through it; it gives the chip a random address before scans and advertisements. Likely cause of the Razer's loop
  ("LE_Scan STATUS 718" = 700 + 18, HCI "invalid parameters", which the standard asks for when no random address is set). Inferred, not proven.
- bsd/vm/vnode_pager.c: changed pages of bluetoothd are thrown out before APFS reads their compressed 64 KiB block again (Eric-BlueToolFixup's finding: SIGBUS otherwise).
- After the start: sudo bash tools/look_bluetooth.sh. Way back: install_main.sh --undo, or blade-bt=0.
- Left out: Eric's resolving-list translation (known devices with changing addresses may not be recognised) and spatial audio.
## AirDrop: state of the research
- The ready test driver of 16 November must NOT be used with -itlawdl: panic at start-up, reported by three people (Eric-AirportItlwm issues 6 and 10). To do: build the source (private/ersiter/airportitlwm, 4b7d667, 21 Dec) for
  Tahoe with our compiler; MacKernelSDK 3f750085 is in it (owner's OK). Check first whether issue 6 (setCOMPANION_SKYWALK_IF_CREATE) is fixed there.
- macOS 27 lacks awdl_d2d.bundle for Intel (DeviceToDeviceManager.framework has no PlugIns folder; mDNSResponder loads it). Apple's signed one is in macOS 26.7.x; our translator file list could serve it. Never commit it.
- rapportd is in blade-skip; AirDrop may need it.

## 2026-12-23 02:40 Bluetooth WORKS (owner, surface-mount-qlxt1_34); AirDrop: driver compiled, nothing run yet
- bluetoothd: one process since the start, 0.1% CPU, about 9 log lines a second. Devices and sound tried: not known.
- tools/airportitlwm_build.py compiles private/ersiter/airportitlwm (4b7d667) without Xcode: 85 files, author's vtable check against OUR IO80211Family 25G342: 0 misaligned in 4 classes.
  Both start-up panics of issue 6 are handled in this source (address taken as a pointer; registration records freed in the wrong zone). Read in the code, not run.
- BLADE_WIFI=awdl bash tools/trial_translator.sh builds a kernel with it; trial_stage.py then adds -itlawdl and takes rapportd out of blade-skip (ARM-only, needs the translator). Without BLADE_WIFI: Fix31 as before.
- CORRECTION: awdl_d2d.bundle is in 27.3.1 (DeviceToDeviceManager.framework/PlugIns), but its program is ARM only, while mDNSResponder runs its Intel half and cannot load it. Needed: Apple's Intel one of 26.7.3,
  served by translator.c in place of that file. translator.c answers only for /usr/lib and /usr/libexec now: one more folder to add. Source: SimpleBCM fcec84c Resources/GoldenGate/EAPOLPayload.hpp.gz (284 KB); check Apple's signature. Asked the owner.

## 2026-12-23 02:40 AirDrop kernel built: surface-mount-24osrcbn (NOT installed, NOT run)
- Wi-Fi driver compiled here from Ersiter's source + -itlawdl; rapportd no longer skipped; Apple's Intel awdl_d2d of 26.7.3 (Apple's signature checked, a damaged copy is refused; sha256 31b8b573...) given by translator.c in place of 27's ARM-only one (blade_tr_d2d).
- clang 22 needs `-mllvm -disable-atexit-based-global-dtor-lowering`: otherwise global destructors go through ___cxa_atexit, which the kernel does not have. All 1145 symbols found; vtables 0 misaligned.
- EFI 8b893f7a..., FLAT 1e28ad37... (124.6 MB, was 119.9). gpu0-7 as before, Bluetooth hook in place.
- Open: whether mDNSResponder accepts the plug-in; whether AWDL works on an AX200 at all (no report found). After the start: sudo bash tools/look_airdrop.sh
- Way back: install_main.sh --undo (surface-mount-qlxt1_34), or the stick.

## 2026-12-23 03:00 Fan: BladeFan written (NOT run)
- The owner: laptop hot, fan hardly moves. Nothing in macOS ever told the Surface's controller a mode. BladeFan (battery/kext, beside BladeBattery) reads the processor's package sensor every 5 s and sends the controller's mode:
  1 normal, 3 from 58 C, 4 from 70 C, back down one step after a minute below 62 / 50. Command group 3, instance 0, command 3 (Linux surface_platform_profile.c, MSHW0123; BigSurface sends the same). Never a fan speed.
- NOT KNOWN: whether the mode moves the fan on this model (BigSurface's author saw no effect on older ones), and whether it also allows more power, so more heat. tools/fan_test.sh shows it; the fan's speed is asked for too, Linux does not list it here.
- Boot argument blade-fan=0: off. sudo sysctl debug.blade_fan_held=N holds a mode, 0 is by temperature.
- Trap found before any run: SYSCTL_INT with the kernel's own headers sets CTLFLAG_PERMANENT, and sysctl_register_oid() from a driver panics on it. Defined by hand; tests/test_fan.py watches.
- Tests before this: 250 run, 3 failures, 85 errors, 10 skipped (all old ones, 4 more tests than before).
- 02:45 fan kernel surface-mount-rqdh4qsj staged in build/trial-26C91 (EFI 3e36e67c, FLAT f743ad34): qlxt1_34 plus BladeFan, old Wi-Fi driver, no -itlawdl. Stick backup of qlxt1_34 made by the owner 02:34. Next: the same with BLADE_WIFI=awdl.

## 2026-12-23 02:47 The fan follows macOS (measured, surface-mount-rqdh4qsj installed and running)
- fan_test.sh: mode 4 held 7640-7950 turns a minute at 47-61 C; mode 1 let it fall from 7425 to 4459 within 20 s at 45 C. The controller tells the speed on this model (Linux does not list it).
- Good kernel now: surface-mount-rqdh4qsj (Bluetooth + fan). Not known: noise the owner likes, battery cost of modes 3 and 4.
- AirDrop kernel with the fan is being built (BLADE_WIFI=awdl).

## 2026-12-23 AirDrop + fan kernel staged: surface-mount-c58pcurz (NOT run). Way back: --undo gives surface-mount-rqdh4qsj. Then: sudo bash tools/look_airdrop.sh

## 2026-12-23 03:00 AirDrop, first run (surface-mount-c58pcurz, AX200): link up, AirDrop itself not working yet
- Works: starts, no panic, Wi-Fi active on en0; awdl0 and llw0 exist and are up; an Apple device nearby is heard (539 sync frames, 28 multicast data frames, mDNS answers over awdl0); "AirDrop's plug-in given", mDNSResponder calls the AWDL transport.
- build/airdrop-look.txt of 02:52 was made BEFORE the restart (old kernel): not evidence. The script now stops when -itlawdl is not running.
- Fault: rapportd killed at every start (OS_REASON_EXEC, every ~10 s): "Hardened Runtime relaxation entitlements disallowed on System Extensions". AMFI: an entry of _systemExtensionEntitlements together with allow-jit or
  disable-library-validation, which hao adds. rapportd has com.apple.developer.driverkit.userclient-access. Shown with a do-nothing program: with it killed (137), without it runs.
  The only programs with such an entry: rapportd, centaurid, wifiFirmwareLoader, xprotectd, eslogger: four of them are/were in blade-skip.
- Change: translator_files.WITHOUT / drop(): our slice of rapportd is signed without that one permission. Apple's file and AMFI's rule are not changed. NOT run yet.
- To watch: unicast data received over awdl0 is 0 so far, 190 frames waited for a common channel (home channel 64, link on 6).
- 03:10 surface-mount-0zfm2peb staged (rapportd without the driver permission), NOT run. Before it: sharingd had no TCP door open and did not announce _airdrop; the phone did not see the laptop.
- 03:02 the owner tried again WITHOUT a restart (up since 02:53, still c58pcurz): phone does not show the laptop. With the AirDrop window open sharingd now has 1 TCP door open on awdl0 and _airdrop is announced; plug-in loaded in mDNSResponder. rapportd still killed (old slice). Unicast received still 0; 11 of 245 sent frames confirmed heard.

## 2026-12-23 03:10 AirDrop postponed by the owner; state for later
- surface-mount-0zfm2peb is running: **rapportd now runs** (one start, never exited; before: killed 45 times). The phone still does not show the laptop (tried within 3 minutes of the start).
- New with it: **33 unicast data frames received** over awdl0 (always 0 before), 21 sent. So the phone talks to the laptop directly. Next to look at: do its TCP connections to sharingd's door on awdl0 get answered in time?
  The common channel is one slot in 16 (home channel 64, link on 6): a home network on channel 6, 44 or 149 is worth a try before any code. Then the TLS part of sharingd (its log is empty: private).
- Bluetooth discovery is there: bluetoothd scans for AirDrop. Saved: build/airdrop-later/ (not published).
- `--undo` now gives surface-mount-c58pcurz. surface-mount-rqdh4qsj is the good kernel without AirDrop.
- Wi-Fi with this driver: 6 of 6 pings to the router, 2.8 ms on average; speed not measured.

## 2026-12-23 Wi-Fi drops: back to the older driver, kernel surface-mount-b_bwomhk (FLAT a6e88350), NOT run yet
- Owner: Wi-Fi disconnects at random. configd's "en0 link" lines: with the AirDrop driver (since 02:53) a drop every few minutes, 0 to 41 s each; six between 10:48 and 10:54.
  With the older one (Fix31) on 22 December, 14:36-16:57: every 15 to 45 minutes, 3 to 15 s each. 17:16-01:41 has no lines at all, so nothing is known of it.
- At the drops looked at, AWDL is on (home channel 64, listening on 6). That it is the cause is a fit in time, not proven. The driver's own reason is not known.
- b_bwomhk: without BLADE_WIFI: Fix31, no -itlawdl, rapportd skipped again; has the cache number fix, the corrected blank-line check, and the fan.
- New: tools/look_wifi.sh (sudo, read only): the drops since the start and the driver's own lines, to find the reason of the older driver's drops.

## 2026-12-23 Screen sleep, kernel surface-mount-_sybfih2 (FLAT cad493d4), NOT run yet
- tools/wake_test.sh on b_bwomhk (11:03): the display wrangler goes 2 (since the start) -> 4 with "somebody is here", 1 with displaysleepnow, 4 again. The owner saw nothing: our framebuffer and backlight are not in its power tree (state 0 throughout).
  WindowServer's state 0x13 did not end with it: that needs the framebuffer's own wake, still open.
- No input reached the wrangler since the start (HIDIdleTime = time since boot): IOHIDFamily leaves it to hidd when an IOHIDEventService client listens, and 27's hidd does not do it.
- Change 1: IOPMrootDomain::displayWranglerNotification -> blade_screen_power (rootprobe/backlight.inc): panel switch (PP_CONTROL bit 2) and strength off, back in reverse. blade-screen-off=0 switches it off.
- Change 2: collection_probe.input_wakes: 3 bytes in the collection's copy of IOHIDFamily (ShouldPostDisplayActivityTickles), so keyboards and pointers count; BladeTouch calls requestUserActive for a finger. At most twice a second.
- Safety: the screen goes dark only after input has reached the wrangler once since the start.
- Test after the install: tools/screen_off_test.sh (sudo): dark, a key wakes it, by itself after 40 s. Times are macOS's: 10 minutes on the charger, 2 on battery.
- Firmware tables name PNP0C0D (lid), PNP0D80 and INT33A1 (idle sleep, "modern standby"). Whether S3 exists is not known; the start-up log has no "sleep states" line. Full sleep stays refused.
- Next: lid (screen off when closed), then what a low-power idle would need.
- Tests: 258 run, 3 failures and 85 errors, the old ones. Wi-Fi on b_bwomhk: no drop in the first 11 minutes.

## 2026-12-23 11:23 WORKS: the screen goes dark and a key wakes it (surface-mount-_sybfih2, running since 11:18)
- Owner: "screen went fully dark and key woke it". build/screen-off-test.txt: wrangler 1 when asleep, woken by input after 9 s, 4 again. Input reached the wrangler from 11:19:15 on (89 times by 11:21).
- Not checked: the trackpad and a finger as waker, the 10 and 2 minute times, a film keeping it on.
- Wi-Fi after this start: link only at 11:21:36, 2.5 minutes after the first look (2 s the start before). Whether it joined by itself is not known.
- Kernel surface-mount-ho0aikf8 (FLAT 532f684f) has it; tests: 261 run, 3 failures and 85 errors, the old ones; try it with tools/lid_test.sh.
- Lid, NOT run yet: lid/kext BladeLid reads _LID of LID0 (PNP0C0D) once a second; closed: light out and the wrangler asked to idle; open: light on. macOS is not told of a lid. A lid that reads closed from the start is not believed;
  a key or the trackpad 3 s after closing puts the light on again. blade-lid=0 leaves it out. The reading is the property LidOpen.

## 2026-12-23 11:32 WORKS: the lid (surface-mount-ho0aikf8, running since 11:29)
- Two closings, 11:31:34 (9 s) and 11:32:22 (12 s): the firmware reports each change at once, the wrangler goes 4 -> 1 on closing and 1 -> 4 on opening, no key pressed in the test (build/lid-test.txt).
- Wi-Fi joined 2.6 s after the first look this time. No drop so far; on for a few minutes only.
- The laptop itself stays awake with the lid closed. Next: what it uses then, and what can be lowered.

## 2026-12-23 11:37 Measured: 24 W doing nothing, with the lid open or closed
- **WRONG, corrected 12:30: the 24 W are a fault of tools/power_test.sh** (a 64-bit number below zero went through floating point: only 0 or 2048 mA could come out). The readings only say "more than 1024 mA", about 12.7 W. True: see 12:30 below.
- tools/power_test.sh on battery (surface-mount-ho0aikf8): 23.9 W lid open, 23.7 W lid closed, 42-45 degrees, fan 3000. The screen's light hardly counts at its present strength.
- The owner: the NVIDIA chip is switched off in the BIOS (it is not on the PCI list). It is not the cause.
- Our kernel only halts an idle processor (C1): XNU leaves deeper rest to X86PlatformPlugin, which does not run here. How much of the 24 W that is: not known.
- Built next, off at every start: rootprobe/deep_idle.inc in pmCPU.c (MWAIT, levels 1 to 4: C1E, C6, C8, C10), debug.blade_idle to set it, debug.blade_power (administrator only) for the energy and rest counters.
- Kernel surface-mount-kzncgyxf has it (staged, NOT run); try it with tools/idle_test.sh (sudo).
- NVIDIA, wanted by the owner: github.com/nullmoth/nvidia-macos-driver, in our kernel's collection, used only for heavy apps. From its pages (2026-12-23): GPL-3.0 with source; x86_64; macOS 15.5+ and 26, macOS 27 is not named;
  RTX 30 laptop chips "Pending" (untested by them); idle deep sleep on laptops (nvrtd3=1) is experimental and off; nothing is said of a chip without a screen. The chip's exact model here is not known.

## 2026-12-23 11:50 WORKS: deeper rest, all four levels (surface-mount-kzncgyxf, tools/idle_test.sh, on the charger, one run)
- Package 5.2 W halted, 5.3 / 4.6 / 5.0 / 4.2 W at levels 1 to 4; cores 1.7 -> 0.6 W; the chip's estimate of the whole laptop 16.3 -> 14.3 W. No freeze.
- The package itself never rests, not even C2, at any level; the firmware's limit (0xe2 = 0x74008008) is not what stops it as far as read. Graphics 1.3-1.5 W throughout.
- Tests: 263 run, 3 failures, 85 errors: the old ones. Next: let the graphics rest (blade_gpu.inc holds it awake with 0xa278 and 0xa188 from the start), then the SSD and Wi-Fi links, then the lowest settings under a closed lid.
- 02a824e published. tools/save_efi.sh (the whole EFI partition and a clean Surface EFI folder, kept private) and docs/SURFACE-EFI.md added; tests/test_save_efi.py passes; run by the owner 11:57, checksums right. The stick has surface-mount-kzncgyxf since 11:55.
- Release surface-kexts-20261223 (asked for by the owner): our six kexts of surface-mount-kzncgyxf, GPL-2.0, with the build folder's user name overwritten. Not included: the kernel, BladeMetal, Apple's and other people's drivers. Never tried outside this laptop and kernel.

- tools/save_efi.sh hung at the stick: `diskutil mount BLADE-DATA` waited 18 minutes (the FAT32 data part has not opened since 11:53; the stick's start-up part works). Both copies on the laptop were complete. The script no longer opens it.

## 2026-12-23 Graphics sleep (RC6), built, NOT run yet
- Why: blade_gpu_start() asked the graphics part to stay awake (0xa278, 0xa188) and never let go; the package showed no rest at any level of debug.blade_idle.
- rootprobe/gpu_rest.inc: the worker holds the chip awake for its lists and lets it sleep after 20 ms without one; the clock reading of programs and the start of the video engine hold it too. Order and numbers from Linux 6.12 i915
  (read 2026-12-23): gen11_rc6_enable, park, unpark, wake requests with the fallback bit. Not taken over: GUC_MAX_IDLE_COUNT (GuC is not used here) and the separate power gates (0xa210 = 0).
- After each wake three settings are compared (0x4008, 0xb024, 0x2080); lost ones are written again; three losses or a wake that fails: awake until the next start.
- Off at every start: debug.blade_gpu_rest 0/1, 2 also without the firmware's save area (0xd40 bit 0, 0xd48). debug.blade_gpu_rest_look: the counters. Measure with tools/gpu_rest_test.sh (sudo).
- Kernel surface-mount-hug8r526 (FLAT 3457d4e1), staged; tests: 267 run, the 3 failures and 85 errors as before.
- Known next obstacle: the display's refill marks for the deeper levels are off (blade-supply: only level 0 has its enable bit), so with the screen on the package may rest only lightly.

## 2026-12-23 12:20 WORKS: the graphics part sleeps (surface-mount-hug8r526, tools/gpu_rest_test.sh, on the charger, about 2 minutes after the start)
- Nothing drawn: asleep 100% of the time, 2.1 -> 0.0 W; while things moved: asleep 39%, 101 naps in 14 s, longest wake 189 us. No settings lost, no hang. Save area of the firmware: 0xd40 = 1, 0xd48 = 0x87bf7001.
- The package rests for the first time: C2 19%, 14% while moving. Nothing deeper yet.
- The totals (package 15.6 -> 12.2 W) are NOT the saving: start-up work was still running (cores 10 W). To measure again when quiet, on battery.
- What the owner saw on the screen is not recorded yet.

## 2026-12-23 12:30 True power on battery (both rests on, light use)
- By charge: 3735 to 3702 mAh in 91 s (12:26:06-12:27:37), 1.3 A, about 15 to 16 W. No true value from before the two rests exists.
- tools/saving_test.sh, off and on twice, lid open, nothing in use (12:29-12:31): off 16.4 W, on 12.3 W, off 13.2 W, on 11.5 W. The first round was still settling after the test's own start; the second is the fairer one: **about 1.7 W less**, an eighth.
- Two minutes only, one run. macOS showed 3:28 left at 91%.
- Owner, after about 8 minutes with both on: "picture is fine". 2102 naps, longest wake 265 us, no settings lost, no hang.
- Battery: 3975 of 4948 mAh when new (80%), 793 cycles.

## 2026-12-23 12:36 Kernel surface-mount-9eq4elaw (FLAT 6083c3d6): both rests on by themselves, NOT run yet
- Boot arguments blade-idle=4 and blade-gpu-rest=1 (tools/trial_stage.py), read at the end of blade_gpu_start(). Tests: 267 run, the 3 failures and 85 errors as before. 36a017d published.
- Fan: 0 turns a minute from 12:33 or earlier to 12:34:41 with the processor at up to 87 degrees (build and tests), then 2552, 2922, 3000 within 15 s, about 30 s after mode 4 was sent. Taken for the controller's own doing: it lets the
  fan stop when the laptop is cool (after minutes at 11 W) and follows a slower sensor than ours. Watch: the fan at 0 for longer than a minute above 80 degrees would be a fault.
- Power, what was looked at next: the SSD (WD SN740) gets no idle states of its own from Apple's driver as far as its strings show; links offer L1 (whether it is on is not read yet); the Wi-Fi driver switches its link's rest off itself
  (ItlIwx.cpp 4841); display refill marks 1 to 5 are off, so the package reaches C2 at most with the screen on.

## 2026-12-23 Rest for the screen's supply, built, NOT run yet
- Why the package stops at C2: a level of the display's refill marks is used only if every plane that is on allows it (Linux, skl_check_wm_level, quoting Intel); the firmware's picture and our pointer allowed level 0 alone.
- debug.blade_screen_rest 1 (rootprobe/supply.inc, gpu/supply.h): levels 1 to 5 from the chip's own memory wake times (pcode 6), the measured dot rate plus 4%, Linux 6.11's formulas; buffer 896 blocks picture, 128 pointer. Two dry pictures: off again by itself, until the next start.
- debug.blade_screen_rest 2 (rootprobe/screen_rest.inc): also both planes off while the light is off (lid closed or screen asleep).
- Off at every start. tools/screen_rest_test.sh (sudo) measures. Not taken over from Linux: SAGV and transition marks.
- Kernel surface-mount-woybf5ux (FLAT 28c2b440), staged; tests as before (267 run, 3 failures, 85 errors, all old). It contains surface-mount-9eq4elaw (both rests by themselves), which was not installed when this was written.

## 2026-12-23 12:52 WORKS: rest for the screen's supply (surface-mount-woybf5ux, tools/screen_rest_test.sh, on the charger, 3 minutes after the start)
- Both earlier rests were on by themselves after the start (blade-idle 4, blade-gpu-rest 1).
- Memory wake times of the chip: 4 54 54 54 54 73 us; dots 502582 kHz; all levels fit, deepest 5. Ran dry 0 of about 1200 pictures.
- The package reaches C3 for the first time: 24% with the screen on, 44% dark, 70% dark without reading the picture. Before: C2 24% only.
- The chip's estimate of the whole laptop: 25.6 W before, 19.2 W, dark 12.5 W, dark without reading 9.7 W. The first two are not comparable (start-up work: cores 8.6 and 4.4 W); the last two are (cores 1.4 and 1.3 W): **about 2.8 W less under a closed lid**, one run of 7 s each.
- What the owner saw (flicker, pointer, both returns) is not recorded yet. Nothing deeper than C3: next suspects are the links and devices that never rest (Wi-Fi link, SSD).

## 2026-12-23 13:20 Preview: pictures vanish after a second. Cause found and proven; fix built, NOT run yet
- Owner: Preview shows photos "for a split sec and then nothing". Not the size, not HDR, not JPG alone.
- Preview's view is ImageKit's private IKImageView2. It draws a quick picture, then swaps it for tiles (IKImageBlockLayer) in IOSurfaces whose width and height it passes as decimal numbers (512.0). Every one was refused (e00002c2), so the tiles were nil.
- Our kernel's fault: OSSerializeBinary.cpp is compiled with -msoft-float and hands a double over on the stack; OSNumber.cpp is compiled with SSE and takes it from xmm0. Every decimal number from any program arrived as something else, probably since the first kernel.
- Fix: rootprobe/whole_number.h, used in OSUnserializeBinary for 64 and 32 bit decimals: a whole number by plain arithmetic (what follows the point is dropped).
- Proof without the kernel: a small program with IKImageView2 loses the picture as Preview does; with the numbers made whole before IOSurfaceCreate it stays (three pictures, 50 megapixels too).
- Seen beside it: Core Image's software renderer gives empty pictures here (its OpenCL program does not load; a plain OpenCL program does). Metal plug-in lacks importedLibraries and reflectionForFunctionWithName: (both only stubs; no harm found).
- Kernel surface-mount-w1iacel7 (FLAT 98d09fff) has the fix; tests: 269 run, the 3 failures and 85 errors as before. Staged, NOT run yet.

## 2026-12-23 Rhino 9 (ARM only): from "nothing happens" to the start of .NET, in a private copy of hao; NOT in any kernel yet
- The app tested is the maker's own, unchanged (codesign --deep --strict passes).
- It quit at once without a word: its starter only loads RhCore.framework, and hao refused it. Three corrections in tools/translator_fix.py (in place; the build number and the finished translations stay valid):
  no_end_mark (libboost_thread, libIlmThread: bind lists without DONE), own_definition (RhCore: operator new and delete in the weak list), wide_text (vswprintf_l's va_list, in place of __simple_vesprintf).
- With them RhCore loads and Rhino runs up to the start of .NET: "call to unresolved import _get_hostfxr_path". RhCore looks it up flat (ordinal -2) in libnethost.dylib, which it opens itself later; hao resolves every import at the load and then traps.
  149 such imports: libnethost, libxamarin-dotnet-coreclr, and RhCore's own drawing parts (CRhEngine_GL...), loaded later too.
- Next: let hao look again when a trapped flat import is called (trap_unresolved). After that .NET itself: not known whether its code written while running works.
- To try: build/hao-try/hao PROGRAM (private copies of hao, libhao, libhao_identity). DYLD_INSERT_LIBRARIES does not help (dyld refuses ARM files).

## 2026-12-23 13:24 WORKS: Preview shows photos (surface-mount-w1iacel7, owner), but slowly; cause found
- Owner: "preview works but it is very slow and freeze". The photo: 8160x6120 with an HDR gain map; tried 2 minutes after the start.
- ImageIO works the gain map out on the processor, 700% load, up to 1.7 GB: 15 s until drawn; without HDR 1 s. Core Image does the same picture on the graphics chip in 0.65 s. The screen reports no HDR (potential 1.0), Preview asks for it all the same.
- ImageIO has a Metal way (HDRMetalContext) and refuses it when the device's name holds "Intel". With the name without that word all its steps work on our driver: 8 s until drawn, colours the same within 1 of 255.
- Change: metal_bundle.py xcmDev_name: ImageIO alone gets "Iris(R) Xe Graphics (TGL GT2)". Being built with the three corrections for Rhino (translator_fix.py). The rest of the 8 s is not explained yet (4 s making, 4 s drawing).

## 2026-12-23 Kernel surface-mount-i9812n32 (FLAT 5ef1a3d4), staged, NOT run yet
- Contains: ImageIO's HDR on the graphics chip; the switch BladeChipName; the three corrections for Rhino in libhao (checked in the bytes). 
- Downloaded with the owner's yes, kept in private/ (not published): nullmoth/nvidia-macos-driver 9b26f25 (GPL-3.0) and steelbrain/metal2vulkan 2de577c (GPL-2/3 or LGPL-3, without its recordings).
- metal2vulkan 0.2.0 has visible functions, dynamic libraries, barycentrics (where the device can) and ray intersection through Vulkan's ray query; our library is older. To build it: Rust nightly-2026-11-03, not on this laptop.
- NVIDIA: 25A0, 25A2, 25A5 (RTX 3050 Ti and 3050 laptop) are in the project's list. docs/HYBRID-LAPTOPS.md is about laptops as this one: the NVIDIA chip draws, the picture is copied to the panel's chip, Tiger Lake named; "has not run on a hybrid laptop".
  There WindowServer itself runs on NVIDIA and the Intel chip is no Metal device; we want both, NVIDIA for chosen apps only. Ray tracing on its cores: written, never run, off.

## 2026-12-23 13:45 curl and other programs die in macOS 27's new system calls; being built
- curl crashes at its first connection (SIGSYS in pipe2, since 22 December at least). macOS 27 put eight calls into slots that were empty: 148 pipe2, 149 dup3, 214 fchflagsat, 215 getumask, 246 aio_readv, 247 aio_writev, 249 fsctlat,
  352 guarded_ftruncate_np. An empty slot kills the program. Found by comparing every number in 27.3.1's libsystem_kernel with our syscalls.master.
- rootprobe/darwin27/new_calls.inc (in nosys): pipe2, dup3 and getumask made from the kernel's own pipe, dup2, fcntl; the others answer ENOSYS. Check on the running kernel: build/new-calls (tests/new_calls.c).
- Kernel surface-mount-1trp02uh (FLAT 39256133) has it, with everything of surface-mount-i9812n32; staged, NOT run yet. cargo dies of the same fault, so metal2vulkan's crates (the owner agreed to the download, into private/rust-home) wait for this kernel.
- Rust nightly-2026-11-03 is in private/rust (official files, checksums right), for metal2vulkan. NVIDIA chip, by the owner: RTX 3050 Ti.

## 2026-12-23 13:46 surface-mount-1trp02uh runs: new system calls right (build/new-calls "all right"), curl and cargo work
- metal2vulkan's crates are downloaded (private/rust-home, 78 MB). The owner: a 50 megapixel HDR photo opens in about 10 s in Preview (15 before).
- Kernel surface-mount-nnkjrdjk (loader with the change) is staged, NOT run yet. The owner about the hang: "a massive Blade and restart count down"; our only countdown is "macOS starts in 3 seconds" (entry/countdown.h), which comes after the first check.
- **With the NVIDIA chip switched on in the firmware the laptop hangs at the start** (owner). None of the recorded starts belongs to it: it stops before macOS runs. Likely, not proven: entry/isolate.h refuses a start with an unknown bus master,
  and the chip is not on its list. Change (being built): NVIDIA's functions (vendor 10de, graphics, sound, USB-C) are accepted and lose bus mastering before the handoff; whatever else stops the start is named on the screen
  ("STOPPED BY address, device, class, command"). tests/isolate_nvidia.c. What the kernel and IOPCIFamily do with the chip is not known yet.

## 2026-12-23 14:02 WORKS: macOS starts with the NVIDIA chip switched on (surface-mount-nnkjrdjk)
- The loader's list was the cause of the hang; with NVIDIA's functions accepted and quietened the laptop starts. (Whether the kernel would have started without that is not known; the owner's countdown was not identified.)
- The chip: 10de:25a0 (GA107M, RTX 3050 Ti Laptop), subsystem 1414:0054, class 0302 (no screen of its own), 243:0:0 behind RP09 (0:1d.0, 8086:a0b0), PCIe link status 0x1043 (4 lanes). No sound function. No driver on it.
- The drive kept its place (1:0.0). The USB stick's older kernel does not know the chip: it needs a new backup, or the chip off.

## 2026-12-23 14:20 NVIDIA: the memory window, and NVIDIA's core with our tools
- The chip has BAR0 (16 MB, 0xa3000000), BAR3 (32 MB, 0x4010000000) and an I/O range, but no address for BAR1, the window into its video memory. RP09's 64-bit window holds BAR3 only.
- nullmoth's NVRM.cpp placeLargeBar1() does exactly this job: finds a free range in the host bridge's window (this processor reaches 39 bits), sizes BAR1 to 4 or 8 GB if the chip offers it, moves BAR1 and BAR3 and the root port's window, reads back and undoes on a mismatch.
- First step on the hardware will be boot argument -nvrmnogo: the driver loads and places the window, but does not start the chip.
- tools/nvidia_core.py compiles open-gpu-kernel-modules 620.70.06 (downloaded with the owner's yes, private/src-nv) without make: 1120 files, nullmoth's 7 patches, mac-clang. The first 40 files: no error.
- Then: the modeset archive (build_kms620.sh), NVRM.kext (build_nvrm.sh), into the collection as an own driver; later the GSP firmware from NVIDIA's package (ask first), NVAccel without a screen, the Metal plug-in.

## 2026-12-23 14:45 Kernel surface-mount-3y67tjuf (FLAT 4ea1e1ee): NVIDIA's driver inside, chip not started. NOT run yet
- tools/nvidia_core.py core (1121 files), modeset (225), driver (16): no error; NVRM.kext 15 MB. All 487 functions it needs are there (IOPCIFamily, IOACPIFamily, our kernel). Its settings are not permanent; it accepts Darwin 25.
- BLADE_NVIDIA=1 bash tools/trial_translator.sh puts it into the collection (tools/nvidia_kext.py); trial_stage.py then adds -nvrmnogo: bus mastering off, BAR1 and BAR3 placed, the chip's name published, nothing more.
- The kernel file grew to 137 MB and needs memory up to 0xa444000 (0x93a7000 before): the loader refuses ("firmware range conflict") if the firmware uses it.
- After the start: sudo bash tools/look_nvidia.sh (reads only).

## 2026-12-23 14:21 WORKS: NVIDIA's driver loads and places the chip's memory window (surface-mount-3y67tjuf, chip on, -nvrmnogo)
- "RM names 10de:25a0 NVIDIA GeForce RTX 3050 Ti Laptop GPU"; host bridge window 0x4000000000-0x7fffffffff; BAR1 4096 MB at 0x7e00000000 (all of the chip's 4 GB), BAR3 at 0x7f00000000, RP09's window moved with them; "PLACED".
- "armed on f3:00.0", idle. The laptop runs as before. The chip itself is not started: no GSP firmware yet.
- It calls the laptop a desktop ("battery none"): look at when power matters. Its boot guard counts starts without a display in NVRAM and turns the driver off after 2; ours is kept in RAM only, so it begins at 1 every time.
- NVIDIA's package 620.70.06 downloaded with the owner's yes (private/nvidia-package, checksum right); tools/nvidia_firmware.py took the four GSP files out, all checksums right.
- No new kernel needed: the running driver starts the chip for the administrator (user client call 0, steps 1 and 2). tools/start_nvidia.sh (sudo) puts the firmware into /Library/NullMoth/nvfw and asks for step 1, then 2; report in build/nvidia-start.txt. NOT run yet.

## 2026-12-23 14:29 NVIDIA step 1 (go(1), the driver's inside) crashed the laptop: black screen, no text
- Nothing of it was saved: the log is overwritten at the next start, and our panic screen refused a crash inside a program's call (CR3 is the program's), so it stayed black.
- Ruled out: nullmoth's fixed kernel addresses (not compiled in), weak stand-ins linked by mistake, stack use (largest frame 1576 bytes), NVIDIA's code as compiled here:
  gpucheck/nvidia_rehearse.c loads the finished NVRM kext into an ordinary program with stand-ins for the kernel, and rm_init_rm runs through and returns 1.
- Left: what only the real kernel does. Step 1 also reads the chip's registers (rm_is_supported_device, rm_init_private_state): "the chip is not touched" was wrong.
- Changed: surface_marks.c panic() goes over to the kernel's own page tables and the firmware's picture first; boot_log.inc keeps the log of the start before (/private/var/db/blade-boot.before.log) and puts NVRM's lines on the disk at once.
- Kernel surface-mount-7_p8j09a has it, staged, NOT run yet. To do then: step 1 again, photo of the panic.

## 2026-12-23 15:25 NVIDIA step 1 again (surface-mount-7_p8j09a): red bar, no text
- The panic screen starts (so it is a kernel panic), then dies before its first line. blade-boot.before.log holds that session but no NVRM lines: they went only to macOS's log.
- Kernel surface-mount-ccovs2_q (staged, NOT run yet): NVRM's steps through blade_say (our log, on the disk at once) with 3 s between them; the start runs in a kernel thread of its own, as nullmoth's automatic one; the panic screen names a crash of its own and keeps redrawing.

## 2026-12-23 15:52 NVIDIA step 1: cause found on the owner's photo, fix rehearsed
- surface-mount-ccovs2_q: the panic screen works now for such crashes. "IOLib.cpp:1540 Assertion failed: ... IOLog called with interrupts disabled", from nv_printf <- nvDbg_vPrintf <- sysConstruct <- RmInitRm <- NVRM::go.
- NVIDIA's message code holds a spinlock (interrupts off) while nullmoth's nv_printf calls IOLog. Apple's release kernel does not check; ours is built with assertions and panics.
- gpucheck/nvidia_rehearse.c now follows the interrupts and names every IOLog, malloc, mutex and sleep with interrupts off: it showed the same place in the old driver. With gpucheck/nvidia_rehearse_step1.c and a pretend chip
  (`nvidia_core.py rehearsal`) all of go(1) runs through in the corrected one, no rule broken.
- Kernel surface-mount-ijcly4hc, staged, NOT run yet. Fix (nvidia_core.py careful()): the messages of os-xnu.cpp and os-xnu2.cpp go to our own log always, to macOS's only when interrupts are on. For nullmoth upstream this is worth a report.

## 2026-12-23 16:28 WORKS: NVIDIA step 1 on the hardware (surface-mount-ijcly4hc)
- tools/start_nvidia.sh 1: "PASS 1 REACHED: RM initialised, private state built, GSP firmware requested", 33 s with the pauses. The chip's registers answered; "this chip has a HAL and a GSP". No crash; the laptop runs on.
- Next: step 2, rm_init_adapter: the GSP firmware starts on the chip.
- Rehearsed of step 2 (LAX=1 build/nvidia-rehearse ... _blade_rehearse_step1 _blade_rehearse_step2, the real firmware files): up to the first memory the chip is to use (nv_alloc_pages); no crash, no rule broken. Not covered: that memory, the firmware's
  start on the chip, its interrupts, the modeset part. NOT run on the hardware yet.

## 2026-12-23 16:31 WORKS: the NVIDIA chip runs (surface-mount-ijcly4hc, tools/start_nvidia.sh by hand)
- "rm_init_adapter -> OK", "PASS 2 REACHED: the adapter is up - GSP-RM is running on the card under macOS", at the first try of step 2; 28 s with the pauses. No crash; the laptop runs on, 45-58 degrees, fan 3000.
- From the chip: Ampere GA107, 4096 MB of video memory, all of it in the 4096 MB window; 3D class c797, compute c7c0, copy c7b5, nvenc c7b7, nvdec c7b0. 10 interrupts arrived. nvKmsModuleLoad -> 1; one NVRMDisplay nub, no driver for it (none wanted).
- No program can use it yet. Not looked at: what it takes from the battery now, switching it off, the lid, a restart with it running.
- Next: NVK (Mesa's Vulkan for NVIDIA, base 90a959eb with nullmoth's patches) as a plain library, tested by one compute program without a screen; then their Metal plug-in as a second device. Missing for it: Mesa's source, meson, ninja, bindgen, cbindgen, llvm-spirv, glslang.

## 2026-12-23 evening: NVK (Vulkan for the NVIDIA chip), being built, NOT run yet
- tools/nvk_build.sh: NullMoth's build_nvk.sh (release 3.1 patch set, Mesa 26.3.0-rc3 = 90a959eb) with our compiler. Tools from conda-forge in private/nvk-tools and private/nvk-bindgen, cbindgen in private/rust-tools.
- Trap 1: a compiler wrapper that says -Wl,-adhoc_codesign also while only compiling makes Mesa's compiler checks fail (107 "NO").
- Trap 2: nvk/ogkm-nvos-620.patch is for the 610 headers. On the 620.70.06 tree Apple's patch applies it backwards without a message and NVK gets the older nvos.h. The script undoes that first and compares the result with NVIDIA's file.
- 620 has no cla197.h, cla0c0.h, cla1c0.h (Kepler, only compared with) and nv.h has a kernel helper outside #if defined(NVRM): both mended in the copy.
- NVK opens NVRM by itself when there is no NVAccel, so the first test needs no new kernel: tools/nvidia_compute.sh (gpucheck/nvidia_compute.c: a million numbers calculated on the chip, checked on the processor).
- For later, docs/HYBRID-LAPTOPS.md: /Library/GPUBundles/nvmtl-gpu-policy.txt (which program gets the chip) and nvrtd3=1 (off after 60 s without a client). By their own words not measured on such a laptop.

## 2026-12-23 16:59 WORKS: the NVIDIA chip calculates, through Vulkan (surface-mount-ijcly4hc, no new kernel)
- tools/nvidia_compute.sh, as an ordinary user: "NVIDIA GeForce RTX 3050 Ti Laptop GPU (NVK GA107-A), Vulkan 1.4.363", heaps 4096 MB on the chip and 12288 MB; every call ok.
- 1048576 numbers: 0 turns 1.53 ms and 100 turns 1.80 ms, all answers checked, 0 wrong; 20000 turns 86.62 ms, every 997th checked, 0 wrong. Result copied from the chip's memory to the laptop's. No crash, 47 degrees.
- Seen: at the end "2 command-pool slab(s) still have chunks in use - left allocated" (our test does not destroy its pool; harmless).
- Not tested: drawing, long loads, two programs at once, a program that dies in the middle.

## 2026-12-23 17:37 WORKS: Metal on the NVIDIA chip, for one program (no new kernel, nothing installed)
- Our own Metal driver has a switch per process: XNU_CPU_METAL_DRIVER=<NVK library>. tools/nvidia_metal.sh uses it for the test programs alone; the desktop stays on Intel. NullMoth's Metal plug-in refuses macOS 27 and is not needed.
- gpucheck/metal_race.mm, the same picture (2400x1600, 400 turns a pixel) on both chips: Intel 45.6 ms on average (best 44.9), NVIDIA 14.6 ms (best 12.1); equal bit for bit. Compute with fractions: Intel 1.04, NVIDIA 3.55 trillion operations
  a second. 60 degrees at the end.
- NOT tested: metal-check on NVIDIA (triangle, window surface, Metal 4). Its line said "ended with 0", but it never started: perl's `exec @ARGV` with a single path that has a space splits it. Corrected in the script (exec {$ARGV[0]} @ARGV, and the
  words of the result are looked for). The unexplained silence of metal-check on an earlier day has probably the same cause.
- Not tested either: a window, a real application, ARM applications, two programs at once.

## 2026-12-23 17:39 A real application on the NVIDIA chip; why Geekbench's benchmark quit; the owner's list of applications (NOT installed yet)
- tools/nvidia_metal.sh again: metal-check on NVIDIA "RESULT: ALL PASS" (compute, triangle, window surface, Metal 4). tools/nvidia_app.sh: Geekbench 7's window and its benchmark helper opened NVK.
- The helper died in MTLCompilerStitchingRequest: Metal Performance Shaders call -newLibraryWithDAG:functions:error:, which was still Apple's own and met our function objects. gpucheck/metal_stitch.m crashes the same way with the installed driver
  on the INTEL chip, so it is an old gap of ours. Fixed in metal_bundle.py; with the new plug-in loaded privately the shader is joined and the pipeline made. The rest of Geekbench's list is not known yet.
- New: `defaults write -g BladeNvidiaApps` (tools/nvidia_apps.sh add|remove): those applications, helpers included, get NVK; Intel's when the chip is not running or does not open. Never WindowServer.
- NVK made independent of the build folder (build/nvk/app: /usr/lib's libz and libc++). A sandboxed application is not allowed to open NVRM yet: not tested, expected to fall back to Intel.
- tools/install_nvidia_metal.sh (undo with --undo): tries both chips first; rehearsed in a pretend folder, owner to run.

## 2026-12-23 17:50 Machine learning on our Metal driver (Geekbench's benchmark quit a second time); second version NOT installed yet
- The first version is installed (17:44, both chips' tests passed) and the list works: Geekbench 7, opened as usual, "is listed for the NVIDIA chip: yes", NVK alone loaded.
- Second crash 17:46: MPSCore asserts "Failed to stich function ... module contains unresolved function constants". Our driver gave the stitcher functions without their constants. Now Apple's own library class (beneath ours) finishes them first
  (bladeFinishedBitcode). gpucheck/mps_conv.m repeats the crash with the installed driver; with the new one all 8 convolutions encode, and all 40 steps of gpucheck/mps_ops.m. Encoded only: whether the chips calculate them right is tested by
  tools/install_nvidia_metal.sh before it changes anything.
- Wanted by the owner: to choose between both chips inside an application. The base has a second slot (XnuGpuSlot 1); it needs a second accelerator service in the kernel.

## 2026-12-23 Blade Select: an application for the list of programs on the NVIDIA chip
- apps/blade-select/main.m, built by tools/blade_select.sh; in ~/Applications. Two lists (Intel, NVIDIA), dragging, search, several at once, undo; writes the same BladeNvidiaApps as tools/nvidia_apps.sh.
- Tested by itself on a list of another name: search, moving two, undo, redo, the look of the window. Dragging with the mouse is left to the owner. It does not start the chip.
- Decided by the owner: with two devices in programs' menus, they are called "Apple M3 Max" (Intel) and "NVIDIA RTX 3050 Ti". Not built yet.

## 2026-12-23 17:57 Geekbench 7's GPU benchmark on the NVIDIA chip no longer quits, but two of its tests get wrong answers
- The second version of the plug-in (c8e19108) is installed; benchmark started 17:51:19, still going at 17:57, no crash. "workload 302 failed validation" (17:53:05), "workload 305 failed validation" (17:56:55). Which tests these are, whether Intel
  gets them right, and whether the times are normal: unknown. No score yet.
- Next: those two; a second accelerator nub (XnuGpuSlot 1) for a choice in programs' menus, with the chip started by itself.

## 2026-12-23 Older Metal calls and a program's own memory: third version of the plug-in (d2cc2f20), INSTALLED 23 Dec 18:12
- Geekbench ran 12 minutes on NVIDIA and ended by itself without a result being kept ("Cancelled?"). A 4 s sample: the chip often waited; about a quarter of it was our driver copying memory at every commit.
- Memory given with newBufferWithBytesNoCopy and no deallocator was copied to the chip at every commit and the chip's answer NEVER came back (Intel too). Now the chip takes the pages themselves (not in WindowServer).
- gpucheck/metal_gaps.m lists Metal's calls the driver leaves out, its silent empty functions included: 181 of 714 with the installed driver, 105 with the new one. Among them were computeCommandEncoderWithDescriptor: and the blit one: nil, so that work
  was never done. A mesh pipeline made the old way ended the program. New: metal/classic_metal.h (mesh, tile, indirect draws, dynamic libraries, strides).
- gpucheck/metal_classic.m compares pixels and numbers; the installer runs it on both chips before it changes anything. The installer put it in place, which it does only when a program's own memory came out right on both chips; the lines about mesh, tile, barycentrics and indirect draws were not seen by us yet.
- Still missing: ray tracing (Iris Xe has no hardware for it), tessellation, function tables, the machine learning encoder, parallel render encoders, counters, residency sets of command buffers. So NOT full Metal 4.
- A guess, not proven: that Geekbench's tests 302 and 305 failed because of these.

## 2026-12-23 NullMoth's Metal driver built privately (build/nullmoth-metal, git-ignored), NOT installed, NOT run on a chip
- Its source has tessellation, function tables, ray tracing (in software; the RTX cores off by default), parallel render encoders, counters. No machine learning encoder there either.
- Built: NVMTLDriver (macOS limit raised from 26 to 27, supportsPlacementSparse taken out: not in our SDK), nvmtl-air-dis, libnvmtl_translate.dylib (4 min 15 s; 19 crates from crates.io, versions of its lock file). LLVM 22 of nvk-tools in place of its LLVM 21.
- Checked without a chip: 9 kernels and stages read, translated and put to spirv-val: 8 valid, ray query and a post-tessellation vertex stage among them. The one with a visible function table is refused by the plain call; the driver has a linking step
  for those (nvmtl_link_visible), not tried.
- For our kernel: nullmoth/ (GPL 3) and tools/nullmoth_metal.sh put its device on _MTLDevice instead of MTLIOAccelDevice, which would open our accelerator in a way it does not know. macOS 27 takes the driver: started without a chip's library it came as
  far as opening NVK and refused properly. tools/nullmoth_try.sh is the trial on the chip (owner, no sudo), gpucheck/metal_more.m its tests of tessellation, function tables, rays, parallel drawing. NOT run on the chip yet.
- Left: the owner's list of programs in place of its own; drawing to a window (only offscreen is tried). GPL 3: stays a driver of its own, its code is not mixed into our GPL-2.0-only files.

## 2026-12-23 18:36 NullMoth's Metal driver on the NVIDIA chip under macOS 27 (test programs alone, owner ran it; nothing installed)
- Right answers: compute, drawing from two threads, tessellation, function table, ray tracing (software walk on NVK), barycentrics, indirect draws, own memory both ways; metal-check ALL PASS, its Metal 4 part included.
- Repaired for it: MTL4CommitOptions keeps its handlers in _MTL4CommitFeedbackDispatch on macOS 27 (was a crash); max_total_threadgroups_per_mesh_grid was refused by the translator; a tile dispatch before any draw read a picture not cleared yet (the
  last one not seen on the chip yet).
- 18:39: the tile shader right, mesh shaders right, alone and behind an object shader (gpucheck/metal_more.m mesh2). NOT explained: at 18:36 the one of metal_classic.m, which differs a little,
  never finished; "tools/nullmoth_try.sh window" repeats both five times and draws a real window.
- 18:42: a real window through CAMetalLayer works (280 pictures in 3 s, colours right, owner watched it). The mesh shader of metal_classic.m hung 5 of 5 times, metal_more.m's was right 5 of 5.
  Cause: the translator looked for the mesh handle with "nocapture" before it; this compiler writes "captures(none)", so the vertices went over the draw's own arguments and the chip was asked for about 3 billion vertices.
  Repaired in nullmoth/edit_translator.py, translator 42df634c4bb6, its 26 mesh tests pass; checked in the translated text only, NOT on the chip yet.
- 19:15: with the repaired translator both mesh shaders right 5 of 5 on the chip, and tile, barycentrics, indirect draws and own memory with them.
- 19:20 joined with the owner's list (BladeNvidiaApps): our plug-in opens /Library/GPUBundles/NVMTL.bundle (release build, "tools/nullmoth_metal.sh release") for listed programs; when it does not open, our driver on NVK, then Intel's.
  tools/install_nullmoth.sh tries both chips first, --undo; rehearsed in a temporary folder. Seen without the chip: with broken NVIDIA parts a listed program gets the Intel chip. NOT installed and the joined pair NOT run on the NVIDIA chip yet.
  For tests BLADE_NVIDIA=1 lists a program, BLADE_NVIDIA=plain leaves NullMoth's out. Suite: 276 run, the 3 old failures, 85 old errors.
- 19:21 the owner ran tools/install_nullmoth.sh: on the NVIDIA chip with the release build everything right (compute, threads, tessellation, table, rays, chip-sized work, mesh, tile, memory, metal-check with Metal 4), then
  machine learning (MPSGraph convolution) refused, so the installer changed nothing. Cause: macOS 27's compiler marks array_ref<void> with addrspace(8); nullmoth/edit.py gives the translator the old form.
  Checked without the chip (gpucheck/nullmoth_replay.m repeats Apple's own requests on NullMoth's driver): 9 shaders of mps_conv.m and 80 of the 40 steps of mps_ops.m translate; the 3 + 46 of them kept as files are valid SPIR-V. On the chip: not yet.
  Slow: depthwiseConv_3x3 takes 23 s to translate the first time; kept in a cache afterwards.
- 19:30 second run of the installer: the convolution that was refused gives the right answer on the chip. The next, a 1x1 convolution (MatrixMultiplyNN, then ndArrayIdentity), faults: MMU fault at 0x6000, FAULT_PDE, an address near
  zero; answer 0. Nothing installed. Not explained yet: tools/nullmoth_ml.sh runs the 8 convolutions and the 40 steps of mps_ops.m with the diagnostic build and compares each answer with the Intel chip's. The installer's own files are unchanged.
- 19:33 run of tools/nullmoth_ml.sh: 11 right (all convolutions but one, pooling, transpose, transposed convolution), 12 wrong, 25 steps not tried. Ten of the wrong ones faulted near address 0. Cause: my rewrite of macOS 27's lists of buffers
  left a cast in place, behind which the translator lost the list's address and stored 0 (41 of 47 kept shaders). The cast is now resolved (nullmoth/lists.m, tests/test_nullmoth_lists.py); without the chip: 80 translated, 0 refused, 46 valid, none
  with an empty address. NOT yet run on the chip. Still open: "largest four" (topk_multidestination, refused by the translator: three fixed buffers kept in a local list) and "gather" (gatherND_base, no end within the time limit, cause unknown).
- 19:41 run of tools/nullmoth_ml.sh on the chip with the corrected lists: 44 right, 4 wrong, compared with the Intel chip's answers (the 8 convolutions with known ones). Wrong: "largest four" and "gather", each in float and half, as before. Diagnostic
  build; the release build has the same edits and is tested by the installer itself. Not installed yet.
- My mistake: one replay (19:2x) opened the NVIDIA chip and made one pipeline, no work sent: after the driver looked for NVK beside itself, NVMTL_ICD_LIB=/nowhere no longer meant "none". Repaired in the diagnostic build.
- As it was at 18:36: a mesh shader behind an object shader never finished (the 45 s limit ended it; the chip went on afterwards). gpucheck/metal_more.m now tries its parts alone: icompute, idraw, mesh1, mesh2.

## Open list
- [ ] Bambu Studio: aborts in QuartzCore CABackingStoreEndUpdate from the software OpenGL renderer (GLRendererFloat glsAssignDrawable, SLSUnlockWindowBits). Not the system calls: only curl died of those
- [ ] Preview: HDR photos still 8 s; best would be no HDR on a screen without it
- [ ] Full Metal 4 (owner, 2026-12-23). Read from the running driver: yes: family 5002, queue, compiler, tensors, 64 bit atomics, SIMD matrices. NO: ray tracing (shader and drawing), function pointers, dynamic libraries, barycentrics,
  machine learning pipeline. All of it is in metal2vulkan (github.com/steelbrain/metal2vulkan), whose source is not on this laptop: ask before the download. The chip (Xe-LP) has no ray tracing hardware
- [ ] "Apple M3 Max": built as the owner's switch, `defaults write -g BladeChipName "Apple M3 Max"` (Metal's name for the chip; what it can do stays true; WindowServer has the true name; BladeTrueNameFor lists exceptions).
  A name alone changed nothing in two tests (Core Image, Metal's own filters). Still to do: About This Mac and System Information
- [ ] NVIDIA chip: the owner wants it soon; needs the BIOS switch, the source (ask before the download) and the chip's exact model
  Looked at for the owner: github.com/nvdriver/nvdriver (MIT, Rust, 2026-12-23): a Linux kernel driver that serves NVIDIA's own Linux programs; no macOS, no Metal. Ampere through GSP-RM, community-verified. Of use as a second reference for starting the chip; nullmoth stays the base
- [ ] Core Image's software renderer (above)
- [ ] Rhino 9 (above): late imports in hao, then .NET
- [ ] Screen rest (debug.blade_screen_rest=2): the owner checks flicker, pointer and lid; then on by itself at the start
- [ ] Wi-Fi link: let it rest (the driver switches it off itself, ItlIwx.cpp 4841). Its own build, off at the start, only after the screen rest is proven
- [ ] Deeper than C3 for the whole chip; real sleep with the lid closed; the "finished" signal of the screen
- [ ] Fan slower with the lid closed
- [ ] SSD: let it rest between uses (WD SN740; Apple's driver seems not to do it). The owner put it off on 2026-12-23: not to be touched now
- [ ] NVIDIA chip (above): after sleep; first the source, whether it can run beside the Intel driver, and whether it can be fully off when unused
- [ ] Wi-Fi: the older driver's rarer drops (tools/look_wifi.sh)
- [ ] Dynamic Island (asked for 2026-12-23): 27.3.1's MenuBarAgent has it; it asks each screen for hardwareApertureStyle and an obstruction. Next: who answers that (WindowServer, MobileGestalt?), and whether the model name is needed too. Order agreed with the owner: after Wi-Fi and sleep. Check first whether Live Activities already show in the menu bar (reported for 27.3 on other Macs)
- [ ] AirDrop (above)
- [ ] Black band and dashes: gone since surface-mount-ixd47wkt; watch for a day
- [ ] Bluetooth: resolving list, AirPods and headphone sound not checked
- [ ] Fan: the middle mode moves hardly more air than the normal one; the owner is content for now
- [ ] Shortcuts, Spotlight's helpers; play/pause key, Control Centre's pause, the media helper's loop
- [ ] Lid, WebGL, HEVC, AV1, Software Update, macOS 28
- Tests: 255 run, 3 failures, 85 errors, 10 skipped: the old ones (test_refused, test_driver_core_under_real_mesa, test_build).

## 2026-12-23 Black band and dashes: likely cause found, kernel surface-mount-ixd47wkt (FLAT 7258888e), NOT run yet
- Owner's video 20261223_021813.mp4, picture by picture: the broken picture stays the same for many frames, so it is in memory, not a fault of the moment. Edges are dashes of 32 dots = 128 bytes = two cache lines.
- Mesa gives memory from outside (every IOSurface) cache number 61. Intel's table: "HW Special Case (Displayable)". Our own setting for 61 (keep it in the shared cache, engine.h) is suspected not to count:
  then the graphics chip writes to memory while the processor's copy to the screen still reads old, empty lines from its cache. NOT proven.
- Change 1: gpu_payload.shared_pictures: number 2, as all other memory (one number in the driver, 0xa818e4).
- Change 2: metal/kext/blade_copy.h bladePictureCopy: counts lines that hold nothing at all; if there are any, the picture is taken again with the cache emptied, then 4 ms later.
- Proof in the log (sudo bash tools/screen_log.sh): "blade-picture: N: X blank lines, rows a to b; with the cache emptied Y; 4 ms later Z". Y=0: the cache was it. Y=X, Z=0: taken too early. No such lines and no band: change 1 was enough.
- Band still there and no such lines: the black was painted (solid black), look at what WindowServer draws.
- Tests: 256 run, 3 failures, 85 errors, 10 skipped: the old ones. (test_bluetooth failed only because it read bluetoothd already changed by our running kernel; it now takes both.)
- 10:51 surface-mount-ixd47wkt runs (up since 10:42, installed driver checked by its hash): about 16000 pictures, 0 blank lines, 0 never drawn, 0 drawn into while shown, screen never dry (14336 pictures).
  **The 0 blank lines mean nothing:** pictures have rows of 9728 bytes, not 9600, and went the other way (row by row), where the check was missing. Corrected for the next build.
- **Owner, 2026-12-23 about 11:00: "i dont see black line any more"**, on surface-mount-ixd47wkt. Only change 1 (cache number 61 to 2) was active in it, so that is the likely cure. It came and went before: a day without it settles it.
- The corrected check (blade_copy.h bladeRowsCopy, longer rows) goes into the next build; no install is needed for it alone.

## 2026-12-23 20:45 NullMoth's driver installed; Geekbench 7 stuck; second opinion on the whole project
- 19:51 the owner installed it (BladeMetal 49bf3e9e, NVMTL b06a8bbd). Geekbench 7 used it, then hung over ten minutes in a machine learning test and was closed. No score.
- Cause: MPS's matrix-times-vector shader (19 MB of text, 230 functions, 5 used). The first translation is refused, the second copies all functions into one another. Fixed in the translator (d8f4666d, nullmoth/edit_translator.py, prune.rs):
  parts the settings switch off go first; the replacement list is made once, not for every block; a phi that repeated another phi was sent to one that no longer existed. Now about 5 s for the settings that never ended.
  Checked without the chip: 52 steps, 105 shaders, 0 refused, all kept files valid; 561 older shaders the same as before; the translator's own tests for that part (38) pass. NOT yet run on the chip, NOT installed.
- A new translator version makes NullMoth read Apple's machine learning library again: 80 s, once. To do: faster (nvmtl_index_metallib_uncached searches long texts).
- Audit by Codex (gpt-6.3-astra), read only, on a copy without private/ and build/: build/audit-20261223/a.md (start-up, kernel, installers), b.md (graphics), c.md (native feel, ARM programs), d.md (speed). agy asked too.
  Checked by me and FIXED, with tests: install_main.sh accepts a start-up partition with a file missing (power cut) for installing and --undo, and --undo no longer needs the new kernel's files; trial_stage.py keeps the old files until the new ones
  are whole; backup_efi.sh copies only the kernel that is running now (kern.uuid found in FLAT.BIN) and only looks at the stick's file system before the backup; install_nvidia_metal.sh --undo refuses when a newer driver is installed;
  install_nullmoth.sh checks every file, updates, recovers from a half installation, and wants NullMoth's own driver and exit code 0; prune.rs: double edges, unusual labels and cases.
  Fixed in the source, in the next kernel and driver build: the graphics files' version mark goes before they change; the Intel driver's engine-time question for the size only wrote to address 0.
  Open, not checked by me yet: shutdown forced after 100 s; no shutdown at an empty battery; failed drawing reported as done after a reset; memory limit without user mappings; picker takes a loader from any drive; surface_install27.sh and
  surface_write.py (disk choice, archive check before erasing: do not use these before they are fixed); start_nvidia.sh runs files the user can write; list of apps matches by name only; tests that can pass too easily (rays, conv).
- Tests: 283 run, 3 failures, 85 errors: the same old ones as before.
- agy's review (build/audit-20261223/agy.md; its speed part was cut off and asked for again). Checked: NVIDIA start: my 3 s pause after "if (!ok)" came at every step; pauses now only with BLADE_NVIDIA_STEPS=1, and the driver's own LOG no longer
  writes to macOS's log with interrupts off (tools/nvidia_core.py). watch.inc waits for the other processors. Both NOT compiled yet: next kernel build. Lists of buffers (named by both audits as wrong results): tried, a device or threadgroup pointer made
  generic is refused by the translator, not mistranslated; none in the 105 shaders. Not checked yet: sandbox_profile.h message filters, bluetooth.inc without a lock, pointer against screen rest 2, 1024 open files in bladedrm.c, libxnu_m2v signature check.
- agy's speed answer (build/audit-20261223/agy-speed.md). Checked: blade-log= is still in the start-up line and -v is there twice (left over from finding faults); processor capped at 3.8 GHz (blade-hwp-max, my careful value); 3 s in countdown.h and 3 s in probe.inc.
  The media helper loop was NOT running at this moment (trustd 1 %, logd 0.1 %; mediaremoted and mediaremoteagent run, but used only 3:07 and 1:08 minutes of processor time in 4.5 hours): look when it starts before mending it. Times saved are agy's estimates.

## 2026-12-23 4-bit weights stopped the NVIDIA chip: fixed in the translator, not yet run on the chip
- Owner's run of tools/nullmoth_ml.sh at 20:42 (translator d8f4666d): 5 WRONG in the report. 14, 34, 13 as before; new: 48 and 49 "vector times 4-bit matrix", memory fault. Steps 40 to 51 had never run on the chip before, so this is an old fault found, not a new one.
- Cause (NVMTL log names the shader: NDArrayDequantizeInt4): a shader that picks a buffer from its list with a number known only at run time read the CONTENTS of the first buffer as addresses. Fixed numbers were right, that is why the rest worked.
- nullmoth/lists.rs (applied by edit_translator.py): such reads come from the address table. Forms not known are refused. Translator now 175308cf, in both bundles and packed for the installer.
- Checked without the chip: 57 kept shaders, old against new: 53 the same, 3 changed (all with this fault: NDArrayDequantizeInt4, NDArrayVectorMatrixMultiplyI4_half, ndArrayLUTGEMV_yReduce), all valid; for depthwiseConv_3x3 (22 s) the old translator ran into my time limit, so not compared.
  52 steps replayed: 105 translated, 0 refused. tests/test_nullmoth_dynamic_list.py fails with the old translator, passes with the new. The translator's own tests: 2283 pass, 6 fail; the same 6 fail in NullMoth's untouched source.
- Still open: "largest four" 14/34 (refused), "gather" 13/33 (never ends; it uses no list, so another cause).
- Owner's run at 21:12 with translator 175308cf, on the chip: 48 and 49 right. Only 13, 14, 33, 34 not right, as expected. The installer has not been run yet (installed: translator 42df634c of 19:51).

## 2026-12-23 21:45 Speed first (the owner); changes in the source only, NOT built, NOT run
- Installed by the owner after the 56 right / 4 wrong run: NVMTL with translator 175308cf. Geekbench 7 running since.
- Preview is an ARM-only program. In its code the choice "decode to HDR" depends on the photo and its own flags, never on the screen. metal/photo_sdr.h points its address of kCGImageSourceDecodeToHDR at ...ToSDR, in Preview's memory only (off: defaults write -g BladePhotoHDR -bool YES).
  Tried in a small Intel program only (1 address changed). To see in Preview itself: is our plug-in loaded before the first photo is decoded, does the search find the translated ARM program, how long does the 50 megapixel photo take.
- Start-up: trial_stage.py without -v and blade-log (that one looks at every system call of every program); countdown 1 s instead of 3; probe.inc waits until no driver has been starting for 0.3 s, at most the 3 s of before; blade-hwp-max=43 (was 38).
- Checked claims, fixed: pointer against the dark screen and crash text with the planes off (screen rest 2); 1024 open files (bladedrm.c); limit for memory of programs mapped for the graphics chip; waiting threads of a program that ends; picker starts by itself only from its own drive.
- sandbox_profile.h: agy is right that message tables are not looked at, but the result is only ever "refuse", never "allow"; left. bluetooth.inc lock, fan mode that ends by itself, low battery shutdown, failed drawing reported as done: still to do.
- test_picker, test_gpu_rest, test_gpu_chip, test_fan, test_battery OK. test_vstart (5 errors) and test_isolate (1 failure, 4 errors) fail here; not yet compared with the runs before. Whole suite: before the kernel build.

## 2026-12-23 Quiet start with Apple's logo, Diagnose Mode in the menu (source only, no kernel built, nothing started with it)
- Owner's wish: start like OpenCore. Correction to the entry above: trial_stage.py without -v was not enough, efi/handoff.h puts -v in too.
- efi/quiet.h (the internal drive's loader, BLADE_QUIET): Apple's own logo (appleLogo.efires of this Mac, 168x206, centred on black), no text, no countdown. The kernel gets no -v,
  GRAPHICS_MODE, Retina and black-background flags; probe.inc asks for the kernel's own loading bar. With "-v" in the load options everything is as before.
- efi/picker.c: space held at the start opens the menu with "Diagnose Mode" (hidden otherwise; space shows and hides it), which passes "-v". Return chooses; space no longer does.
- A crash in a quiet start restarts the laptop, as on a Mac, and shows nothing. Crashes that do not go through panic() may stand still at the picture instead.
- install_main.sh also installs the menu, last and beside the old one, and --undo puts it back; backup_efi.sh takes it to the stick once that kernel has run.
- Checked here: test_quiet, test_picker, test_install_main, test_backup_efi OK; the loader compiles. The logo's size and place come from Apple's file and the kernel's source;
  whether the change to the login screen is smooth is not known until the laptop starts with it. logo_art.h and MAC.EFI hold Apple's logo: never publish.

## 2026-12-23 Shortcuts and Rhino 9: two corrections written and tested apart; in no kernel yet, neither app opened with them
- Shortcuts: translator_files.WITHOUT drops com.apple.developer.networking.networkextension from its starter (148 permissions to 147), as for rapportd. Not known until the next kernel
  runs: whether AMFI objects to anything else, and whether the app then works. Shortcuts' own VPN actions may miss the permission.
- Rhino: translator_fix.py late_import: a function that was missing at the load is looked up again when it is called (trap_unresolved, 95 of its 96 bytes). Test: a small ARM program whose
  library is opened later, integer and decimal values, four threads, and the old message when the function is nowhere (tests/test_translator_fix.py, 3 OK; test_airdrop 5 OK).
  Rhino itself waits for the end of Geekbench: build/hao-try with the new libhao.dylib, then the start of .NET 10.0.14 (Rhino brings its own, ARM only).

## 2026-12-23 Keyboard: holding a key, Caps Lock and its light (cause found, not fixed)
- `hidutil dump services`: the Surface Keyboard has no IOHIDKeyboardFilter ("Filters" is empty). Key repeat, Caps Lock and its light are all made by that plug-in (/System/Library/HIDPlugins). In 27.3.1 it is
  ARM only and of the old CFPlugIn kind (a C factory function); inferred: Apple's Intel IOKit cannot call it through hao, which refuses untyped C functions of ARM plug-ins. The newer Objective-C ones
  (UniversalControlServiceFilter, ARM only too) do load. IOHIDPointerScrollFilter, IOHIDEventProcessorFilter and the NXEventTranslator ones are ARM only and missing too.
- Plan: build it for Intel from Apple's published source (apple-oss-distributions/IOHIDFamily, newest tag 2238.120.5, 5 MB), give it to macOS through translator.c as awdl_d2d is. The light then needs the driver's setReport: untested.
- Print Screen (F13, key code 105) set as the shortcut of the screenshot tool (symbolic hot key 184, was Shift-Command-5); the settings before: build/keyboard/hotkeys-before.plist. The owner has not tried it yet.
- Geekbench 7 finished on the NVIDIA chip (upload 21:33); its site answers "Pre-Release Hardware Blocked", so no score is known.

## 2026-12-23 Keyboard filter for Intel, About This Mac (built and tested apart; not yet run on the laptop)
- Proof of the cause above: an Intel program that opens the plug-in as IOKit does (tests/keyboard_plugin.m) gets no instance from Apple's ARM one and gets one from ours.
- tools/keyboard_filter.sh builds it from Apple's source (IOHIDFamily 2238.120.5). keyboard/private.h has the declarations Apple leaves out: function table and identifiers compared with the ARM program of 27.3.1.
  tests/keyboard_filter.mm, made-up keys: delete held 1.5 s gives 12 repeats and stops when let go; Caps Lock and the request for its light go on and off. The Surface Keyboard says it has Caps Lock (HIDKeyboardSupportedModifiers
  0x11E20FF) and a light (LED page, output report 1). Whether the driver really sends that report to the keyboard is untested.
- translator.c gives it in place of the ARM one (blade_tr_plugins, BLADE_KEYS); macOS on the disk is unchanged. The other ARM-only input filters are still missing.
- About This Mac: "3.3 GHz Unknown" was the missing "cpu-type" in IODeviceTree:/cpus; probe.inc sets it from the processor's own name (i7: 0x0705). The computer's name and the serial number line are words in that window only
  (metal/about_label.h, off unless `defaults write -g BladeComputerName` / `BladeSerialLabel` are set). No serial number is given to macOS: System Information sends part of a real one to Apple.
- The owner dropped "Apple M3 Max": BladeChipName is deleted, programs see the true chip again.
- Kernel surface-mount-g3mo6kh0 has all of this, the quiet start with the logo, the new menu, the speed changes, the Preview and Shortcuts fixes. Staged in build/trial-26C91, not installed or run yet. Tests: 291 run, the 3 old failures and
  85 old errors; one test of flip.inc was out of date (it did not know the write that brings the picture back for a crash) and was corrected.

## 2026-12-23 22:00 Kernel surface-mount-g3mo6kh0 is FAULTY: restart loop on the laptop
- The owner installed it; it restarted again and again, and the stick was needed. No failed start reached the Data volume (no boot log, nothing in `last reboot`), so it stops early. Cause not known yet. Its quiet start restarted at a crash and
  hid the text; that is taken out: a crash always stays on the screen. Ruled out: the translator with late_import runs ordinary programs apart (build/hao-new), and the packed files differ only in the three intended ones.
- Next: the same changes with text, from the stick, for a photo. Never put a first run of an early start-up change on the drive again.
- For the stick: kernel surface-mount-ja97i158 (tools/trial_stage.py --stick, tools/stick_test.sh). build/trial-26C91 is the good ijcly4hc again.
- 22:06 Kernel surface-mount-ja97i158 starts from the laptop's own drive with text and 3.8 GHz (kern.uuid checked). So the loop of g3mo6kh0 came with the logo start or blade-hwp-max=43 (or -v missing); cause not known. Keyboard filter is loaded. The logo is staged with the same kernel, `trial_stage.py --logo` (3.8 GHz, blade-log); NOT run yet.
- Settings > General > About shows 64 MB: that is IOFBMemorySize (getVRAMRange's least size, tools/metal_bundle.py), a label. Metal may use 10922 MB. To do: the label; name and serial label there too (SwiftUI, about_label.h works only in System Information).
- 22:14 FOUND, the start-up loop: photo of the logo start, vm_resident.c:1894 (pnum rising), from vm_free_delayed_pages. RSI = page 0x6b8cf (1.7 GB) after nearly all pages (4.05 of 4.06 million): a low area listed last in the firmware's memory map, which the bigger logo loader brought about. entry/boot_exit.h now sorts the map (tests/map_order.c). Diagnose Mode starts from the same loader. The sorted logo loader is staged, NOT run yet. blade-hwp-max=43 comes much later in the start, so it did not cause this; still not run.
- 22:3x The sorted logo loader starts from the drive (owner's word): the loop is fixed.
- 22:45 START-UP TIME, measured on the 22:23 start (kernel clock): drivers and disk 5.6 s (3.0 s of it waiting for BladeBattery), launchd exec at 09.8, then 13.6 s with next to nothing in the log, first boot task 24.9, dirhelper 2.5 s, loginwindow spawned at 29.4 = about 25 s. Text start of 22:06: first boot task about 29 s in.
  Not the translator: launchd in hao takes 0.1 s here, also without saved translations. Cause of the 13.6 s NOT known. Lead: the Intel library cache is decmpfs-compressed (6.9 GB as 2.5 GB), read at about 650 MB/s with all time in the kernel; not shown that all of it is read.
  Kernel surface-mount-xtfk6tb9 (staged, `trial_stage.py --logo`, NOT RUN): blade-start-watch=1 prints launchd's addresses ten times a second ("blade-first", read with log show); waits for drivers at most 0.5 s with the logo (Diagnose Mode as before); HWP on before launchd, not only at the login (3.3 -> up to 3.8 GHz).
- Pectin (github.com/Cosmo/pectin, MIT, macOS on a Raspberry Pi 5) read. ARM processor, so macOS 27 runs without translation; Apple's VM kernel. Its own figures: 59.6 pictures/s for a Finder drag in one test, about 18 buffer changes/s in another; "can still stutter". To check in our driver: 1. does QuartzCore draw our desktop in RGBA16F instead of BGRA (docs/runtime.md, Desktop compositing); 2. reuse of heap textures for blur and shadow; 3. submit without waiting between jobs; 4. small jobs in between without ending the large one (commit 890c130, mostly for tile GPUs).
- Labels still to do: IOFBMemorySize (64 MB), name and serial in System Settings.
- 23:00 THE 13.6 s HOLE EXPLAINED (start of 22:35, kernel xtfk6tb9, "blade-first"): 12.0 s of it is our own `cs_native4k_prepare` (patches/0004): the Intel library cache is signed in 16 KiB blocks, we check 4 KiB pages, so every start read, decompressed and checked all 6.9 GB when launchd mapped it. That start: launchd at +5 s (0.5 s driver wait works), fsck 14 s later.
  Fix, built in surface-mount-azszfadd, NOT RUN: `tools/cs4k.py` makes the page checksums once (51 MB, each 16 KiB block first compared with Apple's signed checksum), `rootprobe/cs4k.h` takes them if they fit blade-cs4k= (SHA-256 of the file's first page) and the kernel's own cdhash; anything else: the old way. The installer writes the file to /System/Volumes/Preboot/blade-cs4k. A new macOS needs a new file (else only slower).
  Unknown until run: pages are no longer in memory after the start, so first use of libraries reads and decompresses them then.
  Tests: 295 run, the same 3 failures and 85 errors as before; new test_cs4k (2) and test_install_main (1 more) pass.
  Left in the start: launchd sleeps 1 s after fsck, dirhelper 2.5 s.
- Pectin's ideas against ours: 32-bit pictures: the fitted desktop already arrives as BGRA or l10r (not measured for blur layers in between). Heap reuse: the library has real heaps. Waiting between jobs: happens inside libxnu_m2v.dylib, for which we have no source here; NOT checked. Scaling by the display hardware: we do NOT: at 1600x1067 each picture is drawn at 3200x2134, drawn again to 2400x1600 (bladeFit) and waited for. Candidate: Tiger Lake's pipe scaler. drag_test.sh 22 Dec: 47% of a core at 1200x800, 337-362% at 1680x1120 (before later fixes).

### 23 December 2026, 23:30: programs that write ARM code while running (.NET, JavaScript, Go), private try-out only
- 22:48 start: the checksums file works, all 7 parts of the library cache load in 0.6 s; kernel to login programs 8.4 s (was about 25 s).
- `hao/generated_code.py SOURCE COPY` holds all our changes to hao; `tools/hao_build.py OUT` builds it (85 files). Nothing of it is installed.
- Right so far: a small ARM program that rewrites its own code from 4 threads; Go (`language_server --stamp`, 6 of 6, before 0 of 4);
  Antigravity's JavaScript runs without --jitless; Rhino 9 starts .NET, loads RhCommon, then stops with "Internal CLR error (0x80131506)".
- Causes found: hao put call stubs in place of code addresses that programs use as data (.NET's code patterns, Go's end-of-code mark);
  a signal handler that moved pc inside an instruction made it run twice; registers of a stopped thread could not be set.
- System stopped at 23:18:42, seconds after a test with Rhino and Antigravity together; no panic report, log just ends. Cause not proven, a hang of
  the graphics by Antigravity is suspected. Until that is known: one program at a time, no Antigravity window.

## 2026-12-23 23:50 Rhino 9 and Antigravity open their first windows on the new translator. NOT INSTALLED
- How to test: a normal start with `DYLD_LIBRARY_PATH` pointing at the new library (`tools/try_app.sh APP`). The program keeps its own identity and its helpers get the new translator too.
  Started through our own `hao` program, SecCodeCopySelf answered "hao-...", so Rhino's check of its own signature ended it with code 1. Through the kernel the check passes; nothing in Rhino is changed.
- Rhino 9.2: .NET 10 starts, plug-ins load, "Licensing" window shown after about 55 s, then 0.5% processor. Not seen yet: anything after the licence window. Its `dotnet` helper crashed twice
  (signal handed over with a bad stack pointer; abort in BladeMetal's device start), open.
- Antigravity 2.43.0 with --disable-gpu: window shown, language_server and page running. Open: main program at about 220% processor. Not tried again WITH the graphics chip (suspected in the stop at 23:18, not proven).
- Fixed: fork while another thread writes translated code. Hardened programs were ended (EXC_GUARD, DEALLOC_GAP). Test, 400 copies: 111 ended wrongly without the fix, 0 with it.
- Also new since 23:30: guest unw_* functions, objc_msgSend_stret names, dlsym on a library looks in the libraries it links.
- Start is slow because every finished translation belongs to the old library; they must be made again when this one goes into a kernel.
- Read: mxhm11cr/WSM (Apache-2.0) is macOS in a virtual machine on Windows, no translator of its own. It names linuxkid473/maclator (MIT; ARM to Intel, runs Chromium and VS Code by its own account)
  and steelbrain/metal2vulkan (GPL-2.0-or-later or LGPL-3.0-or-later). Not checked whether the latter is the source of our libxnu_m2v.dylib. Nothing copied from any of them.

## 2026-12-24 00:00 Kernel surface-mount-rkz9j0tj with our own build of the translator. BUILT, NOT STARTED
- tools/more_definitions.py now packs build/new-translator (libhao.dylib 9ba865336044...) in place of the library corrected by translator_fix.py. Owner: Rhino 9 works with it (tools/try_app.sh).
- The first start is slower once: all finished translations are of another build; the job local.blade.translate makes them again (972 of 973 of Apple's programs in 15 s here, as a test).
- 35 commands of macOS gave the same on both translators. tests/test_new_translator.py: 4 passed. Whole set: 299 run, 3 failures, 85 errors, as before.
- Boot ideas that hold in our code, for the next kernel: driver wait 0.5 s (rootprobe/probe.inc), blade_gpu_screens' 200 ms, top speed for the first 20 s, SHA instructions in the loader.

## 2026-12-24 00:15 Kernel surface-mount-rkz9j0tj (our own translator) RUNS; next one, surface-mount-de3gvn3t, for a faster start is BUILT, NOT STARTED
- rkz9j0tj started 23:57:57, no new crash reports after 3 minutes; the job made the translations again (Applications: 238 made, 1 valid, 1 failed).
- surface-mount-de3gvn3t: SHA-256 of FLAT.BIN with the chip's instructions (efi/sha_fast.h): 0.66 -> 0.11 s for the same file in a normal program; in the firmware not measured. tests/test_sha_fast.py: both ways agree, damage found.
  No driver wait with the logo (blade-settle=10 brings the half second back). blade_gpu_screens only with -v. Highest speed until 25 s, then the everyday request (blade-hwp-boot=0: never).
- 1600x1067, next: XnuDisplay.cpp's registerForInterruptType refuses kIOFBConnectInterruptType, so the connect-change notice that ends CoreDisplay's state 0x13 cannot be sent. Cause of the load: likely, NOT shown.
- Tests: 300 run, 3 failures, 85 errors, as before.

## 2026-12-24 00:25 Faster start RUNS (surface-mount-de3gvn3t); the switch behind the load at 1600x1067
- From the kernel's start to "Early boot complete": 9.66 s before, 8.56 s now (one start each). The loader's 0.55 s come before that and are not in it.
- CoreDisplay redoes the colours of every picture while its state is 2 to 4 (BuildTransactions twice, RunGPUDisplayPipe). The state is only ever set when EnableWSAA() says yes: the preference
  enableWSAA, any user, this host, com.apple.CoreDisplay = /Library/Preferences/com.apple.CoreDisplay.plist, read at WindowServer's start. Read in the code, NOT tried.
- tools/smooth_test.sh turns it off for one start (a job removes it again a minute after the start). Before (ws_load.sh, 1600x1067): box 30 a second 61%, 60 a second 52%, nothing moving 17% of a core.
- audiomxd loops from 14 to 30 s after the start (about 120,000 log lines a second, BTAudioRoutingRequest); ends by itself. Cause open.

## 2026-12-24 00:25 enableWSAA off for one start: WindowServer's load at 1600x1067 is about HALF
- ws_load.sh 3 minutes after the start (one run each, machine still busy from the start), before -> now: box 30 a second 61 -> 29%, 60 a second 52 -> 31%, nothing moving 17 -> 9% of a core.
- The job took the setting away at 00:21 as planned; WindowServer had read it at its start. How it looks (colours, flicker, smoothness): owner to say. Then tools/smooth_test.sh --keep.

## 2026-12-24 01:00 Bambu Studio starts; OpenGL on the chip is possible; Wi-Fi 6 setting; dashes not found again. Kernel surface-mount-gvb76r2b, NOT run yet
- **Bambu Studio** is universal and runs as an INTEL app: the translator has no part in it. It ended because only Apple's software OpenGL is on offer, and that cannot take a view of size 0
  (QuartzCore "CABackStoreIsUpdating_ (b)", or a lock that is never given back). metal/gl_empty.h: a view goes to OpenGL only once it has a size. 14 cases (tests/gl_empty.m, tests/test_gl_empty.py) pass.
  Bambu opened its main window and its setup window with the complete new plug-in (swap.dylib, not installed), about 5% CPU. NOT tried: the 3D page, slicing, a printer. The 3D page draws on the processor: slow.
- newCommandQueueWithDescriptor: returned nil; it makes a queue now. sudo bash tools/install_metal.sh (own step: install_main.sh does not replace /Library/GPUBundles).
- **OpenGL on the chip:** Apple's AppleMetalOpenGLRenderer has an Intel version. With IOGLBundleName, vendorName "Intel" and the queue it answers "Intel Iris Xe, 4.1 Metal" (build/glass/glhw.m, test program only).
  Missing: newGLDrawable, protocol MTLGLDrawable (10 messages), and its way to WindowServer (surface id). agy's notes: build/audit-20261223/agy-gl/answer.md (partly guesses).
- **Wi-Fi 70 Mbit/s:** connected on 2.4 GHz, channel 11, 20 MHz, 802.11n, link 144 Mbit/s. No packet lost in 220, one drop at the start; 159 ms delay under load. Fix31 leaves Wi-Fi 6 off without itlwm_he=1:
  now in tools/trial_stage.py, not run yet. Whether the owner's router offers 5 GHz under the same name is not known (macOS hides the names from us). OpenIntelWireless is older (2024); Ersiter's is the live one.
- **Dashes:** 22 pictures of glass over another window: 0 specks. The owner's video is from before the last kernels. Separate and real: a program that reads a picture right after IOSurfaceLock gets it unfinished
  (40 of 40 without waiting, whole 30 ms later): screen copies have black bands. Lock must wait for the chip: to do.
- Screen: 1600x1067 at 120 Hz, CVDisplayLink 120.02 a second. How many pictures really reach the panel while something moves is not measured.
- Tests: 301 run, 3 failures, 85 errors: the old ones, plus the new test passing.
- agy on start-up and 120 Hz: build/audit-20261223/agy-speed/answer.md. Order taken over: (1) count the different pictures that really reach the panel (frame counter + PLANE_SURFLIVE + a small hash),
  (2) WindowServer's lists first, clock held while pictures flow, (3) show WindowServer's own picture without the processor's copy, (4) interrupts and the next list ready, (5) the display chip's scaler last (highest risk).
  Start-up: who writes 2.4 million log lines (audiomxd is one), Mesa's shader cache for WindowServer kept over a restart?, dirhelper, uncompressed library cache, picker's 0.5 s, old log copied later.
  Already there, agy did not know: the pointer's own plane, 1350 MHz graphics clock. Its gains are mostly guesses.

## 2026-12-24 01:12 Kernel surface-mount-gvb76r2b runs (started 01:05); Bambu Studio works (owner); Wi-Fi 847 Mbit/s down, 1013 up
- Wi-Fi with itlwm_he=1: 802.11ax, channel 64 (5 GHz, 160 MHz), link 2401 Mbit/s (was 802.11n, 2.4 GHz, 144). networkQuality 847 down / 1013 up; 0 of 180 packets lost during it. Measured 7 minutes after the start:
  how it holds for hours, and after the lid was closed, is not known. Channel 64 is a radar channel: the router may have to leave it at times.
- Bambu's report of 01:02:53 is from before the plug-in was put in place (01:05:12). enableWSAA=false is kept.

## 2026-12-24 01:25 GOG Galaxy (ARM only): two translator faults fixed, kernel surface-mount-32xqwqaj staged (--logo), NOT installed or run
- Installer refuses by hw.optional.arm64 in its Distribution script. build/gog/make.py (checks the original's sha256) makes "build/gog/GOG Galaxy for this laptop.pkg": only that question and
  the first start's QTWEBENGINE_CHROMIUM_FLAGS=--disable-gpu are changed, 15 of 17 files equal. Unsigned. To be opened only after the new kernel runs: build/gog/neon says "new translator".
- hao/generated_code.py: (1) macho.c export lookup accepts empty branches as Apple's loader does (OpenSSL, SQLite, zlib of GOG: 74 names were missing);
  (2) hostcpu.c: neon, AdvSIMD, armv8_crc32, FEAT_CRC32, floatingpoint are told to every ARM program, the architecture names still only to listed apps. edit() of the same file twice now adds up.
  Two new tests failed before and pass now. Full tests: 303 run, 3 known failures, 85 known errors. Rhino opens its window with it.
- GOG from the test folder: runs, makes its window, ends itself after 21 s: "Communication Service is not installed". SIDE EFFECT of that run: it installed its root helper com.gog.galaxy.ClientService
  (/Library/PrivilegedHelperTools, /Library/LaunchDaemons) and made /Users/Shared/GOG.com. The owner was told.
- Owner wants games, first Cyberpunk 2077: ARM only, at least M1 with 16 GB, 92 GB. Our Metal lacks tessellation, ray tracing and more: not expected to run now. OpenGL on the chip moves up the list.

## 2026-12-24 01:50 Cyberpunk 2077: NullMoth already runs it (RTX 5060, translated ahead of time); my "not expected to run" above was wrong
- Their changelog: 85 pictures/s at 1080p with DLSS and frame generation on an RTX 5060 with 8 GB; about 40 to 47 without ray tracing. Our chip: RTX 3050 Ti Laptop with 4 GB, so much less; not measured.
- Our installed NVMTL contains the game's profile (name "Cyberpunk2077", identifier com.cdprojektred.cyberpunk...): Apple family 6 for this program only, samplers, memory in the chip, shaders translated beforehand.
  Checked with a stand-in ARM app without the chip: a native library under hao sees that name, that identifier and macOS 27.
- Ray tracing: the profile's 6200 MB answer is not given to a 4 GB card, so the game will not offer it. Right as it is.
- Gaps of the driver, from its class tables (build/gog/static.m, no device made): fast file loading (MTLIO), rasterization rate maps, tensors, texture view pools, Metal 4 archives, machine learning encoder. The game is not known to need one.
- Risk: the profile's light repair is tied to the exact output of NullMoth's translator (shader d57e32ce -> bd4ccf94); ours is changed, so it may not fit: then lights look wrong. To be looked at in the driver's log on the first run.
- "Cyberpunk2077" added to BladeNvidiaApps. Order: kernel surface-mount-32xqwqaj, GOG, download, start the chip, start the game.
- 01:56 the owner installed kernel surface-mount-32xqwqaj (runs since 01:27) and GOG Galaxy: it runs and ended normally. First start uses all cores for about 40 s. The game is not downloaded; the NVIDIA chip is not started in this session.
- 02:15 GOG's slowness: the translator's code area (256 MB) is smaller than the saved translations of GOG's web engine (up to 381 MB a file); once full, every new instruction costs a search and runs alone. hao/generated_code.py: area 1024 MB, table up to
  2^24 with a quarter free. build/new-translator has it; NOT in a kernel, not tried with GOG. test code_made ran into its 45 s limit once; alone and 12 at once it passes in 1 to 4 s; the longer repetition was stopped by the owner: repeat it.
- The owner removes GOG Galaxy (tools/remove_gog.sh) and wants to install an Intel version instead.
- 02:20 GOG Galaxy 2.0.100 (Intel, OpenGL by Apple's software renderer): one core busy, pieces of the window missing. With CGLChoosePixelFormat refused (build/gog/gl/nogl.c, tools/gog.sh) its web engine draws by itself: whole window, almost idle. Owner: works.
  The owner downloads games from the web site. Next: repeat the test code_made, then a kernel with the larger translator limits.
- 02:40 Frostpunk 1.1.1 (Intel, Metal): black. 20 of its 3609 shaders (the light) were refused: llvm.memcpy with an i32 alignment (before LLVM 7), DeclaredSignatureMismatch. metal/old_copy.h takes the
  number out in the plug-in, same file length, new SHA-256; all 43 compute shaders compile. Own step tools/install_metal.sh (46f9a4bd), NOT installed, NOT seen in the game yet.
  libxnu_m2v.dylib was built from build/m2v on the Razer (build-mac.sh, C layer included); that folder is not on this laptop.
- Translator: fork costs 0.17 ms for each MB of MAP_JIT memory, used or not (measured, native program). Code memory now comes in pieces of 64 MB of a reservation of 1 GB that children do not inherit:
  115-122 copies in 4 s (installed: 52-57); the program with 4.4 million pieces finishes. tests: 7 of 7.
- 02:36 Frostpunk with the shader fix: no shader refused, still black. Every render target is empty: the game asks for `reflection` of each pipeline (options 1), our plug-in answers nil, so it binds no buffer
  and no texture (build/frost/probe2.m, shots/log2.txt). Needed: MTLRenderPipelineReflection / MTLComputePipelineReflection from the AIR metadata. agy writes a draft (build/audit-20261223/agy-refl).
- 02:42 Cyberpunk 2077 2.5.1 (GOG, 74 GB, ARM, hardened) started for the first time and ran 59 s on the INTEL chip (the NVIDIA chip was not started since the restart): 723 compute pipelines refused
  (Abi UnknownKey llvm.module.flags agx.allow_mismatched_component_counts), new_texture OutOfMemory, then memmove to address 0. Not yet run on the NVIDIA chip. tools/start_cyberpunk.sh starts it with a log.
- Kernel surface-mount-5svi_v34 (translator with pieces) is staged, NOT installed.
- 02:47 full tests before surface-mount-5svi_v34: see build/all.log; the three known failures only.
- 02:52 start_nvidia.sh said 'did not start' though it did (kernel log empty: log show has no kernel lines at all; why is open). Both scripts now look for NVRMDisplay with gpu-id. The BLADE stick was not seen (nothing external).

## 2026-12-24 02:57 WORKS: Cyberpunk 2077 (GOG, ARM) draws its title scene on the NVIDIA chip (installed translator, NullMoth's plug-in, surface-mount-32xqwqaj)
- Start to "press space to continue": about 4 minutes, mostly black, with the loading icon. Picture correct (fire, reflections, city). Not yet: menu, play, pictures per second.
- Why it crawls: "code cache full (256 MB, 1705354 blocks): new blocks run in the interpreter". The new translator has 1 GB; start_cyberpunk.sh now uses build/new-translator through DYLD_LIBRARY_PATH (the game's signature allows it), so no restart is needed to try. NOT measured yet.
- Next for speed: FMLA/FMADD is emulated with TwoSum on SSE2 (about 100 instructions; double: helper when FZ is set). The CPU has FMA3.
- An ARM program signed without the hardened runtime always runs interpreted ("no W^X mapping"), 10 of 10, installed and new translator alike; hardened 0 of 10. To look at: tools built by people themselves, Homebrew.
- 02:57:28 crash in the game's own benchmark (~1:45 in, old translator): "nvRes 0x51" (no memory) about 80 times, then channel fault (FAULT_PDE), then memmove to 0. Settings were already Low, textures Low, MetalFX Balanced, 1600x1067. NullMoth's profile for this game is made for 8 GB cards. The same end as on the Intel chip at 02:43.
- start_cyberpunk.sh now sets NVK_LOCAL_MAP_SYSMEM=1, NVMTL_SHARED_VRAM=0 and the plug-in's log (build/cyberpunk/*.nvmtl.log), and uses the new translator. Checked: the variables and the library reach a hardened ARM program started this way. NOT tried with the game yet.

## 2026-12-24 03:05 Order set by the owner: 1. the NVIDIA chip by itself; 2. ARM apps run by themselves, unmodified; 3. ARM to x86 speed; 4. the game smooth, near Windows. Ask agy and GPT for help.
- 03:10 WORKS (plug-in tried in the game, not installed): Frostpunk draws its title screen completely. The plug-in now answers with what a pipeline's shaders take (metal/pipeline_facts.h, drafted by agy). All 3609 shaders read, 301 of 301 compared equal with llvm-dis, sanitizer clean. build/auto-plugin.
- NVIDIA by itself, BUILT, not run: driver without the 3-second pauses (they were 20 of them), `blade-nv-auto=1` lets the first listed program start the chip (metal/nvidia_start.h). Selector 77 puts the ACPI tables in the registry (needed for nvrtd3res = switching the chip off by itself).
- Answers: build/audit-20261224/gpt-answer.md (speed, apps, code memory), agy-fma-answer.md (real FMA3).
- 03:30 READY, not installed: kernel surface-mount-10l11hss (staged in build/trial-26C91; copy build/trial-26C91-surface-mount-10l11hss): NVIDIA starts by itself for listed apps, translator with hardware multiply-add (hao/fused.inc: float 16.5 -> 3.7 ns, double 20.4 -> 3.7 ns, bit for bit the interpreter's results) and a short way for 139 small library functions (strlen 40 -> 11 ns, malloc+free 124 -> 49, locks 80 -> 25). `tools/install_metal.sh` = the plug-in of build/auto-plugin.
  Tests: 309 run, 3 known failures, 85 known errors (no fixtures here). New: test_fused, test_nvidia_choice (start, pretend driver), test_pipeline_facts. Rhino 9 starts on it; Antigravity's window stays empty with old and new alike while the display sleeps: not judged.
- Correction: "ARM programs without hardened runtime run interpreted" is true only for files fresh from our linker on this laptop (the kernel holds pages written through mmap for changed). A copy (`cat`, `cp` without clone, download) is fine: no fault in the translator.
- Still slow for ARM apps: Objective-C messages to Apple's classes (107 ns against 3), callbacks (qsort 14 against 1 us), exclusives ldxr/stxr 18 ns, sshl/ushl by register 57 ns for 8 lanes. tests/arm_speed.c and tests/arm_calls.m measure them.
- 03:52 TRANSLATOR, measured in Cyberpunk (muted, screen locked, so nothing about the picture): 151 million instructions in 90 s went to the interpreter, 97% of the refused ones were results of zero after "too small" had been raised once (my shortcut and hao's own rules). Now 2 million in the same 90 s; the game's processor time 191 s -> 142 s. fmla on zeros 135 -> 5.7 ns, faddp 91 -> 5.2, uhadd (video) 88 -> 0.8, LDXR+STXR 18 -> 11. Messages between objects are sent without leaving translated code: own method 53 -> 31 ns, Apple's 121 -> 68. No direct jump into code that a program writes over (GPT's finding). Tests: tests/arm_steps.c (212 lines equal with the interpreter), tests/messages.m (equal with an Intel build), test_fused 3 OK, test_new_translator 7 OK. How to count again: build/auto-plugin/recount.py + count.py + why.py.
- NVIDIA while the game ran: performance state P0 (full), PCIe gen 3 x4 of x16. NullMoth's laptop power budget (`nvrmtgp=1`, follows the charger, live switch debug.nvrm_tgp_enable) is in our driver but NOT switched on: first the automatic start has to work on the real chip, then this alone.
- 04:02 TRANSLATOR, second round: messages 121 -> 53 ns (own class 53 -> 29), objc_retain+objc_release 141 -> 39, objc_retain_x19+objc_release_x20 176 -> 63, alloc_init+release 251 -> 145. Rhino 9 up to its start window: 74 s -> 56 s of processor time (one run each; time to the window did not change measurably, 27-33 s). hao's own test programs, old against new translator: build/guest (one.sh, eh1.sh). LESSON: never copy a new libhao over the old file (cp in place): the kernel stops trusting it and everything runs interpreted; use build/auto-plugin/ship.sh.
- 04:09 READY, not installed: kernel surface-mount-el_z4vp8 (staged; copy build/trial-26C91-surface-mount-el_z4vp8) = NVIDIA by itself for listed apps + the translator of both rounds. Replaces surface-mount-10l11hss. install_metal.sh unchanged (Frostpunk). Checks of the collection and the translator pack: all True.
- SPOTLIGHT cause found: -[CSSearchQueryContext compiledRankingFactsConfiguration] is called by Apple's Intel SpotlightDaemon and exists in no Intel library (27.3.1). spotlight/missing.m answers "none" (checked in our own program). Trial for one start of the helper: sudo bash tools/try_spotlight.sh (build/spot/missing.dylib), NOT run. If it helps, the kernel should load it for corespotlightd and managedcorespotlightd.
- 04:19 Full suite: 311 run, the 3 known failures, 86 errors = the 85 known + test_small_functions (hung for 60 s, about 1 run in 4). NOT the translator: a pure Intel program (4 threads on one pthread_rwlock + SIGALRM every 0.5 ms) hangs too when the handler takes 50 us (6 of 12 runs), 100 us (11 of 12), 200 us (12 of 12); below 20 us 0 of 12. All threads sleep in __psynch_rw_wrlock: a lost wake-up in the system's lock code (pthread.kext is Apple's own file; which part exactly loses it was not looked at). Not repaired. The test now keeps the signal out of that one lock: 48 of 48 runs end.
  corespotlightd and managedcorespotlightd have an Intel part of their own (Apple's) and run without the translator, so the addition cannot come from libhao. First the trial (tools/try_spotlight.sh), then decide how to make it permanent.
- 04:20 Cyberpunk, final translator, 90 s, muted, screen locked: no crash, no nvRes errors, processor time 137 s (142 s with the first round's translator: one run each, no real difference). What it draws was not seen.

## 2026-12-24 09:20 WORKS (owner's pictures): Cyberpunk 2077's main menu and settings are drawn; the NVIDIA chip started by itself (kernel surface-mount-el_z4vp8)
- After the restart of 09:08 no start_nvidia.sh was needed: NVRMDisplay has a gpu-id. Speed and the game itself: not reported yet.
- Fault: small icons (the arrows of the sliders, one square in the window) show other data in blue. Guess, not proven: the wrong or left-over texture, not a wrong decoder. Trials: tools/start_cyberpunk.sh 1 and 2.
- That start did not go through the script, so NVK_LOCAL_MAP_SYSMEM=1 and NVMTL_SHARED_VRAM=0 (4 GB card) were missing, and the game's settings are 2400x1600, textures High. To do: put both into the driver's profile of the game.
- GOG updated itself at 09:10 (2.0.102): its programs all contain an Intel part.
- 09:30 Owner: menu fine in all starts (so the blue icons did not come back, trial or not), but no save starts: "An error as occurred. Please refer to the log". All 57 archives complete by their headers. Most saves need the add-on, the menu shows it as not owned, and GOG Galaxy was not running (closed 09:11:38; the game reaches it through port 9977). Suspected cause, not proven. start_cyberpunk.sh now opens GOG first. If it stays: New Game, then the two old saves without EP1; many saves are marked isModded (from a PC).
- 09:33 Owner: the game still does not start from the menu, SKIPPED for now. Not known: whether New Game was tried, whether GOG was connected. Open when taken up again: that, saves made on a PC with changes to the game, the 4 GB settings in the driver's own profile.
- Next: the NVIDIA chip off when idle.
  Correction: at the 09:31 start GOG was open and took a storage request while the game ran, so a closed GOG is not (alone) the reason.

## 2026-12-24 09:34 NVIDIA chip off when idle: READY to try, NOT run
- The firmware's table SsdtGpu has the chip's power resource: \_SB.PC00.RP09.PRPD with _ON and _OFF (read with the driver's selector 77, taken away again with 78; tables in build/acpi, not for publishing).
- trial_stage.py --nv-off adds nvrtd3=1 nvrtd3res=\_SB.PC00.RP09.PRPD: same kernel surface-mount-el_z4vp8, staged (copy build/trial-26C91-el_z4vp8-nv-off). The driver's authors never measured this on a laptop. Off after 60 s without a program with work; on again for the next one.
- Limit: this works only once the chip was started since the restart; before that it stays as the firmware left it. To do if the trial works: also switch it off without a start.
- See the state: tools/nvidia_power.sh (reads the driver's nvrm-pm). Back: install_main.sh --undo.
- 09:47 Trial of --nv-off RUNS, chip NOT off: after 60 s without a program nvrm-pm goes to "suspended", about 4 s later "running" again, every minute (09:46:11/15, 09:47:15), openers 0, never "lost". Reads like _OFF refused and the driver taking the chip back; the code of the answer is in blade-boot.log (root only): tools/nvidia_power_log.sh, asked of the owner.
- 09:54 CAUSE of the refused switch: AppleACPIPlatformExpert::evaluateObject answers "bad argument" to every name longer than 4 letters; the driver passes a path. Fix: collection_probe.acpi_paths raises the limit to 96 in our copy (tests/test_acpi_paths.py). Also: config space kept before _OFF and put back after _ON (saveDeviceState/restoreDeviceState; nobody else does it at run time), a refused _OFF is not repeated, RTD3 messages go into our log. Sleep and wake of the driver itself: 4 of 4 right, wake 0.7 s.
  Kernel surface-mount-s63ml2ew, staged with --nv-off, NOT run.
- 10:01 WORKS (first half): kernel surface-mount-s63ml2ew, chip switched off 60 s after Geekbench: _OFF -> 0x0, "powered off", stays off (state still OFF minutes later, no wake in the log). NOT yet seen: switching on again (_ON, config back, resume). Saving in watts: not measured (on the charger).
- 10:04 Switching on again FAILED on surface-mount-s63ml2ew ("lost"; the laptop went on): _ON -> 0x0, the chip answers at once, config back, but BAR1's size control 0xbc0 is 0x801 (256 MB) instead of 0xc01 (4 GB) and the driver's one write of it did not read back, so it gave up. Fix built, NOT run: bladeWindowBack in tools/nvidia_core.py waits for the chip's own start-up (0x118234 = 0xff, readable when 0x118128 bit 0), then sets the size, up to 2 s, and logs all. That the start-up was the reason is a guess.
- 10:08 Kernel surface-mount-h1dnurap with that fix: built, staged (--nv-off), NOT run.
- 10:20 WORKS on the machine: kernel surface-mount-h1dnurap. Off after 60 s idle, on again for Geekbench 7: _ON -> 0x0, chip's own start-up done after 310 ms, BAR1 4 GB again at the first try (so "too early" was the reason), RM resume 0x0 in 997 ms. One full cycle seen. Not measured: watts. Not tried: many cycles, on battery, lid/sleep with the chip off. Still: before its first use after a restart the chip stays on.
- 10:20 Idle time 60 -> 10 s (owner's wish), tools/nvidia_core.py; kernel building, NOT run.
- 10:25 Kernel surface-mount-fse3ybgp (idle 10 s) built, tests as before (3 known failures). Staged with blade-model=SurfaceLaptopStudio1964,1: the laptop's own name and Microsoft's model number 1964 instead of "MSFT0,2" (no Mac's name); the picture app knows both. NOT run.
- 10:31 Kernel surface-mount-fse3ybgp RUNS (started 10:26); hw.model is SurfaceLaptopStudio1964,1, Geekbench 7 runs on the NVIDIA chip. Owner: "it is working". Switching off after 10 s: not yet seen in the log.
- 10:36 USB disks. An SSD (RTL9210 case, 512 GB, GPT, EFI + Windows data partition) comes up right (UAS, disk2), but never mounts: tools/usb_look.sh shows fskitd inside mount(2) without end. lifs.kext is macOS 26's
  (25G342) under 27.3.1's FSKit; that this mismatch is the reason is likely, not proven. macOS skips the kernel's own msdos and exfat drivers because its feature flags DiskArbitration/FSKitModulesProbe and
  FSKit/msdosUseFSKitModule are on (DASupport.m, Apple's source; tools/disk_flags.c answers 11). tools/usb_disks.sh turns both off in /Library/Preferences/FeatureFlags/Domain, sets DAMountMethod=kext and tries the
  disk read-only. NOT run. Does not cover NTFS. Also seen: the new model name made macOS keep its network settings under a new name (preferences-MSFT0,2.plist is the old set).
- 10:42 Geekbench 7's GPU test finished on the NVIDIA chip (about 13 min), but its site again answers "Pre-Release Hardware Blocked", also with the laptop's own model name. So the name was not the reason. No score kept on the laptop. We do not pose as a Mac model for it.
- 10:50 tools/usb_disks.sh's feature flag files are NOT followed: macOS answers its flags from a table in shared memory (com.apple.featureflags.shm) that /usr/libexec/init_featureflags makes at start-up, and local
  files seem to count only on Apple's internal systems (os_variant_allows_internal_security_policies in that program). So our translator answers for diskarbitrationd (ARM only): feature_enabled in
  hao/generated_code.py says "off" for these two flags only. DAMountMethod=kext in the disk service's own settings (written by the same script) is needed too. Test in tests/test_new_translator.py passes; the
  kernel with it is being built, NOT run. The kernel's exfat driver itself: never tried; tools/exfat_test.sh (sudo, a 64 MB image, not a real disk), NOT run.
- 10:50 Kernel surface-mount-cj40apg8 with it: built, staged (--logo --nv-off), NOT run.
- 10:58 CORRECTION: after the restart of 10:55 an Intel program (tools/disk_flags.c, not translated) hears 00 too: the files in /Library/Preferences/FeatureFlags/Domain ARE followed, from the next start-up on.
  The translator's own answer (feature_enabled) is then only a second safety and could go. Installed kernel should be surface-mount-cj40apg8. hdiutil attach/create fail with "Device not configured";
  "diskutil image attach --noMount" works: tools/exfat_test.sh uses it now. The exfat driver itself: still not tried.
- 11:05 tools/exfat_test.sh: ALL RIGHT. The kernel's own exFAT driver wrote and read back a practice disk twice, fsck clean. A real FAT/exFAT stick: not yet tried.
- CORRECTION: the owner's SSD volume "WIN" is NTFS, not exFAT as first guessed. NTFS has no kernel driver; it always goes FSKit -> lifs.
- CAUSE of the hanging mount (read from both programs' code): 26 of lifs' messages lack the 32-byte audit token at the end that fskitd of 27.3.1 demands, and "reclaim" lacks a 4-byte lookup count. fskitd drops
  such a message without an answer; lifs waits without a time limit. Then three answers are longer than lifs accepts (attributes set 0xe0 for 0xd8, mounted 0x118 for 0x108, clone 0x208 for 0x1d0; the first two only have
  new fields at the end). Fix: rootprobe/darwin27/lifs.inc (lifs' calls only, the automounter shares the numbers) and collection_probe.lifs_answers; tests/test_lifs.py checks each length. Reclaim sends a fixed large
  count, as good as 26 was, without 27's protection against a lookup at the same moment. Cloning a file on such a disk is refused. NOT run.
- OpenCore has nothing for this: it starts Apple's own Intel macOS, whose lifs and FSKit are of one version; its NTFS/exFAT drivers serve the boot menu only.
- 11:14 Kernel surface-mount-cjv7cd1r with the lifs fix: built, checked (37 of 37 send calls go through blade_lifs_send, answer table has the new sizes), staged (--logo --nv-off), NOT run.
- 11:17 WORKS on the machine: kernel surface-mount-cjv7cd1r. The owner's NTFS SSD opens by itself (mount: ntfs, fskit, read-only); 1 GB of a file read at 1000 MB/s. So the version mismatch in lifs was the cause. NTFS is read-only, as on every Mac. Not tried: a real FAT/exFAT stick, unplugging while in use, ejecting, many hours.

## 2026-12-24: Thunderbolt 4, first step (built, not yet run)
- Chip 8086:9a1b (TDM0, 0:d.2) is awake, no driver had it. The owner's dock (Intel hub 8087:5787, two monitors on it) works over plain USB only; no monitor is seen.
- Route: Apple's own Intel drivers (25G342 IOThunderboltFamily 9.3.3, AppleThunderboltNHI 7.2.81). Class AppleThunderboltHALType4 (Ice Lake) does the register steps of Linux's icl_nhi_ops (0xfc force power, 0xc8 ready), which Linux also uses for 9a1b. The router should take the general class IOThunderboltSwitchUSB4 (read in the code, not seen running). Dock class IOThunderboltSwitchIntelJHL8440 is there. D3CX/D3CE exist in the firmware's TDM0.
- Open: firmware or macOS in charge? No USB4 _OSC in the tables; Linux reads 0x39944 bit 31.
- New: thunder/kext (BladeThunder, a hand switch), tools/thunder_kext.py, tools/thunderbolt.sh look|start, tools/thunder_ask.c, tests/test_thunder.py. Apple's rule needs the property blade-thunder, set only by "start"; nothing starts with macOS. Boot arguments tblog=1 tblogmode=1.
- Kernel surface-mount-_qr_0uxk, staged in build/trial-26C91. Tests: 318 run, the 3 known failures, 85 known errors.
- Missing for later: PCIe tunnels (AppleThunderboltPCI*Adapter, bus and memory room on TRP0/TRP1), monitors: DP adapters, and XnuDisplay has one built-in screen only, no outside connectors.

## 2026-12-24 12:05: Thunderbolt: the laptop's firmware already connects the dock (measured)
- Kernel surface-mount-_qr_0uxk ran `thunderbolt.sh look`: ready 0x80004703, firmware 0x800001a1 (bit 31: the firmware runs the chip). Behind TRP0 the dock's PCIe bridges are there (8086:5786, buses 245-249): the PCIe tunnel is up without any driver of ours.
- So Apple's Thunderbolt driver is not needed for the dock and would fight the firmware; `start` now refuses. A device behind the dock's PCIe has not been tried (the bridges have no memory range yet).
- Next is the picture: `thunderbolt.sh monitors` (thunder/kext/monitors.inc) reads the hot-plug state and asks each monitor for its name over AUX, then puts everything back. Built, not yet run. After it: PLL, link training, a second pipe and a second screen in XnuDisplay.
- Kernel with it: see build/trial-translator.name. tools/remove_gog.sh also removes one settings and one log file.

## 2026-12-24 12:17: first `thunderbolt.sh monitors` (kernel surface-mount-s6bd5nb7)
- Ran cleanly, put everything back. Hot-plug state 0 on all four ports, before and 200 ms after the USB-C part was kept awake: no DisplayPort line, neither Thunderbolt nor USB-C. The PCIe link of the dock was up at the same time (now TRP1). The laptop's firmware had hot-plug on for ports 0 and 1 (ctl 0x88).
- So it is not known yet whether the firmware makes a DisplayPort line at all without a driver's word. Next: `watch` (asks for 40 s while the dock is plugged in again), and whether the monitors work through this dock elsewhere / show the start-up logo.

## 2026-12-24 12:25: USB hubs; monitors still unseen
- Owner: mouse and keyboard on the dock do not work. Cause: AppleUSBHub was never in the kernel's collection, so a hub enumerated (8087:5787, 1d5c:5801) but nothing drove it. Added SURFACE_HUBS (root_mount.py), tests/test_hubs.py. Kernel surface-mount-9h4scn20, staged, not yet run.
- `thunderbolt.sh watch`, 75 looks in 40 s while the dock was unplugged and plugged in again (macOS survived it, the PCIe bridges came back): no DisplayPort line at any time.
- Linux's icm.c has no display step: with the firmware in charge the video tunnel should come without the system's help. GPT and agy asked: build/audit-tb-20261224/.

## 2026-12-24 12:37: hard stop at 12:31, cause unknown
- Running kernel surface-mount-s6bd5nb7. From about 12:26 new programs could not connect to WindowServer (they waited in SLSServerPort), its processor time stood still; the last system message is 12:31:05, with no shutdown and no panic report. A second, ordered restart followed at 12:34.
- Not proven, but possible: my test_gl_empty opened windows during the full test run; mediaanalysisd was using 3.5 cores; `thunderbolt.sh watch` had written to graphics registers ten minutes earlier. The new kernel (9h4scn20) was not installed and is not the cause.
- agy (build/audit-tb-20261224/agy.md): no DisplayPort line most likely means dock, cable or monitor give no signal, or the firmware waits for DRIVER_READY. Its best test: one monitor straight into the laptop's USB-C socket. Its claim that 8086:5786 is Barlow Ridge is marked a guess.
- New: tools/look_crash.sh (reads our logs after a crash).

## 2026-12-24 12:50: dock mouse and keyboard work; the monitor is there
- Owner: mouse and keyboard on the dock work (kernel surface-mount-9h4scn20, hub driver). The dock calls itself "Thunderbolt 5 Docking Station".
- 12:44, after a restart with the dock plugged in: `thunderbolt.sh monitors` finds one monitor on port 1 (state 0x2): "ZQE-CBA" 3440x1440 at 100, DisplayPort 1.2, 5.4 Gbit/s, 4 lanes. So the firmware makes the video line without a word from macOS. The second monitor is not seen yet. Why nothing was seen before the restart is not known.
- New, untested on the chip: thunder/kext/light.inc + light_words.h, `thunderbolt.sh plan` (says only) and `light` (test picture for 30 s, then all is put back). Pipe C, second half of the picture buffer, Thunderbolt clock; refuses when something is not as expected. tests/test_thunder_light.py.
- agy's answer had wrong values (DDI_CLK_SEL for Thunderbolt is 0xC to 0xF, not one-hot; the Thunderbolt PLL has CFGCR0/1; MBUS_CTL is 0x4438c); checked against i915 v6.12.
- Crash of 12:31: look_crash.sh shows no panic; the log of that start was already overwritten. WindowServer held 700 to 1287 MB of graphics memory in the start after it.

## 2026-12-24 13:05: test picture ready to install
- Kernel surface-mount-5mckf2v8, staged: hub driver plus `thunderbolt.sh plan|light`. Kernel checks right; 327 tests, 3 known failures, 85 known errors (test_gl_empty left out: it opens windows on the desktop). The test picture itself has not run on the chip.
- GPT's review (build/audit-light-20261224/gpt.md): memory is kept when the pipe does not stop, no picture on a pipe that does not run, waiting times and strengths as Linux. agy: no answer after 15 minutes.

## 2026-12-24 13:06: FIRST PICTURE on an outside monitor through the Thunderbolt dock
- Kernel surface-mount-5mckf2v8, `thunderbolt.sh light`. The owner saw the bars on one monitor. Measured: 3440x1440, 543.5 MHz, 4 lanes of 5.4 Gbit/s, link 77 77 01, 100 pictures in a second, never dry; afterwards the pipe stopped, the port idle, all put back. Kept: build/thunderbolt-first-picture.txt.
- Works as written: pipe C + second half of the picture buffer, Thunderbolt clock 0x54/0x3000 (38.4 MHz crystal), DDI_CLK_SEL 0xE for 5.4.
- Only port 1 has a monitor (state 0x2); the second monitor gives no line on port 0.
- Next: a second screen for macOS: a second IOFramebuffer beside XnuAppleIntelFramebuffer (XnuDisplay.cpp), its own display pipe in XnuCpuMetal.cpp (XnuDisplayPipeUserClient), pictures of its own and flips on 0x7219c; then plugging and unplugging while running.

## 2026-12-24: second screen for macOS on the outside monitor — built and staged, never run on the hardware

Kernel surface-mount-3ncnglys (copy `build/trial-26C91-surface-mount-3ncnglys`). Before it: surface-mount-5mckf2v8.
Code: `thunder/kext/outside.h`, `outside.inc`, `light.inc` (three pictures), `BladeThunder.cpp` (`screen`), `metal/kext/BladeOutside.cpp`, `outside_show.inc`, patches at the end of `ACCELERATOR` in `tools/metal_bundle.py`, `tools/thunderbolt.sh screen`.
Reviews by GPT and agy in `build/audit-screen-20261224/`; their points are fixed, except:
- the picture table has no common allocator: 0x08000000-0x0affffff and 0x74000000-0x79ffffff were compared by hand with our other users (0-15 MB, 0x60000000, 0x70000000, 0x71000000-0x73ffffff), and `outsideReady` refuses if the built-in screen's picture or pointer lies in the first.
- BladeThunder's thread never ends (the driver is never unloaded; it keeps itself).
- The refresh callback is not locked (its target, the screen, never goes away).
Never at start-up: only `sudo bash tools/thunderbolt.sh screen`, then `thunderbolt.sh desktop` (restarts WindowServer; logging out does not on macOS 27). Software pointer, one size, one monitor. A restart ends it.

### 15:27, first try (3ncnglys): refused safely, nothing was lit
The first connected line was port 0 with 2.7 Gbit/s x 4 (at 13:06 it was port 1 with 5.4): too slow for 3440x1440 at 100. Probably both monitors are connected and the dock gives the second one what the first leaves (not proved). Report: `build/thunderbolt-screen-slow-line.txt`.
Now `lightBest` tries every connected line at the monitor's own speed, then at 60 (CVT reduced blanking, 319.75 MHz). Staged: surface-mount-7hahwpwn.
The crash of about 15:14 happened on the old kernel (5mckf2v8 was running before and after it); cause unknown.

15:36: 7hahwpwn lit port 1 (another monitor, 2560x1440 at 60; the 3440x1440 is on port 0, slow line); both monitors are seen. macOS had not opened the screen: WindowServer (pid 174) outlived the log-out.

### 15:40, WindowServer started anew (7hahwpwn): the monitor stayed black, macOS had not opened the screen
CoreDisplay asks AppleGPUWrangler how many screens a chip has. That one walks up from each new IOFramebuffer to its graphics chip; ours hung only under the platform. Now "blade-outside" has the chip as second parent, like "blade-panel". agy found the same (`build/audit-count-20261224/agy.md`). Staged: surface-mount-8c4jfn_y.
Next, once a picture is there: publish the screen always, early, as "no monitor" (agy: a spare mode, never 0 modes), so that no WindowServer restart is needed.

### 15:50 (8c4jfn_y): still not opened
AppleGPUWrangler's own list (`ioreg -rc AppleGPUWrangler`, "debug-gpus", "fbs") did not have the screen. It follows the first parent only up to the top; the built-in screen gets a stand-in chip, which is allowed only before WindowServer's first start. Now the screen hangs below the graphics chip alone, and `thunderbolt.sh screen` checks that list before it sends anybody on to `desktop`. Staged: surface-mount-ze7c323j.

### 16:03 (ze7c323j): macOS opened the outside screen and drew on it; the laptop's own screen stood still
Not a kernel crash: the kernel ran on until the owner powered off. After WindowServer's restart IOGraphics made the outside screen the console, so getConsoleInfo gave the built-in display pipe 2560x1440 and an address it cannot map (scanout=0): all its pictures were refused. Now the accelerator keeps the built-in screen's numbers from the start (`builtIn`). Open: the pointer was logged only once after the restart. Staged, not tried: surface-mount-o6_q0cgn.

### 16:20 (o6_q0cgn): one outside monitor works as a screen for macOS
The owner: "one monitor is working now". Running kernel checked by UUID; AppleGPUWrangler lists both screens. 2560x1440 at 60 on port 1, begun by hand (`thunderbolt.sh screen`, `desktop`). Still to hear: the laptop's own screen, the pointer across both, unplugging. Next: the second monitor (3440x1440, port 0, line 2.7 Gbit/s x 4: 60 Hz unless its line gets faster), which needs a third display pipe; then no more steps by hand.

### 16:23: replugging works, the ultrawide runs at 100 Hz
The owner unplugged and replugged the dock: the outside screen came back by itself, this time as the other monitor, 3440x1440 at 100 Hz (read from macOS; so its line is fast enough now, why it was 2.7 Gbit/s before is unknown). One at a time still.
Displays shows no refresh rate or rotation. Refresh: Apple's IOGraphicsLib.c gives 0 Hz when a screen has only modes of about 57.5 to 62.5 Hz ("IOFB0Hz"), so that is normal for the 60 Hz monitor; a choice needs a second mode (setDisplayMode must light the line anew). Rotation: -[MPDisplay canChangeOrientation] wants bit 0x400 (kIOFBSetTransform) of a framebuffer property (name still to be read); then IOFramebuffer changes "IOFBTransform", and outside_show.inc must turn the picture itself. Not to be set before that works.

### Two outside monitors: written, staged as surface-mount-9zjemwze, not yet tried on the hardware
light.inc and outside.inc work per monitor: the first on pipe C, the second on pipe D (own power well PW_5, bits 8 and 9 of 0x45404; blocks 1024-1535 and 1536-2047 of the picture buffer; pictures at 0x74000000 and 0x7a000000; windows at 0x08000000 and 0x0b000000). The Thunderbolt clock, the buffer's second half and the plug settings are made ready by the first and put back by the last. macOS: screens 1 and 2 of the driver (0x980 lists up to 8), "BladeOutsideNumber", IOFBDependentIndex 1 and 2. tests/two_monitors.cpp runs the real code against a pretend chip. Before-copies: build/before-two-screens.

### 16:38 (9zjemwze): both outside monitors work at once
The owner: "both works". 2560x1440 at 60 (screen 1, pipe C, line 5.4 x 4) and 3440x1440 at 60 (screen 2, pipe D, line 2.7 x 4: the dock gives the second one less, so not 100 Hz this time); no picture ran dry when they were lit, no crash report.

### Automatic start: written, not yet tried
BladeThunder offers both screens dark once the built-in screen's driver is there; outsideWatch lights what is plugged in, looking only at the plug detection while the dock is away. Not in Diagnose Mode (-v), not with blade-outside=0, and not after a start that went wrong (metal_try.inc draws in software then).

### Rotation of the outside monitors: written (the owner wants it before the refresh rate), not yet tried
System Settings asks for bit 0x400 of the screen's IOFBProbeOptions, then calls IOServiceRequestProbe with it; IOGraphics keeps the turn in IOFBTransform (0x30, 0x60, 0x50 for 90, 180, 270) and reports a changed monitor. BladeOutside.cpp then offers one size for that direction (modes 1 to 4, turned ones without a detailed timing, or IOGraphicsLib strikes them off), and outside_show.inc turns each picture (metal/kext/blade_turn.h). Measured in a test program: 5.6 to 6 ms for 2560x1440, 7.6 to 8.6 ms for 3440x1440. No IOFBScalerInfo on purpose. tests/test_turn.py checks every pixel.
The automatic start alone is surface-mount-_gavx34k (staged copy kept, full tests as before); rotation is in the build after it.
Rotation and automatic start together: surface-mount-nzf9z6o8, staged 16:49, 338 tests with only the known failures, not yet tried.
The owner's order after it: lower processor use with three screens (GPT was asked for a way without copying pictures: build/audit-cpu-20261224), then higher refresh rates.
Measured 24 Dec 16:56 (9zjemwze, three screens, tools/move_test.m): 109.9/60.4/60.0 moves a second, WindowServer 64/48/48 % of a core; the owner sees 30 to 45, so pictures are probably lost after WindowServer. agy asked: build/audit-smooth-20261224.

### Smoothness with three screens (24 Dec, 17:00)
Counted (tools/smooth_look.sh, 9zjemwze): on the laptop's screen 130 pictures in about 5 s (26 a second) while the program moved its window 116 times a second; from one shown to the next handed in 22.7 ms on average, the GPU wait 1.3 ms, our copy 1.6 ms. WindowServer used 62 % of a core there = about 24 ms a picture, on the outside monitors 43 % at 60 = about 7 ms. So the laptop's screen is held up inside WindowServer, not by our copy. Suspected, not proved: 1600x1067 is drawn at 3200x2134 and shrunk to 2400x1600 by CoreDisplay; outside there is no shrinking.
Outside copies: 3.4 ms (2560x1440) and 5.0 ms (3440x1440) on average.
GPT (build/audit-cpu-20261224/answer.md) and agy (build/audit-smooth-20261224/agy.md) both advise to show macOS's pictures directly, without a copy (later, needs proof of when a picture may be reused). agy's claim that copying is the cause on the built-in screen is wrong (it assumed 9 ms and more).
Fixed after GPT's review: the outside screens wrote a log line for every picture after the first 10 s; one fence for a picture instead of one for each row; a null buffer no longer leaves the drawing mark set.
Next: build/smooth-sample.txt (WindowServer while a window moves), then e.g. shrink with the chip's pipe scaler instead of CoreDisplay.
Staged with rotation, automatic start and these fixes: surface-mount-v0pjc792; not yet tried.

### 24 Dec 17:17, v0pjc792: automatic start works for both outside monitors; rotation does NOT
The owner turned a monitor: WindowServer aborted at 17:15:29 (SkyLight abort_for_bad_display_update, from CoreDisplay CGXRestoreDisplayConfiguration, a timer). The new WindowServer has both outside screens turned by 180 and never opened the built-in one (no IOFramebufferUserClient; framebuffer itself online, wrangler list the same as when all three worked). With turned pictures everything lags; the ultrawide runs at 100 Hz now.
**Cause of the missing laptop screen (17:29, the owner: it happens when the laptop starts with the dock plugged in):** WindowServer opens the outside screens first; the first one opened becomes IOGraphics' console, and the panel's enableController (XnuDisplay.cpp, getConsoleInfo) then got 3440x1440 and the outside address ("XnuDisplay: the screen is 3440x1440"). Same mistake as the accelerator's on o6_q0cgn. Now the panel keeps what it read in start(), before the outside screens are offered (PANEL in metal_bundle.py, test in test_thunder_light.py).
The WindowServer crash came right after both monitors were unplugged while the panel was already lost: no usable screen left. Turned pictures were shown on both monitors (turn 0x60, 5 to 9.5 ms), so rotation is not shown to be at fault; it stays on. Open: is text of a kernel crash visible when the console is an outside screen?
**Touch dead while the monitors are on (owner, 17:35):** touch goes by the display's UUID, fixed as FFFFFFFF-... in BladeTouch's personality (tools/touch_kext.py). With the outside screens on, and the panel wrongly set up, CGDisplayCreateUUIDFromDisplayID gives the built-in screen another UUID (neither FFFF nor the one in display-uuid). To check on the kernel with the panel fix, docked and undocked: build/tools-bin/builtin-uuid. If it still changes, touch must follow it while running.
Staged with the panel fix: surface-mount-yl_pc7dk (flat 42c8e6be), not yet tried.

### Blade Monitor (24 Dec, 17:40)
apps/blade-monitor, built by tools/blade_monitor.sh, installed in ~/Applications: menu bar app with processor, memory, Intel graphics, NVIDIA on/off, heat, fan and the five busiest programs. Uses 1.3 % of one core. Intel graphics needs the new sysctl debug.blade_gpu_use (idle_sysctl.c, blade_gpu.inc), in the kernel after yl_pc7dk. NVIDIA's use in per cent is not shown: asking the chip could wake it.
About's "64 MB": IOFBMemorySize now says 1536 MB, as the accelerator's VRAM,totalMB (MEMORY_LABEL in metal_bundle.py). A label only; Metal's limit does not change.
Staged 24 Dec: surface-mount-8y03qb_f (flat 8d5db6fc) = yl_pc7dk + debug.blade_gpu_use + 1536 MB label. Not yet run.
GPT on processor use: build/audit-ws-20261224/gpt.md. Likely 30 % less, best 50 %, 60 % not to be promised. Order: measure the log/fence fixes, find why the panel gets 26 to 53 pictures a second, skip unchanged pictures, GPU copy to outside screens, reuse in metal2vulkan.

### Outside pictures without a copy (24 Dec, evening; written, NOT run)
thunder/kext/outside.inc (outsideDirect, Settled, Home, Drop), metal/kext/outside_show.inc, tools/metal_bundle.py. The chip shows WindowServer's own IOSurface: plain BGRA, not turned, exact size; anything else is copied as before.
- Addresses 0x80000000 to 0x90000000, 4 places a monitor. The memory stays wired until the chip has left it (SURFLIVE). Line length is written with each address.
- The processor's cache is flushed first (measured in a test program: 0.3 to 0.4 ms a picture; the copies took 3.4 to 5 ms).
- A transaction is told as shown only after the chip has turned; passed over ones wait for the newer one.
- Drawn into while shown, 8 times: copied from then on (logged). By hand: thunderbolt.sh copy | direct. Boot argument blade-direct=0.
- Safety copy: build/before-direct. Next: the built-in screen in the same way (rootprobe/flip.inc), then turned pictures by the chip.
Staged 24 Dec: surface-mount-p8uv7u3v (flat 6740a510) = 8y03qb_f + outside pictures without a copy. Not yet run. 8y03qb_f is kept in build/trial-26C91-surface-mount-8y03qb_f.

### Run of surface-mount-p8uv7u3v (24 Dec, 17:50)
Outside pictures without a copy work: 0.26 and 0.37 ms each, none drawn into while shown. kernel_task 15 % (one look). WindowServer unchanged: 71 % / 44 % / 45 % (panel, outside, outside); panel about 38 pictures a second. Its 12 % waits: render encoder made, waitUntilCompleted.
**Rotation did not work, cause:** CoreDisplay's RunGPUDisplayPipe turns the pictures itself and hands them over in the monitor's own shape; our driver turned them again (180: looks unchanged) and said swapped sizes, which IOGraphicsLib swaps again (90, 270: refused). Now nothing in the driver turns, sizes are the monitor's own; turned pictures go without a copy too. NOT run.
Touch: built-in screen's UUID is not the FFFF... that BladeTouch names. Next: how CoreDisplay makes it (generate_display_uuid_from_cfdata), then follow it.
Rotation fix built and staged: surface-mount-hp78zurb (flat c8a4c641; copy build/trial-26C91-surface-mount-hp78zurb), tests as before. Not run.
**Touch, cause found:** CoreDisplay gives a screen without EDID the UUID FFFF...; if another screen has it already, the MD5 of it, and so on. The two outside slots exist from the start, so the built-in screen gets one of three (now 8D79..., the first MD5: computed and seen). BladeTouch now offers the touch screen three times, one for each (BladeTouchTwin, tools/touch_kext.py display_ids). NOT run.
Staged 24 Dec: surface-mount-39upsxxf (flat 7650c296) = hp78zurb + touch under three IDs. Tests as before. Not yet run.
**39upsxxf runs (18:12): rotation 180 works on both monitors, touch works with the monitors on (owner).** Glitches when windows move, only on turned screens. Cause: CoreDisplay's DisplaySurfacePool lets go of a turned picture in AccessComplete of the next one, while it is still shown ("drawn into while shown" 8 times). Fix: turned screens get copies; the count of 8 no longer keeps a straight screen on copies. 90/270 not reported yet.
Staged 24 Dec: surface-mount-mcispvn4 (flat 6e499dd4) = 39upsxxf + copies for turned screens. Not yet run.
**mcispvn4: turned screens still glitch (owner, 24 Dec evening). Parked at the owner's wish; CPU use is next.** So the pool reuse is not the whole cause.
**Laptop screen without a copy (written 24 Dec, NOT run):** rootprobe/flip.inc take/settled, places 0x90000000-0x98000000, sysctl debug.blade_panel_direct (0 at every start), hand-over in tools/metal_bundle.py. tools/panel_direct.sh test|on|off. Pretend chip: tests/panel_direct.cpp. Saves the copy only (about 2 ms a picture in kernel_task), not WindowServer's own time.
Profile script tools/ws_profile.sh (spindump, 1000 looks a second), not run yet. Our translator's own C layer is only on the Razer (build/m2v): asked for it.
Profile 24 Dec 18:36 (spindump, tools/spin_where.py; build/ws-where-1/2.txt): window moving on the panel at 2400x1600: WindowServer 50-55 % of a core, on the ultrawide at 100 Hz (runs at 100 now) 39 %. No single hot spot; our graphics driver with all it calls: see next line. Small extra: CoreDisplay asks IOFBGetGraphicsContentProtectionStatus for each picture (1-2 %).
Staged: surface-mount-10vtvccl (flat 840c4391) = mcispvn4 + debug.blade_panel_direct (off at start). 343 tests, known failures only. Not run.
~/Downloads/blade-handoff is no longer there (seen 24 Dec 18:37, not removed by us); docs/HANDOFF.md in the project remains.
**Translator source found (24 Dec 19:00):** bridge and 9 patches from Dippy1234/xnulinux-intel (branch macos27-intel; private/src-bridge), base steelbrain/metal2vulkan 4c6a29c4 (15 Nov; all 19 blob marks fit, 21 neighbours possible), tree in build/m2v, tools/m2v_build.sh. Only depth bounds (2 functions) is missing in it, and the Razer's later changes (bound 190000 for fragments, 16 MB stacks). The Razer is not needed.
RenderLoweringPolicy::AtCall by /var/tmp/xnu-cpu-metal-at-call (installed library has it): 26.09 -> 23.76 ms a picture in tools/ca_cost.m, 5 of 5 pairs, quiet machine (9 %). On the desktop: tools/at_call.sh try. NOT run.
**10vtvccl runs (24 Dec 18:54).** tools/panel_direct.sh test: copies: WindowServer 56 %, kernel_task 0.99 s, about 227 pictures in 5 s; direct: 58 %, 0.70 s, 218 pictures; no "drawn into while shown", never dry. Whether it looked clean: not heard.
AtCall on the desktop (tools/at_call.sh try, WindowServer from 18:57:22, lowering thread gone from the profile): 53-55 % on the panel, 37 % on the ultrawide (that one back at 60 Hz): no clear change in percent. Pictures not counted in that run, so cost per picture is unknown: repeat panel_direct.sh test in that state.
WindowServer makes only about 45 pictures a second of 120 on the panel, one after the other: about 12.5 ms of its time each. Cheaper pictures give more pictures, not fewer percent, until 120 is reached.
AtCall again, pictures counted (19:00): 55 %, about 45 pictures a second as before: NO gain on the desktop; dropped (goes with the next restart). Direct: kernel_task 0.86 -> 0.45 s in the test, clean in the log.
**WindowServer's main thread is idle 61 % of the time while the window moves (2456 of 3996 looks in CGXRunOneServicesPass waiting for a message; panel, 45 of 120 pictures).** So the panel's low rate comes from WHEN it starts a picture (its timer, our refresh signals and completions), not from the processor. Correction: it does not start the next picture at once. tools/ws_timeline.sh records the pattern; NOT run yet.
**Rhythm of WindowServer (tools/ws_timeline.sh + tools/timeline.py, 24 Dec 19:02):** 95 pictures in 2 s; start to start 16-17 ms (39 times) or 24-26 ms (42 times), never 8. Drawing 5 ms (middle), longest 10. Between them its timer runs once more at 8-9 ms and leaves without drawing (CoreDisplay::Display::IsReady seen there). Likely cause, not proven: our driver reports a picture as through only after waitDrawn (about 3.3 ms for the chip), just past the refresh.
New switch debug.blade_early_done (0 at each start; only with copies, not with blade_panel_direct): a picture is reported before the wait; the one before it is copied by then. tools/early_done.sh test|on|off. NOT run.
Owner has direct pictures on (panel_direct.sh on) since 19:03.
**Staged, NOT installed: surface-mount-h6i1ff3b** (flat c6f981dd) = 10vtvccl + debug.blade_early_done. Tests: 3 known failures, 85 known errors, none new.
**h6i1ff3b runs (24 Dec 19:10). tools/early_done.sh test:** old way 58 %, new way 58 % of a core; pictures in the log's stretch 218 -> 237, gaps over 20 ms 25 -> 5. From hand-in to hand-in both about 15.8-15.9 ms (12.4 told-to-next + 3.4 waited, against 15.9): so about 63 pictures a second while the window moves, NOT 45 (that divided by 5 s although the stretch was partly still; the 47 of ws_timeline was with the profiler running). The wait for the chip is therefore not what holds the rate at every second refresh.
**Our own libxnu_m2v builds and runs (24 Dec 19:20):** build/m2v/out-base, same 264 functions, in tools/ca_cost.m by DYLD_LIBRARY_PATH as fast as the installed one (25.8/26.0 against 24.9/26.1 ms). For measuring only: the two depth-bounds functions refuse, the Razer's two later changes are missing. Not installed. Next: out-tuned (fat LTO, one unit, tigerlake).
GPT and agy asked for ways to make each picture cheaper: build/audit-m2v/prompt.md, gpt.md, agy.md.
**WindowServer's own translator counters (24 Dec 19:10-19:20, build/atcall/counts/ws-1.txt; made by creating /var/tmp/xnu-cpu-metal-counts, answer in /var/tmp/xnu-cpu-metal-counts.out):**
17409 commits; per commit 6.8 encoders, 11.8 Vulkan command buffers, 7.4 render passes. The lowering thread is nearly useless: 97.3 % of encoder ends (96788 of 99469) and 56 % of call batches are lowered on WindowServer's own thread, because the next encoder's opening waits (CommandBuffer::settle_ended). 718224 stage tables read whole "interface" (41 per commit). About one attachment read through a copy per commit (16374).
**GPT and agy (build/audit-m2v/gpt.md, agy.md) agree:** 1. opening the next encoder must not finish the last one (agy 1.0-1.6 ms of the main thread, GPT "potentially more than 1 ms", both guesses; high effort); 2. fewer allocations per encoder; 3. refresh_reading only for changed slots; 4. PGO + fat LTO (agy 0.25-0.5 ms, GPT 0.03-0.2). Keep panic=unwind. GPT: with the chip's 3.4 ms, 120 Hz needs real overlap.
Plan: out-tuned measured, then PGO with ca_cost, then the encoder opening.
out-tuned (fat LTO, one unit, tigerlake) against out-base: 26.49 against 26.55 ms, 3 of 5 rounds better: not worth it. PGO: tools/m2v_learn.sh (llvm-tools 2026-11-03 from static.rust-lang.org, 30 MB, sha256 checked, private/rust-llvm-tools, owner agreed).
**Plan for the encoder opening (copy: build/m2v-async, nothing changed yet):** render_command_encoder must not call settle_ended. Split open_render: the descriptor's checks, the layout and CallChecks on the caller; EncoderCore::open, face swap, carried draw, residency and RenderLowering::assemble as the slot's first turn on the lowering thread. CommandBuffer.ending becomes a queue, "another encoder is open" a flag of the caller's side. Falls back to today's way for color groups, rate maps, detached buffers and ends_at_call.
**Crash 24 Dec 19:35:30 (h6i1ff3b, up 1497 s, direct and early start: early_done unknown):** no panic, no jetsam in the log; last line "surface 0x6 not drawn after 501 ms" (only time in that start), then nothing. A build of the translator (recording, thin LTO, 6 jobs) was in its last step; free memory was at 14 MB twice in the 150 s before (2450 MB two seconds before), wired 5.5-6.8 GB, graphics memory 2.1-3.4 GB, no swap. Cause NOT proven: chip hung or memory. Builds now: 3 jobs and a memory guard. PGO postponed.
**The start after the crash (24 Dec 19:38) runs WITHOUT Metal, by design:** metal_try.inc found the mark of a start that did not end properly. One restart from the menu brings the graphics back.
**Encoder opening off the main thread: written in build/m2v-async** (render_encoder_later, open_later; compiles, no warnings), full build running with 3 jobs and the memory guard. NOT tested: needs a start with Metal. tools/ca_cost.m can now save pictures for comparing (ca-cost 100 FILE).
out-async built (19:50). After the restart: bash tools/m2v_same.sh out-base out-async, then bash tools/m2v_compare.sh 5 200 out-base out-async.
Restart 19:51: Metal is back. ca-cost's pictures are repeatable (out-base twice: 10 of 10 equal to the byte). **out-async no. 1 hung:** EncoderCore::open called settled(), which took the end in flight of the very encoder being opened (sample: build/atcall/stuck.txt). Fixed with a thread-local (opening_now). No. 2 builds, then m2v_same.sh and m2v_compare.sh.
out-async no. 2 (20:00): pictures 10 of 10 equal to out-base; per picture all threads 9.49 against 9.88 ms, main thread works 6.30 against 6.71, is busy for 6.72 against 7.98 (middle), 8.45 against 9.81 (95 of 100). Added since: fragment bound 190000 and 16 MB stacks (the Razer's two changes), depth bounds (static flag per pipeline, bounds dynamic; tools/depth_bounds.m: installed passes, out-base fails). Building as out-async2 with tools/m2v_tests.sh after it; installer tools/install_m2v.sh (undo kept as libxnu_m2v.before-async), needs build/new-m2v/{libxnu_m2v.dylib,sha256}, not filled yet.
out-async2 (20:14, the complete one): tools/m2v_tests.sh ALL PASSED. Against out-base: main thread busy 6.54 against 7.81 ms (middle), 7.30 against 8.50 (95 of 100), all threads 9.05 against 9.48. Copied to build/new-m2v for tools/install_m2v.sh. The translator's own unit tests were not run (they need a separate build). Next: owner installs, restarts; then tools/ws_timeline.sh for the desktop's own numbers.
**24 Dec 20:38 start = first with the new translator (out-async2, installed by the owner).** Works; BladeMetal there, no new crash kind. Early test 20:45: WindowServer 94 % (first part) and 68 % (early on) against 58 % before; best "from one shown to next handed in" 8.7 ms against 12.5. ONE stall at 20:44:58, up ~390 s: 12 pictures (26 lines) not drawn after 500 ms, outside screens' longest wait 7503 ms, while the chip's longest list was 37 ms: nothing was handed to the chip. Same moment: new Terminal window (login 20:44:57), 101 memories/1082 MB made. Guess, not shown: one large pipeline compiled on the lowering thread (cold cache of the new version). None in the 4000 pictures after. Check: next start, open a new Terminal window, look for "not drawn".
Fan 6094 rpm after the start = start-up load (32), down to 4077 within a minute, 48 C.
Spotlight: agy asked (build/audit-spotlight/prompt.md) for the permanent way to load spotlight/missing.m.
**Spotlight, permanent (24 Dec 20:55): kernel surface-mount-iqds7nlj staged** (flat 1e258b5d346a7105; = h6i1ff3b + rootprobe/darwin27/spotlight_env.inc): corespotlightd and managedcorespotlightd get DYLD_INSERT_LIBRARIES with /Library/Application Support/BladeGPU/SpotlightMissing.dylib when that file is root's and not writable by others; off with blade-spotlight=0. File by tools/install_spotlight.sh (--check, --undo). amfi_get_out_of_my_way=1 is set, so platform programs take the file (shown with mdls). The caller stores the answer unretained (movq %rax, 0x170), so "none" fits; its later use was not read. agy's answer: build/audit-spotlight/agy.md. The owner's trial script run 20:51:12 left no helper running: nothing shown. Tests: 344 expected run, same 3 failures, 85 errors.
**iqds7nlj runs since 20:56 (kern.uuid 2C0755A4) but adds nothing: mistake in blade_spot_wanted:** ip_strings begins with "executable_path=", the folder check missed it (strrchr-only checks do not care). Fixed, the test uses the label now. `kern.uuid` = the uuid of build/surface-mount-N/kernel.mount-probe: the sure way to tell which kernel runs (BladeMetal's uuid may be equal).
Owner (24 Dec 21:02): sleep only darkens the screen, the fan is heard. Known: full sleep is refused (checkSystemSleepAllowed). Plan: tools/sleep_look.sh (what keeps it warm in the dark, controller mode 2), then a quiet "software sleep" in the kernel for the dark/closed state. Not using debug.blade_screen_rest there: it was tried before the outside monitors existed.
Kernel with the corrected Spotlight check staged: surface-mount-p4zg4g33, flat ec784df8701d050e, tests as before.
24 Dec 21:10: the owner asked for an upload and a Reddit post; kernel p4zg4g33 (Spotlight) not installed yet, sleep_look.sh not run yet ("we will work on it later").
24 Dec 21:07:51: p4zg4g33 runs (kern.uuid E04E2740); corespotlightd has SpotlightMissing.dylib loaded, no Spotlight crash report since the start (looked at until 21:16).
**Heat and fan after a start (owner asked, 21:11):** 77 degrees at 20 s, so fan mode 4 (from 70; back only after 12 readings under 62). Load 13 at 3 min, 2 at 8 min. Processor time by 3 min 24 s: audiomxd 51 s, WindowServer 47, configd 41, Siri AI 38, then Spotlight's indexing (mds_stores up to 105 %, six or more mdworker_shared).
- FOUND: audiomxd runs in a loop from 21:08:08.5 to 21:08:15.2: 655,446 + 131,089 lines in com.apple.bluetooth:BTAudioRoutingRequest and 262,000 in com.apple.coremedia (about 131,000 rounds, 2^17). The same at the starts of 20:38 (887,186 lines) and 20:56 (886,644). bluetoothd was already up at 21:08:04. The code that loops is not found yet (the log's address is only CoreUtils' writer).
- configd: 41 s of processor time, all early, hardly any log lines: cause unknown, needs a profile (sudo) of the first minute.
- hybridsearchd still crashes after each start.
**CAUSE of the audiomxd loop, 24 Dec 21:25 (read from the code):** BTAudioRoutingRequest `_ensureXPCStarted` asks SCDynamicStoreCopyConsoleUser (a question to configd); with user 0 (nobody logged in yet) it calls `_handleServerDied` at once; MediaExperience's `handleServerDeath` makes a new request without a pause. Correction: the loop ran 15.1 s (21:08:08.5 to 21:08:23.65), not 7 s (my log reading had been cut off by a time limit), and would run as long as the login window waits. It very likely explains configd's 41 s too; proof is the next start.
- Fix: audio/wait.m -> /Library/Application Support/BladeGPU/AudioWait.dylib (tools/install_audio_wait.sh, --undo, --check): one try a second. Loaded by the kernel into /usr/libexec/audiomxd only (spotlight_env.inc; off: blade-audio-wait=0). Seen in the real audiomxd, stopped before main: the method is ours. tests/test_audio_wait.py.
- Fan (fan_policy.h): strongest mode at a mean of 78, 72 for 30 s, or 90 once (was: one reading of 70); down after 30 s under 68 (was 60 s under 62). Not yet run.
Heat fixes staged: surface-mount-a376f6w1, flat 9d2c919dc331d65e. Not yet run.
24 Dec 21:28:22 a376f6w1 runs (uuid A25841FE). **HEAT FIX WORKS:** at 2 min 34 s configd had used 0.70 s (was 41), audiomxd 0.16 s (was 51): one cause for both, proven. Owner's word on sound, Bluetooth, fan still to come.
**21:32:54 WindowServer abort (StartComposite) = out of graphics memory:** newTexture 3200x2134 format 115 (55 MB) "OutOfMemory(Device)" at 21:32:53.807; WebKit.GPU (pid 879, two reports of one crash) died in Mesa at the end of a pass at the same moment; right after it memorystatus killed about 50 suspended programs. I was running four log searches of a whole day at once then: very likely the push. Never run several large log/cache searches at once on the live desktop.
YouTube 4K gone (owner, 21:30): Safari answers "not supported" for every VP9 size (build/video4k), H.264 yes; our decoder is still offered in WebKit.GPU. Cause open.
Looked at and ruled out as the cause of the 21:32 failure: IOLib's pageable area of 4 GB (our memory is not taken there) and the kernel's soft limit (unused on Intel). blade-gpu had up to 4616 MB live on an earlier start. Likely a real shortage of free pages; the driver's 10 s lines in blade-boot.log (root) are to confirm it: tools/look_crash.sh.
**CORRECTIONS, 24 Dec 21:50.** (1) The 21:32 crash: the refusal came from OUR limit (blade-gpu-mem-mb, 6144 MB; gpu_may_take): the kernel would have waited for pages. live 4300 MB, then 3298 MB more asked for within the 10 s around it, just after an H.264 video started; who asked is open. My searches were at most a part of it. (2) YouTube 4K: NOT the model name. WebCore shouldEnableSWVP9Decoder = VP9 only when VTIsHardwareDecodeSupported('vp09') or the computer has NO battery. VP9 worked 22 Dec 13:58; the battery driver works since 14:38 that day.
**YouTube 4K, fix built (24 Dec 21:50), not installed:** BladeVideo_Register now calls WebKit's registerSupplementalVP9Decoder after offering VP9; then VTIsHardwareDecodeSupported('vp09') is 1 and WebCore's vp9HardwareDecoderAvailable 1 (test program with WebKit: old file 0, new file 1). tools/install_4k.sh (--undo); file 84da4008. Safari itself, and 4K decoding on the chip (tested up to 1920x1080 only), untested. Model name left as it is: it has no part in this.
Next: which program asked for 3 GB of graphics memory at 21:32:5x (log the holders when gpu_may_take says no), and why WindowServer's extra 1 GB was used up too.
**24 Dec 21:41:55/59 second crash at the start of a video (owner: "it crashed when the video starts to play"), 4K file installed 21:41:** H.264 1920x1080 (NOT VP9) started 21:41:53; WebKit.GPU died 21:41:55.8 in Mesa under libxnu_m2v's thread "metal2vulkan-lowering" (begin of a pass); its successor got OutOfMemory at 21:41:57; WindowServer abort 21:41:59 (3200x2134 RGBA16F refused). At 21:32 the same thread and the same end. H.264 1080p played at 19:30 with the translator before 20:38 (no crash report between 17:15 and 21:32). Strong suspicion, not proof: our new translator (installed 20:38, opening passes without waiting) lets Safari pile up graphics memory. Next: owner undoes it (install_m2v.sh --undo) and plays the same video; then a guarded test program that stops at +800 MB.
**24 Dec 21:46 third crash, with the OLD translator in Safari only (no restart since, the rest of the desktop still had the new one).** Found: our source build of metal2vulkan has BLOCK_BYTES 64 MB (memory.rs:204); the old installed file was patched to 4 MB by tools/metal_bundle.py small_blocks (22 Dec, "about 300 MB for each small program"). Our build lost that patch: about 265 MB for every program (Safari, ControlCenter, NotificationCenter, iconservicesagent), 4 GB in use before a video starts, limit 6 GB. Next: owner restarts with the old translator and plays a video; our build gets 4 MB blocks plus a check on it.
**26 Dec 08:45** Corrected translator built (4 MB pooled blocks, memory.rs SHARED_BLOCK_BYTES; sha 535f2e38ddc2edaa), all m2v_tests passed, in build/new-m2v (installer rehearsed). ca-cost 1500: faulty 597 MB, corrected and installed about 330 MB (a first reading of 1982 MB for the faulty one did not repeat). GPT and agy (build/audit-video/gpt.md, agy.md): the cap is right and explains the 4 GB, not the extra 2 GB. GPT's probe (1080p format 500, 30/60 a second, 64 waiting): under 100 MB, given back; no pile-up seen off-screen. Old translator on the whole desktop since the restart 08:20, graphics hold about 1.7 GB. NOT yet confirmed: a video in Safari. Next: owner plays 1080p, 1440p, 4K; then the corrected translator; kernel: a share kept for WindowServer and a cap per program, drm_core.h:91 loses an object when gpu_alloc fails.
**26 Dec 09:20 YouTube 4K:** install_4k.sh alone was not enough: Safari's page asks once, through the GPU program's connection, before our decoder is there (page test: VP9 no; h264 yes). WebKit's switch SWVPDecodersAlwaysEnabled goes round it; no saved setting reaches it. video/plugin/Safari4K.m (build/safari-4k) turns it on in Safari before the first page; in a test window every VP9 answer up to 4K30/60 became yes, other programs are left alone. It must be there before the first page (later: only half the answers change). Owner tries it once with open --env; if good: kernel gives it to Safari as SpotlightMissing/AudioWait (spotlight_env.inc). The corrected translator (535f2e38) is installed since 09:05, no crash so far; videos not confirmed.
**26 Dec 09:21 YouTube 4K WORKS in Safari with Safari4K.dylib (owner; log: "the chip decodes VP9 3840x2160"), no crash.** Kernel surface-mount-zax4dpn0 (uuid A1E0BF9E, flat 97174d21) built and staged, NOT installed yet: (1) blade_safari_wanted: Safari4K.dylib into Safari alone (off: blade-safari-4k=0; file by tools/install_safari_4k.sh); (2) gpu_app_may_take: one program at most half of the 6144 MB, all programs together 5120 MB, so the desktop always has 2 GB; blade-gpu-refused names the program and lists the holders. Tests 348 run, the 3 known failures, 85 known errors; new tests/test_screen_memory.py and tests/gpu/memory_share.cpp (the real drm_core.h) pass. Old sources in build/before-safari.
**26 Dec 10:05 kernel surface-mount-zax4dpn0 runs (since 10:00:29).** Owner: hot at rest. Measured 3 to 6 min after the start: processor 92 % idle, 48 to 50 C, fan 5800 falling to 4350 in mode 3; WindowServer 14 % (Terminal 11 %). Causes: (a) fan rule: more air until the mean was below 50, which rest never is: now from 64 until 57 (fan_policy.h, tested, NOT built); (b) suspected: the NVIDIA chip is powered but never started since the restart, so nothing switches it off. Owner tries start_nvidia.sh and waits for OFF; compare heat and fan.
**26 Dec 10:13 Owner: 4K works when Safari is opened the normal way (kernel zax4dpn0, Safari4K.dylib installed); NVIDIA chip says OFF after start_nvidia.sh.** Heat at rest: before 48 to 50 C, fan about 4300 (mode 3, load 5); after, chip off: 42 to 44 C, fan 3260 and falling to 3000 (mode 1, load 0.7). Not a clean comparison: the start-up work had ended too. nvidia/rest.sh + tools/install_nvidia_rest.sh (LaunchAgent, no sudo): starts the chip once 60 s after the login so that it can switch itself off; a mark stops it after a crash. Rehearsed; the real start by it NOT yet seen (needs a restart).
**26 Dec 10:20 The helper works on a real restart (start 10:16:22): 'step 2: done (0) after 4126 ms', suspended 14 s later, nvidia_power.sh says OFF; 45 C, fan 3420 and falling 5 min after the start. sleep_look.sh not run yet.**
**26 Dec 10:27 sleep_look.sh, screen dark, on the charger, NVIDIA chip off:** the fan reads 0 rpm in BOTH halves (and after it with the screen on), 37 to 38 C; laptop 9.2 W, with the quiet mode 8.9 W; chip 3.6 W, package C2 79 % and nothing deeper. Owner heard it quieter in the second half; the numbers do not show a difference. So the quiet mode is not needed; the noise asleep was most likely the NVIDIA chip left on. Next: debug.blade_screen_rest 2 while dark (about 2.8 W less, measured 23 Dec), check with outside monitors, then deeper package rest.
**26 Dec 10:36 Kernel surface-mount-fn0hfnbj built (uuid 95845ADB, flat c2208dba42c22e28), NOT installed yet.** New: blade-screen-rest=3 (rootprobe/screen_rest.inc, supply.inc): while the screen is dark both planes are off and the deeper memory levels allowed; all marks and the buffer's division go back before it is lit, a lit screen is unchanged; fan rule 64/57. Tests: 351 run, 3 known failures, 85 known errors; new tests/dark_screen.cpp on a pretend chip. NOT tested on the hardware, nor with dock monitors. After the restart: sudo bash tools/dark_test.sh. Off: sudo sysctl debug.blade_screen_rest=0.
**26 Dec 10:46 Kernel fn0hfnbj runs (owner installed it), but debug.blade_screen_rest is 0:** blade_screen_rest_ask() refuses before the first picture, my mistake, the pretend chip already had one. Corrected in the source (not built); by hand it can be switched on with sudo sysctl debug.blade_screen_rest=3, dark_test.sh now does that.
**26 Dec 10:48 dark_test.sh on fn0hfnbj with blade_screen_rest=3 by hand: dark 7.9 W (chip 3.0 W, C3 68 %) against 9.2 W and C2 only at 10:27; deepest level 5, ran dry 0; lit again: levels back.** Owner: it went dark; fan still turning: 3000 rpm, mode 1, 40 C, NVIDIA off. That is the controller's own lowest speed.
**26 Dec 10:49:47 The fan stopped by itself (0 rpm, 40 C), about 5 minutes after the heat of the start had gone.** Corrected kernel being built (blade-screen-rest at the start).
**26 Dec 10:53 Kernel surface-mount-80zh8b21 built, NOT installed yet:** as fn0hfnbj, with the dark-screen saving switched on at the start. After the restart: sysctl debug.blade_screen_rest must say 3.
**26 Dec 11:33 Kernel 80zh8b21 runs (uuid 90B7E6A9), debug.blade_screen_rest is 3 by itself at the start (owner).** STILL OPEN: dark_test.sh with the dock's two monitors; the owner does it later.
**26 Dec 11:36 Heat after the login looked at (login 11:31:38):** hybridsearchd is NOT the cause: one crash per start, under 3 s. About 30 of macOS's own programs start together; one reading of 91 C at 11:32:06 sent the fan to full speed, 65 C a minute later. WindowServer is the biggest user over time (197 s in 31 min, 28 of them at the login screen; about 16 % of a core with Terminal in use). Fan rule in the source: 90 once is only mode 3, twice in a row or 97 once mode 4. Tests right; NOT in a kernel yet.
## 2026-12-26 11:50 Antigravity (ARM only, Electron) works unchanged on a corrected translator; NOT INSTALLED yet
- Before (kernel 80zh8b21, opened normally): 14 helper crashes, one crash of the app, closed after 40 s. Two faults, both in our translator, for every app built on Chromium:
  1. dlsym from libhao allocated its error note with calloc on a new thread; the app's own allocator (guest code) held its lock: "recursively lock an os_unfair_lock". Now no malloc in a lookup.
  2. A thread that blocks SIGBUS and calls ARM code spins for ever (macOS runs a blocked fault again). Mesa's u_thread.c blocks all signals round pthread_create. libhao_identity keeps SIGSEGV and SIGBUS open for Intel callers.
- After (out8, 54 s): no crash, all 7 programs stay, draws with the graphics chip; quiet after about 48 s. Not looked at: the window itself, signing in, real work. Rhino 9 60 s without a crash.
- 87 of hao's test programs: 85 the same as before, 2 differ harmlessly (own folder name, a memory count that varies). New: tests/test_translator_locks.py (fails on the old one in both places). Antigravity updated itself to 2.43.1.
- hao_build out8 = build/new-translator. Kernel with it and the fan rule being built.
**26 Dec 11:53 Kernel surface-mount-16t957g7 built, NOT installed yet:** translator out8 (629cd3be49ea), fan rule 90 twice/97 once.
## 2026-12-26 14:05 ARM apps start faster (owner's goal: 90 % less loading time); kernel surface-mount-jc0wgk7a BUILT, NOT INSTALLED
- Kernel 16t957g7 runs since 12:22 with translator out8: Antigravity works (owner), window after 31.6 s, 94 s of processor time.
- Translator out10 (libhao b5a2466b63b9, identity d05a802218c1): window after 4.4 s, 10.4 s of processor (second and later starts); 5.6 to 6 s right after preparing, files from the SSD. My stopwatch, private build, `--no-sandbox`. Not measured: the installed state with Chromium's sandbox.
- What was done: starting points for programs without LC_FUNCTION_STARTS; file format 11 (sorted list with a page table, code on a page of its own, ad-hoc signature) and code run from the file, not copied; Chromium's memory zone native (hao/zone.inc); SIGSEGV/SIGBUS stay open for the program's own masks; direct FJCVTZS, LDAPUR/STLUR, SHA-256, UMAXP; signature check with SHA instructions on 4 threads (hao/pagesum.inc: 200 MB in 47 instead of 589 ms); names no longer looked up where only the library is asked for; table hash and jump cache (16384 slots, mixed index); generated code translated in groups.
- Checks: 91 ARM programs old against new: same but dlrpath_c and threads_m (harmless), and masked_c, zone_c, which only the new one gets right; the same 91 with prepared files: same. tests/test_translator_speed.py: out10 5 of 5, out8 3 of 5. Rhino 9: all 218 files prepared, NOT started with the new one (the owner was using it).
- After the restart all prepared files are made again (translate_ahead.sh).
- Open: 2 Antigravity files that cannot be prepared (libffmpeg); all Go programs share one file name; map/unmap for each group of generated code; JavaScript speed itself.
## 2026-12-26 20:40 Speed round for ARM apps and macOS itself; translator out16, final kernel being built, NOT INSTALLED
- Translator out16 (libhao md5 91ecac6a...) against out11 of this afternoon, private builds, `--no-sandbox`, Rhino and the screen saver running beside it:
  - Antigravity's window 4.8 s (out11 5.4 to 5.9 s; installed out8 31.6 s earlier today). One Electron helper process: 705 ms of processor time (out11 810), own memory 36 MB (out11 234 MB); 6 to 7 of them per app.
  - Frozen view of a program file instead of a copy (macho.c hao_slice_open): mmap + mach_vm_copy + madvise. Stays as it was under write, uncached write, shared map, sync, replacing, cutting to 0, thrown out of memory and rewritten (tests/frozen_view.c, build/slow/src/trunc.c).
  - Rebases written in place while the chain is walked. madvise WILLNEED halves the page faults' cost for the signature check.
  - Code written while running (JavaScript): direct branches joined; one byte at the block's start takes all joins back. JavaScript test sum about 6 % less, sorting 15 %.
  - FAULT MENDED: a memory error inside generated code was reported at the wrong instruction: every WebAssembly out-of-bounds access ended the app. 300 of 300 are caught now (build/slow/wasm.js). New test tests/arm_rewrite.c (old one fails).
  - Tried and dropped: joining later as well (60 us per join), list of global blocks (no gain).
- Checks: 98 ARM programs old against new (only arm_rewrite, dlrpath_c, threads_m differ, as expected), 9 of 9 translator tests, .NET (Rhino's yak help) 25 of 25, JavaScript with workers 25 of 25 and equal to Apple's Intel engine, arm_rewrite 12 of 12 with others running. fork_c only takes 6 to 14 s, it does not hang.
- Kernel: `validation_disables=0x279a0` (Apple's own switch) turns off the DEVELOPMENT checks: 16,588 asserts, lock checks, trap and I/O trace, FPU count at page faults, proc reference trace, compressor sums. All 16,721 places the kernel patches were read in the finished file: right. Diagnose Mode takes the option out (efi/quiet.h with_checks, tests/quiet.c). GAIN NOT MEASURED YET: needs the running kernel; before: system call 390 ns, page fault 2.2 to 2.5 us, open+close 14.3 us, true 2.8 ms (build/slow/kern).
- Rhino's constant core: search in the translator's table, 950 to 1600 steps, 3 now (simulated; to be confirmed after the install).
- FOUND: when the screen goes dark WindowServer is not told (our framebuffers are outside macOS's power tree; CGDisplayIsAsleep says no). The moving screen saver then plays on in the dark: VTDecoder 110 % + WindowServer 19 %, 6.5 h on 26 Dec. Way round: screen saver off (System Settings, Lock Screen). Repair: tell WindowServer (IOFramebuffer power messages), needs the owner for waking tests.
- GPT: its filter refused the first question (signature check), then its usage limit (free again 23:52). agy: 70 KB, build/audit-20261226b/agy.out.md; used: joined code, in-place rebases, wrong place in generated code. Refuted by test: file cut short. Open from it: Bug 2 (mach_vm_map with EXEC passed on, raw system calls), Bug 3 (labels_refresh race), Bug 4 (odd segment size), aot_lazy_install reserves 500 MB needlessly.
**26 Dec 20:47 Kernel surface-mount-iidn30dd BUILT and staged (uuid 0E642E8B-A12A-3E40-846D-C8E311AB5EF1, flat c90b26e70c3b, translator out16 f792587fbfc2), NOT INSTALLED.** All tests: the 3 known failures, 85 known errors; installer, start menu and logo tests 20 of 20. The BLADE stick was not plugged in at that time.
**26 Dec 23:42 Kernel surface-mount-iidn30dd RUNS (uuid 0E642E8B, start 23:23, validation_disables=0x279a0).** Prepared files all made again by 23:24. Kernel costs before/after (before: with Rhino and the screen saver running beside it, so not a clean comparison): open+close 14.3/8.2 us, start `true` 2.8/1.9 ms, system call 390/385 ns.
- Rhino 9 at rest: 100 % of a core before, 4 to 14 % now (first minutes only). Opening STILL SLOW (owner): about 55 s until calm, 81 s of processor time, although all its Mach-O files were prepared.
- Likely cause, not profiled yet: 374 .NET files (.dll), which translate_ahead does not handle: 282 (330 MB) hold only IL, compiled by .NET at every start and then translated by us; 92 (63 MB) hold ready ARM code, translated at every start. Next: profile with Rhino closed, then keep these translations between starts.
- Then: tell WindowServer about the dark screen (moving screen saver), as the owner asked.
## 26 Dec 23:57 Rhino 9's opening (owner's goal: 10 s, then 3 s); translator out17 being tried, NOT in a kernel, NOT installed
- Installed version, opened directly: 32 to 36 s until calm, 49 to 56 s of processor time (the first opening after the restart: about 55 s). Mostly one core: the main thread.
- CORRECTION: translating at every start is NOT the main cost (about 10 %). Main thread, samples of build/rhino/w*.txt: libcoreclr (loading types) 34 %, libclrjit (.NET compiling IL) 26 %, our probe stub about 15 %.
- Found: 70.7 million thread-local lookups (tlv_get_addr, libcoreclr) in one opening, each left the translated code. out17: a hand-written block in the table (jit.c tlv_stub, hao_jit_tlv). tests/arm_tls.c: 27.9 -> 7.5 ns, right in 8 threads with signals. Rhino, ONE run each and a hot chip (78 C): 36.5 -> 34.6 s, 56.1 -> 52.4 s of processor. Must be repeated; other checks of out17 not run.
- Next: (1) Microsoft's crossgen2 to compile Rhino's 282 IL-only files once, copies in our own folder, Rhino itself unchanged; needs the owner's yes for the download. (2) hot places in libcoreclr. (3) Rhino opened in advance at login.
- Tools: build/rhino/t.sh, sample3.sh, where.sh, who.py, hot.py, perf.sh.
## 27 Dec 00:30 Rhino 9 opens in half the time; CAUSE FOUND: .NET threw away all its ready code; translator out20, kernel being built, NOT INSTALLED
- hao answered "no such name" for hw.optional.arm.FEAT_LSE, RDM, DotProd, LRCPC, AES, SHA... though it runs them. Every ready-made .NET file is built for the M1 and checks that list; one no and the whole file is refused: 37,207 methods were compiled at each start of Rhino (yak help: 2,037, now 47). hostcpu.c now lists what tests/arm_isa.c checks against FIPS values and plain C (fast, exact, baseline mode).
- tools/dotnet_ahead.c with Microsoft's crossgen2 10.0.14 (nuget.org, MIT, SHA-512 checked, build/crossgen; owner agreed): 339 of Rhino's own .NET files compiled once (80 s, 680 MB) to /Library/Apple/usr/lib/hao/dotnet; hao gives a program that copy when it opens the original for reading and the times agree. Rhino itself is unchanged. As root the compiler runs as nobody. Started by translate_ahead.sh; install_main.sh puts it in /Library/Application Support/Blade/dotnet.
- DOTNET_TieredPGO=0 and DOTNET_TC_QuickJitForLoops=0 set when libcoreclr is loaded, unless set already. Tried without gain: GCgen0size, gcConcurrent, TC_CallCountingDelayMs.
- Thread-variable lookups (70.7 million per opening) no longer leave translated code (tests/arm_tls.c).
- Measured (private builds, opened directly, SSD cache warm): start window 17.0 -> about 9 s, calm 38 -> 22 s, processor time 58 -> 34 s.
- What is left is .NET and Rhino's own work, spread out; translating is 5 to 8 % of the main thread. 3 s from cold is out of reach. tools/install_rhino_ready.sh (LaunchAgent local.blade.rhino-ready, installed in the owner's account 00:29, undo --undo) opens Rhino hidden after the login; NOT TRIED at a real login yet.
- build/rhino: names.py N (guest functions by own time; the first version counted callers too), w.sh LIB SECONDS (windows), t.sh, jl.sh (what .NET compiles).
- Owner still waits for: WindowServer told about the dark screen (moving screen saver).
**27 Dec 00:36 Kernel surface-mount-eoka7cit BUILT and staged (uuid A21B4C95-193A-34D0-8ACC-FB87DB7D0D57, translator out20 f4a3e695a914), NOT INSTALLED.** 3 known failures, 85 known errors; staged files and patch places right. Rhino opened hidden (installed version): start window 0.1 s after the click, 0 % at rest, 924 MB.
## 27 Dec Rhino 9 FREEZES when drawing (owner: rectangle), seen twice under kernel eoka7cit / out20. OPEN, PARKED by the owner ("skip rhino")
- Main thread: mouse down -> CALayer display -> guest code -> pthread_cond_wait for ever. All 4 "Rhino metal display thread"s: pthread_mutex_lock for ever. metal2vulkan's threads idle. Owner of the lock NOT known.
- NOT known whether out20 causes it: opening was tested, drawing never, neither before nor after. First step later: same test with out16 and out20, then without the .NET copies, the DOTNET switches, the CPU answers.
- Tools: build/rhino/stacks.py SAMPLE MAP REGEX, peek (reads waiting threads' arguments; r10 of psynch_mutexwait = owner's thread), driver.m + drv.sh (clicks and typing inside a test Rhino; last version not yet seen working).
- Other translators looked at: maclator, rebar, x86Sim (dynarmic + metal2vulkan). None better for us; hao main still 63b057b.

## 27 Dec, night: why every start took 70 s
- FOUND: WindowServer waits up to 60 s in GPUWranglerWaitForPublish for every graphics chip; the NVIDIA chip (switched off, own driver) never reports. 7 of 7 starts. Fix: rootprobe/gpu_wait.inc (AppleGPUWrangler's IORecursiveLockSleepDeadline goes there; only an NVIDIA chip without accelerator gets the "signed off" mark). blade-gpu-wait=1 or Diagnose Mode: as Apple.
- FOUND: 4 to 5 s more in WSWaitForIOKitReady: the kernel keeps the device tree busy until kernelmanagerd checks in (22 ms before WindowServer goes on). Fix: probe.inc lets go once, before launchd. blade-iokit-wait=1 or Diagnose Mode: as Apple.
- FOUND: launchd spends about 2 s on reading library headers one after another (dyld applyInterposingToDyldCache, then the translator dsc.c build_ranges). SSD: 436 MB/s with one reader, 3000 MB/s with 16 (64 KB pieces). Fix: rootprobe/darwin27/ahead.inc: the first start of a kernel learns which pieces are read (list in Preboot/blade-ahead, root only), later starts read them ahead with 8 threads. blade-ahead=0 off, =2 learn again; off in Diagnose Mode.
- Kernel surface-mount-8ughielj has both waiting fixes (3 known test failures, staged, NOT installed, NOT run).
- FOUND: 12.1 s pass between power-on and the kernel (cycle counter: machdep.tsc.rebase_abs_time). How much is the firmware's and how much our loader's is not known yet.
- Page checks: Apple's SHA-256 code does 320 MB/s here, the processor's SHA instructions 1010 MB/s (12.2 and 3.9 us for 4 KB). rootprobe/sha uses them in the kernel (compared with Apple's code at the first use, blade-sha=0: off; tests/test_sha.py).
- Lighter kernel: zzc_rate=1000000000 (Apple's development check of every fifth free piece of memory, off) and a profiler, tools/kernel_time.py (boot-arg blade-prof=1), to see what else costs time before changing more.
- NOT yet run on the laptop: all of the above.
- Translator out21: names of the ARM library cache with one read, ranges only when needed: 98 test programs same; saves 4 of 73 ms, so NOT shipped alone (a new translator makes 13 GB of prepared programs invalid).
- Review by GPT and agy of the night's new code: read-ahead held files in use for up to 15 s (fixed: only during each read), self-check race of the SHA code (fixed), -mno-avx fixed as a flag. agy's "vnode_hold sleeps" does not apply: it is one atomic add in our source.
- The loader now leaves two cycle counts, "blade-loader" (its begin, its end) in /efi/platform: `ioreg -p IODeviceTree -r -n platform -w0`. Divided by 3302400000: seconds since power-on.
- READY, NOT installed, NOT run: kernel surface-mount-n4_2mp8x (staged in build/trial-26C91, copy build/trial-26C91-surface-mount-n4_2mp8x). Both waiting fixes, read-ahead, SHA page checks, zzc_rate, profiler, loader stamps. Build all True, stage 0, the 3 known failures only; 28 extra tests good; jump sites 16721, bad 0. Same translator as before, so the prepared programs stay valid.
- After login of the 00:37 start: Dock starts 1.8 s after the password; about 5 small helpers crashed in the first five minutes (searchpartyd, dock.extra, BiomeAgent, searchpartyuseragent, SafariPlatformSupport), not a cause of slowness. The many ReportCrash starts were our own test programs.
- After the owner's restart look at: build/slow/boot1.sh, "blade-first WindowServer", "blade-ahead", "blade-sha", "does not wait", blade-loader in ioreg; then sudo tools/kernel_time.py.

## 27 Dec, morning: surface-mount-n4_2mp8x DID NOT START
- Seen in the photo: CODE SIGNING killed powerd for a "tainted" page, then a panic. Cause: rootprobe/sha ran with interrupts on; the exit of an interrupt (hndl_allintrs in idt64.s) sets CR0.TS, the next vector instruction reloads the thread's saved registers over the sum: wrong SHA-256. agy had warned of it; it was wrongly set aside. It also ran in Diagnose Mode, so that did not start either.
- Fix: interrupts off during the sum; off by default (blade-sha=1), never in Diagnose Mode. The old one is in build/faulty.
- Corrected: surface-mount-zshfpzom, staged, all build checks good, NOT run yet.
- CONFIRMED on the laptop, 27 Dec 10:15: surface-mount-zshfpzom starts. Seconds after the kernel's first line: WindowServer past the chip wait 7.4, picture 9.2, login screen 9.6 (was about 70). Before the kernel: 11.46 s until our loader begins (firmware, and the picker's 0.5 s), 0.43 s loader. So power-on to login screen about 21.5 s. This was the learning start; the read-ahead has not helped yet.
- WITHDRAWN 27 Dec 10:40: surface-mount-zshfpzom started once (10:15), then not again (starts at 10:18, 10:23, 10:25), Diagnose Mode included. Photo: at 55 s launchd's main thread rests (sigsuspend), no WindowServer yet, only xpcproxy lines. Cause NOT known. "CONFIRMED" above was one start only. blade-boot.before.log (root) may hold the failed start. In build/faulty.
- Test version surface-mount-8qw9ipn8: zshfpzom plus blade-stuck notes (what every thread waits for, at about 25 and 45 s without WindowServer) in blade-boot.log. Expected to get stuck.

## 27 Dec 11:30 CAUSE FOUND: why every second start stands still (not the start-up work: the translator, since out9j/out10)
- Notes of the stuck start (8qw9ipn8, 11:03): drivers busy 0. amfid[120] waits in mmap <- hao_aot_load: AMFI asks amfid about amfid's own prepared file. logd and 9 others wait the same way, about 45 more for logd.
- Only when the prepared files fit the translator in the kernel, so never at the first start after a change of translator. eoka7cit has the same translator (pack 3f530bda9f39): its second start would stand still too. Going back and forth with the stick (other translator) made the files unfit each time and hid it.
- Fix: rootprobe/darwin27/ready_map.inc, in mac_file_check_mmap before AMFI: programs with a uid under 500 get EACCES for files in hao/aot, the translator then copies the blocks. Active in Diagnose Mode too. tests/test_ready_map.py. NOT run on the laptop yet.
- Still in the kernel: the blade-stuck notes.
- First build failed (missing declaration). **11:26 Kernel surface-mount-t4hper5k BUILT and staged (uuid 3F3EC5C8, flat e42b601293d47711), NOT installed, NOT run.** All checks good, the 3 known FAILs. Undo gives eoka7cit (main-backup-20261227-110219), which starts well only once after the stick.
- Proof needed: 3 starts in a row, at least 5 minutes on the desktop after the first (the prepared files must fit again, else the test says nothing).
**27 Dec 11:37 t4hper5k: three good starts in a row (11:28, 11:32, and the next), the 2nd and 3rd with fitting prepared files.** Power-on to login screen 21, then 19 s; desktop 34, 31 s. Firmware 11.6 s, loader 0.43, kernel to launchd about 6, launchd to WindowServer about 3. Preparing everything after a new translator: 2 min 20 s (Apple's 83 s, apps 57 s).
Next (owner): our part of the start down from 7-9 to 4-5 s; preparation 10-30 s: made at build time and copied by the installer, one folder per translator, big files split.

## 27 Dec 12:00 ARM preparation and start-up, measured (kernel t4hper5k)
- Apple's 970 programs: 83 s during start-up, 24 s as the same background job on a calm desktop, 16 s without LowPriorityIO, 15 s as a normal job; files the same byte for byte (967 of 967). Apps 57 s, 29 s as a normal command on a calm desktop. So the loss is competing with the start and the disk limit, not the translating.
- tools/translate_ahead.sh: swap() keeps one set of files per translator (hao/aot.<16 digits>, at most one beside the current one, only with 40 GB free). Stick and back: nothing made again. tests/test_ready_apps.py 3 of 3. NOT installed; goes in with install_main.sh. Open: make the set for a new translator at build time and let the installer put it there.
- Third start: kernel 3.4 s until launchd, boot tasks 48.7 to 50.8 (dirhelper 0.68, init_featureflags 0.30, fsck 0.17), WindowServer at 7.1 s, Dock at 19.4 s: 12.3 s from login screen to desktop is the biggest part.
- CORRECTION: kern.boottime is about 2.6 s too early. Exact (launchd's clock against the kernel's own ns, kernel time 0 = rebase_abs_time 12.13 s): power-on to WindowServer 16.6 s, desktop about 28.8 s with typing the password (about 2 s after the password is accepted). Kernel 0.65 s until launchd. Left to win: about 1 s (dirhelper 0.7, featureflags 0.3, init-exclavekit 0.3; these are SLOWER with fitting files: 0.44/0.23/0.24 without; look why).
- 12:15 swap() script INSTALLED (owner). Prepared files are NOT slower for small programs (uuidgen, sw_vers, plutil, dirhelper -h: same within 0.4 ms); dirhelper's 0.7 s is after its own start (17 ms), cause not known. Start-up work ends here: 16.6 s to the login screen, 12.1 of them firmware and loader.

## 27 Dec 12:05 Where the kernel spends its time (30 s of use by the owner, t4hper5k; build/kernel-time.txt)
- In programs 73889, kernel 45696 (38 % of the busy time), at rest 90412. Of the kernel's part: 25.7 % ml_set_interrupts_enabled (16.1 straight from call_continuation: the probe itself is an interrupt, so work with interrupts off is counted here, perhaps waking from rest too; NOT understood), blade_gpu_worker 6.9 (5 us circles for 250 us, then 25 us naps), VoodooSerial's timer 5.3 (keyboard and touchpad, looks every 1 ms while they talk, 8 then 15 ms after), bladeRowsCopy in BladeMetal 4.8 (copySurface copies the picture), memory compressor 2.1. Nothing else over 3.1.
- tools/kernel_time.py waits now until the kernel has finished (first run ended with EBUSY). 
- Rhino's opener at login REMOVED (owner asked).
- 27 Dec 12:10 surface-mount-ml0wpaog BUILT and staged = t4hper5k + debug.blade_speed (max in 100 MHz * 1000 + thrift; 43128 now), tools/speed_test.py. NOT installed, NOT run. Opening apps, everything together: Maps 18.4 s of processor time (46 to 66 degrees), System Settings 10.5, TextEdit 7.2, Calculator 4.6 (WindowServer 1.4 of it). At rest 94 % idle, 46 degrees.
**27 Dec 12:24 ml0wpaog runs (uuid BA5475FC, one start). Speed test (one run each, about 1 to 2 s of work, so energy of the one-task part is noisy):** the everyday setting is 38128, NOT 43 (blade-hwp-max=43 is only added without --logo). All cores against 3.8: 4.3 = 8 % quicker, 33 % more energy, 54 W against 37; 3.3 = 18 % longer, 17 % less energy, 26 W; 2.8 = 39 % longer, 25 % less, 20 W; thrift 200 is no better than a lower limit. Suggested to the owner: 33128 every day (sudo sysctl debug.blade_speed=33128), 43128 for heavy work.
- 27 Dec 12:35 surface-mount-ryjvb06w BUILT and staged = ml0wpaog + automatic speed (darwin27/speed_auto.h, blade-speed-auto=1, debug.blade_speed_auto): 33128 every day, 43128 after 4 s of two busy foreground processors on the charger, back after 8 s calm or at 85 degrees. NOT installed, NOT run.
- 27 Dec: tools/clean_old.sh lists/deletes old builds and backups (tests/test_clean_old.py); listed about 84 GB, waiting for the owner's yes. The ipsw and raw/*.aea in build/27.3.1 are only the packed originals of payload/.
**27 Dec 12:46 ryjvb06w runs (uuid FB6713CC). The automatic switches after exactly 4.0 s, but at 4.3 GHz four busy processors reach 85 degrees within 0.3 s and the heat rule takes it back: up and down every 4 s.** Changed: fast = 38128, heat averaged over about 4 s, hot over 86, cool again under 76. Being built.
- Clean-up by the owner's yes: 369 old folders in build/ and the packed 27.3.1 download gone, 121 GB freed.
- 27 Dec 12:52 surface-mount-bvuate6s BUILT and staged with the corrected rules (3.8 GHz, averaged heat). NOT installed, NOT run. The build works after the clean-up.
**27 Dec 13:38 bvuate6s runs (uuid 7ECAB701, one good start). Automatic speed with 4 busy processors: 33128 -> 38128 after 3.9 s, steady for 28 s at 64 to 75 degrees, back about 8 s after the work.** Fault: with all 8 busy it did not go up (24 s) or late (18 s): current_pri falls to 5-13. Changed to current_perfctl_class (base priority); units compile, NOT built.
- Open: fan 0 rpm from 13:38 to 13:41, also in mode 3 at up to 90 degrees (test stopped there). Real or only the reading: owner to run tools/fan_test.sh BEFORE any long load or build.
**27 Dec 13:58 App Store crash SOLVED on a private translator (out22), not installed.** Each product page: ProductTopLockup.expandedOfferTitles answers "no titles" as 2 (Intel) where ARM code expects 1; hao's row for it counts for the AppStoreKit of 27.2.1 only. Old translator 2 of 2 crashed, out22 2 of 2 went through 6 pages. Test: build/slow/store.sh.
- General: ALL of hao's Swift lists (mpenum 578 libraries, archdiff, frozenstruct, swiftcall) were for 27.2.1, none counted on 27.3.1. New: tools/swift_tables.py makes them from the caches (2151 of 2192 types equal to the old list, those of the rest looked at were real changes), hao/tables, tests/test_swift_tables.py. NOTE for the next macOS update: run it again.
- 101 guest programs old/new: 99 same, 2 differ harmlessly (folder name, a memory figure). Music, News, Stocks, Weather, Maps open. OPEN: Podcasts dies after 7 s, old and new alike (FilterProducer.receive, copying an existential with a bad type).
- Fan: 0 rpm 13:38 to 13:42 even in mode 4, back at about 3250 by 13:46 without a restart; cause unknown.
- 27 Dec 14:03 surface-mount-15pje2m7 BUILT and staged: bvuate6s + translator out22 (App Store) + speed rule by perfctl class. NOT installed, NOT run.
**27 Dec 14:15 15pje2m7 RUNS (uuid 475DAFF3): App Store no new crash since the install; automatic speed goes up after 3.5 s with all 8 busy.** Fan after a full power-off: up to 4931 in mode 4 (7900 a few days ago), follows the mode again, cause unknown.
**iDroid (tiann/idroid, GPL-3.0; metal2vulkan 2d78d33 + 99 patches) looked at.** The newer base is a rewrite (runtime 91 files, ours 245; 25 of 36 files we changed are gone): not ported. Measured on the desktop:
- Shaders: all from the disk, no Vulkan refusals; 2 to 21 ms an app (METAL2VULKAN_LOG_PIPELINES=1). Their ideas "remember failures" and "keep more records": no gain here.
- Copies for effects (counters through /var/tmp/xnu-cpu-metal-counts, script cnt.py in the scratchpad): System Settings 31 screens copied in 6 s, 25.5 of them AGAIN; Maps 12/9, Mission Control 10/7, Safari 6/4. Processor cost of commit+submit only 16 to 80 ms.
- WindowServer uses 2.1 to 2.8 s of processor in the same 6 to 7 s: NOT explained by shaders, submits or copies. NEXT: profile that; then port "Reuse clean parts of a shadow across intervening render passes" to build/m2v-async and measure (saves chip work, not much processor).
- OPEN: Podcasts crash after 7 s (old and new translator).
**27 Dec 15:20 FOUND: the OLD graphics translator runs again (828c94692aa2, libxnu_m2v.dylib written 27 Dec 11:28:53), so the counters and profiles of today are of the old one.** Cause: rootprobe/darwin27/gpu_files.inc lays out the kernel's pack whenever another version is marked; the stick's kernel and the main drive's have different packs, and the pack held the old translator. Only 2671 of 135496 encoder ends ran on the lowering thread.
- Fixed in the source: metal_bundle.OURS, private/metal/ours, tests/test_pack_translator.py. In the NEXT kernel; NOT built. 15pje2m7 still carries the old one, and lays it out only after a start with another kernel.
- For now the owner runs install_m2v.sh and restarts. Then measure again (cnt.py, tools/open_profile.sh, tools/spin_share.py). Profile with the old one: main thread 1718 samples opening System Settings, 916 in our driver, 333 of them opening a pass.
**27 Dec 15:11 The new translator (cebb0ddfa16b, uuid D109AC6F) runs again** (owner: install_m2v.sh, restart, tools/open_profile.sh). Against the old one, same script: WindowServer System Settings 4.57 -> 2.91 s, Mission Control 3.82 -> 2.51 s (with the profiler's work); main thread samples 1718 -> 1279, 1373 -> 826.
- NEXT CAUSE: a pipeline state whose shader reads the pass's colours (glass, blend modes) made call_checks.rs answer FROM_NOW: the main thread lowers all that waits (set_render_pipeline_state 16 % / 25 % of its time) and then every draw of that pass (11 % / 16 %).
- **Change in the copy build/m2v-loose (from build/m2v-async): Checked::Loose.** Those passes go to the lowering thread too; a call refused there is left out alone and printed, as before (the bridge only prints a refusal). Compiles; full build running (out-loose). NOT tested, NOT installed.
- tools/ca_cost.m -DGLASS=1 = build/atcall/ca-glass: six glass panels, eight blend modes (ca-cost had none of these shaders).

## 27 December 2026, afternoon: any ARM program (work while the owner is away, from 15:15)
Not installed yet: translator `build/hao-jit/out23`, graphics translator `build/m2v/out-loose`, kernel answer for the Installer. The laptop still runs out22 / 535f2e38 / 15pje2m7.
- **App sweep** (`tools/app_sweep.py`): 60 of Apple's apps opened one after another, 8 s each: none crashed. Books is busy for ~14 s after its start, then calm. Podcasts crashed three times at 13:56-13:57 and not once in 7 runs since: cause unknown, open.
- **Known instructions** (`tools/arm_unknown.py`): 17.8 million different instruction words out of 43 ARM programs; unknown to us are only SVE/SME (programs ask first) and their register TPIDR2.
- **Fast translation against the exact interpreter** (`tools/arm_compare.sh`): 1.2 million pieces of real code; 3 differences. All three pieces begin with a load into the zero register from an address behind the test's memory (changed instructions, not real code); not explained further.
- **Marked addresses** (`tests/arm_tagged.c`): an ARM Mac ignores the top byte of a data address; here the program crashed. Now carried out by the interpreter after the fault, 6.7 us each.
- **C++ types in several files** (`tests/arm_types.cpp`): dynamic_cast and catch between a program's own libraries did not find the type, or crashed (`strlen` of a marked pointer). Now joined at load.
  Found with Affinity's ARM half (`tools/arm_half.py` makes private ARM-only copies): crashed after 9 s, now works. BambuStudio and Geekbench 7 ARM halves work as well.
- **Program files written through a memory mapping** (fresh out of a linker): their signature counts as not valid for a while, and the whole program was interpreted: 37.5 s instead of 0.5. Fixed.
- **Installer packages**: one marked arm64-only is accepted by Apple's Installer. One whose script asks `hw.optional.arm64` is refused; `rootprobe/idle_sysctl.c` now answers 1 to the Installer only. Compiled, not yet tried.
- **Graphics out-loose**: pictures the same (20 of 20, with glass and blend modes), all tests passed. Main thread's work a picture: 7.3 -> 2.2 ms, with glass 13.2 -> 3.7 ms.
- hao's own checks (`build/hao-jit/shim` + `tests/check.sh`): 84 of 126 pass here; the rest is being looked at. 68 need a Swift compiler (Xcode's licence is not accepted on this Mac).
- **Geekbench's report** (owner's question, 15:50): the program is fine; its site hides the result. `geekbench7 --help` (7.1.2, free): `--cpu`, `--gpu`, no way to save; says itself that only Pro works offline. Noted blocked uploads were graphics tests; a processor-only upload is not noted: to be tried by the owner. Mail to Primate Labs drafted in build/geekbench-mail.txt (not sent). We do not pose as a Mac.
- **Calls into Apple's libraries** (`build/hard/calls.c`): 226 more small functions on the short way (hao/generated_code.py leaf_name); functions no list describes shared one plan and lost the mark, fixed. `tools/arm_tools.py`: 88 of macOS's own tools, ARM half against Intel half: 87 the same answers (ksh differs rightly: long double is 64 bits on ARM). sort was 10 times as slow as Intel, now about 3.
- Everyday crashes of the last 36 hours that are not our own tests: imagent (4, exception from an NSProxy in IMDPersistence), hybridsearchd (2), BiomeAgent, corespotlightd, managedcorespotlightd, mds_stores (1 each). All in Apple's Intel code without our translator in the picture; not looked into further.

### 27 December 2026, 16:15: kernel aas7o5j0 (never installed, replaced by 6p_by6s_, see below)
- Contains translator out25 (libhao b0f6592b2d86), graphics translator out-loose (015fc9761a5f3756, both read back out of the pack) and the Installer answer `hw.optional.arm64`. Loader fa87556f99a5ddde, FLAT.BIN 305aa222d0fbba56, kernel uuid 5EAFA793-95FF-3519-9CE8-E468D1EA2F97. Patch points: 16,721, bad 0. Never started so far.
- out25 = out24 + toupper/towupper on the short way (36 ns to 13). Translator unit tests all OK; hao's own checks (run on out24) 87 of 126 pass against 84 before, none newly failing, 37 fail (missing Swift compiler and other set-up here, as far as read); 98 of 102 ARM test programs answer as before, 2 now work, 2 vary by themselves; 600,000 random pieces of code, 2 differences of the known harmless kind (a load whose result is thrown away); 88 macOS tools, 87 same answers as Intel, ksh differs rightly.
- `tools/prepare_next.sh` prepares all ARM programs for the next translator without sudo (1,208 programs, 80 s with all processors); `tools/install_main.sh` puts the set in place. Checked: files made this way with the installed translator are the same byte for byte as the system's own (10 of 10), and the job at start-up takes the set over (tried in a copy, 0.15 s). `/usr/libexec/security_authtrampoline` is missing in it (only root may read it): translated when used.
- Kernel build's tests: 388 run, usual 3 failures, and `test_small_blocks`, which compared with the old graphics file: corrected, passes.

### 27 December 2026, 17:15: functions no program of Apple's uses
- **Finding:** hao's lists of functions that need care (structures by value, packed stack arguments, short results, argument lists) hold only what Apple's own ARM programs import. An app from elsewhere may call any public function. Read out of the macOS 26.1 SDK, all of it (25,165 names, `tools/c_shapes/run.sh`, about 3 minutes), and compared by calculation with the translator's simple calling route (`tools/c_tables.py`): 201 functions with structures, 24 with packed stack arguments, 825 with 1- or 2-byte results, 27 with changing arguments and 69 that take an argument list were missing. Examples: `glBlitFramebuffer`, `glTexSubImage3D` (OpenGL games), `SCNMatrix4…` (SceneKit), `CMTime…` (video), `CGPDFDocumentGetMediaBox`, `CGImageCreateWithContentHeadroom`, `vImageConvolve…`.
- **Proof:** `tests/arm_shapes.m`, the same source for Intel and ARM: before, all lines wrong and then a crash; now 29 of 29 the same.
- **Callbacks:** of all 1,800 callback types of the SDK, those that get a `CMTime` or a MIDI message by value crashed: `VTDecompressionSessionCreate` (every program that has macOS decode video), `CMBufferQueueCreate`, `MIDIEventListForEachEvent`. Now typed (`tests/arm_callbacks.m`: real H.264 frames encoded and decoded, right times).
- **Programs with their own `operator new`** (games, browsers): the ARM C++ library used macOS's instead of theirs; `tests/arm_new.cpp` died at its start. Now all 40 forms go to the program, except the plain two, which the library uses only for error texts (freed by the Intel libc++abi) and one inner list; all callers were looked at in 26C91. **Must be looked at again after a macOS update** (the test shows it).
- hao's own check `guest/gap-aggunknown` "fails" until the new version is installed: it compares with "native ARM", which on this laptop is the installed, older translator. The Intel program gives exactly the new answers (checked). `signals` and `native-ctor-framework` need 47-51 s alone and run into their 60 s limit when the laptop is busy.
- Not covered: functions that are only in the 27 SDK, private functions, callbacks in structures filled by macOS itself.

### 27 December 2026, 17:40: every program counted as one of Apple's; 12 seconds lost in Apple's image library; what ARM programs are told
- **Strict rules for everybody (kernel).** With `amfi_get_out_of_my_way=1` AMFI marks every program as an Apple platform binary (Apple says so in a comment of `kern_exec.c`), and those get the strictest level (3). A program from elsewhere, Intel or ARM, was therefore ended (EXC_GUARD, no window, "just gone") for four things a Mac allows it: mapping at a fixed address over free space, freeing memory twice, and two mistakes with port numbers (`tests/other_programs.c`: 4 of 18 deadly). Correction of an older note: this had nothing to do with being linked for macOS 27. Now only a signature with Apple's platform number (27; all other apps have none) gets the level. **Untested until the new kernel runs:** `tests/other_programs.c` must then say "0 not allowed".
- **Apple's image library (MPS) cost 12 s of full load in every program that opened it**, and over 45 s for its largest part: our repair of old games' shaders (`metal/old_copy.h`, 24 Dec) searched the whole file again for every one of its thousands of programs. Now a look at the file's head is enough (made for macOS 11 or later: nothing to do), and the search itself is no longer quadratic. 3,612 files: same result byte for byte. A blur with MPS: 12.03 s before, 0.15 s now, same picture. Chess: no window and a whole core busy before; now it opens and rests.
- **ARM programs from elsewhere are told they run on arm64** (uname, hw.machine, hw.cputype, hw.optional.arm64, host_info). Before they read x86_64 and fetched Intel parts. Programs of Apple's still get the truth (kernelmanagerd panics otherwise). Model, brand and family stay this computer's. Named besides: FP16, FHM, FCMA, JSCVT, FRINTTS, SHA3 (each calculated a second way 200,000 times, `tests/arm_abilities.c`). SHA512 (40 ns) and FlagM (22 ns) work but are slow and stay unsaid.
- **An unknown instruction reaches the program's own SIGILL handler** (it ended the program). `tests/arm_jit.c`: 26 ways to write code while running and to catch and repair faults, all right.
- **`arch -arm64 PROGRAM`**: macOS's own arch refuses it on Intel. `tools/arch/arch.c` goes to `/usr/local/bin/arch` with the installer; remove with `sudo rm /usr/local/bin/arch`.
- **Open:** ARM libraries inserted with DYLD_INSERT_LIBRARIES (overlays, debugging tools) end the program at its start; setting the registers of a thread that waits in the system all the time is refused; a wish for the ARM half of a two-in-one program is only honoured by our arch.
- **Open, Apple's Intel code, not ours:** imagent (Messages) crashes when Messages opens: `+[IMDPersistenceService databaseQueryProvider]` answers nil here, also in a small Intel program, and the forwarding proxy then throws at `fetchEncodedChatRecordsWithQueryRequest:completionHandler:`.

## 27 December 2026, 17:45: kernel 6p_by6s_ (never installed, replaced by 1efjrbj7, see below)
- Translator out28 (libhao 50410c257224), graphics translator out-loose (015fc9761a5f3756), BladeMetal 6dd9d2eaf1a3e155 (the quick look at shader files), Installer answer, strict rules only for Apple's own programs. Loader 267cbf179ff0999f, FLAT.BIN cd92f19a6f883b8f, kernel uuid 53A6F473-9895-3D9B-B512-EDDF81F5C34D. Patch points 16,721, bad 0. Never started so far.
- Tests: the usual three of the build fail, all groups for this kernel pass; translator 16 + 7 + 19 OK; 98 of 102 ARM test programs answer as with the version before (hostcpu_c differs on purpose, three vary by themselves); hao's checks 84 of 126 on out27, the three newly failing ones explained above; 1,208 ARM programs prepared (`build/ready-set/aot.3414985df3e8044e`).
- To install: `sudo bash tools/install_main.sh` with the BLADE stick plugged in. Afterwards `tests/other_programs.c` for Intel and ARM.

## 27 December 2026, 21:45: kernel 1efjrbj7, installed by the owner
- As 6p_by6s_, with translator out29 (libhao 10603217325e). Loader e30679ffb58b8bf9, FLAT.BIN 43c12922eb444f32, kernel uuid DEC043DF-2F6F-3C31-829E-62BA8391C3F7, patch points 16,721, bad 0. Usual three failures of the build; all test groups OK; 1,208 ARM programs prepared (aot.5f6ecf96590b4c41).
- **out29: Cmd-Shift-5 crashed every time.** hao asks whether an ARM closure takes x8 (where its result goes). A move into vector register v8 passed for one of x8 and the search gave up, so SwiftUI's view went to a scratch area. Also followed now: beginnings of functions the compiler shares. 3,173 more functions in 533 programs recognised, none lost; checked against LLVM (`tests/x8_rule.py`). Not run on out29: arm_compare, arm_tools, hao's 126 checks.
- **Hard crash at 18:11:05** (kernel 15pje2m7): every System Settings pane opened one after another during a kernel build; last seen Storage and Time Machine panes, sound engine just stopping. No panic text saved, cause unknown. Do not repeat unattended.
- mds_stores (Apple's Intel code) locks itself now and then (dispatch_sync on its own queue); macOS restarts it.
- **21:52 it runs** (kern.uuid DEC043DF, translator 10603217325e, one start). `tests/other_programs.c`: Intel 0 of 18 not allowed; ARM 1, set_state, the known gap (a thread that waits in the system); the four deadly cases of before are gone in both. `tests/arm_jit.c` with BLADE_FREED=1 all right. The new graphics translator is loaded. The screenshot tool starts through its real way and stays, no report. Chess: window after 1.8 s, 2 % busy. Weather and Freeform live. Not looked at yet: `.pkg` that asks for ARM, desktop smoothness, long use.
- CORRECTION, owner, 27 Dec evening: Cmd-Shift-5 does NOT work. Only checked before: the tool's program starts and does not crash; whether its bar appears was never looked at. PARKED by the owner ("skip this").

## 2026-12-27 22:25 The laptop's screen turns by itself: kernel surface-mount-ckktlh5d BUILT, NOT RUN

- **Sensors:** the controller's HID device 0x15/6 (BladeLight) also offers an accelerometer (report 0xa1, thousandths of g), device orientation (0xb1), gyrometer (0xb4), gravity, compass, tilt. Full description: tests/turn_sensors.h.
- **light/kext/motion.inc:** asks the controller for the laptop's shape once a second (group 0x26, commands 1 and 2, from Linux's surface_aggregator_tabletsw.c). Shape "tablet": accelerometer on, five readings a second; a direction held 0.6 s is asked of IOGraphics as System Settings does (requestProbe, 0x400 | turn << 16). Other shapes: upright once, sensor off. Nothing while the screen is dark, in Diagnose Mode or with blade-turn=0.
- **Panel (tools/metal_bundle.py):** IOFBProbeOptions 0x400, one size per direction without timing, scaler information away while turned. Turned pictures are copied, never shown directly.
- **BladeMetal in WindowServer:** waits for every picture while any screen is turned, as for desktops larger than the panel. Possibly also the cause of the glitches on turned monitors (24 Dec); not tried.
- **Touch:** BladeTouch turns the fingers' places; touch_size.h gives the turned size.
- By hand: tools/turn.sh (show, watch, on, off, 0/90/180/270, try, map). Blade Monitor has a tick for it.
- Checked: sensor description, direction rule, finger places (tests/turn_view.cpp), the usual test groups (71 tests), the build with its 3 known failures.
- Not known: which way round the sensor sits (tools/turn.sh map 0 to 7 changes it live), whether the controller answers the shape question, whether 90 and 270 are accepted on the panel, touch on a turned panel.

### 22:25 ckktlh5d RUNS: the screen turns by itself and touch works on the turned picture (owner)
The controller answers the shape question (one source, 3). The turn by command (90 and back) worked too. The trackpad did nothing for a while after the first turn and came back by itself; its drivers logged no fault, cause unknown (the start's heavy load, or macOS setting up the screen anew). Not tried: turned outside monitors with the new wait.

### 27 December, late: how the turned screen really looked (owner's photo), and kernel surface-mount-_lv6z3y7 BUILT, NOT RUN
ckktlh5d turned the picture, but (photo, IOFBTransform 0x50): a wide desktop fitted into the tall screen with black bars, upside down for the person holding it, and the pointer not turned.
- **Size:** IOGraphicsLib changes a mode's sides over only for kIOFBSwapAxes (1), not for the numbers System Settings uses (0x10). The driver now says 1600x2400 for 90 and 270; the timing stays the panel's. The conclusion of 24 December ("the library swaps by itself") was wrong; the outside monitors (BladeOutside.cpp) got the same correction, not tried.
- **Direction:** 0x30 puts the picture's lower edge at the panel's right, 0x50 at its left. The sensor itself was right (map 0). turn.h and touch_report.h changed.
- **Pointer:** the chip's cursor plane is not turned by macOS; metal/kext/pointer_turn.h turns picture and place.
- Checked: tests/turn_view.cpp (directions, fingers, pointer), 76 tests in the usual groups, 3 known failures in the build.

### 27 December, late: _lv6z3y7 RUNS (owner: "working"); the turned screen was slow, kernels surface-mount-_soqgf2h and then 803ph4v6 BUILT, NOT RUN
Measured on _lv6z3y7 with tools/move_test.m (how often macOS lets a window move, NOT pictures on the screen) and tools/turn_time.m:
- upright 119.9 a second; at 90 degrees 59.9 or 30.0; at 180 29.9. Size 1600x2400 only at single sharpness. A turn takes 1.3 s from request to finished, 1.05 s of it nothing visible happens.
- **30 and 60:** turned sizes gave no detailed timing (or IOGraphicsLib strikes them off), so IOFramebuffer::setVBLTiming left the refresh time at 0 and CoreDisplay (MPGetVBLTiming) then takes 33,333,333 ns. Now the timing is given to IOFramebuffer's own setup and still not to programs, told apart by the order of the questions (metal/kext/turn_refresh.h, TimingAsker); second way: the time is written into the words shared with WindowServer. Outside monitors too (not tried).
- **Sharpness:** CoreDisplay's isDisplayDeviceHIDPI wants at least 2048 x 1536. kDisplayModeValidForHiResFlag offers 800x1200 at double sharpness, but not as first choice: Blade Monitor chooses it once for each direction.
- **Waiting second:** inside macOS, place not found (not displayAcceleratorChange, not SLSSetDisplayRotation, which refuses the built-in screen). Own part shorter: held 400 ms (was 600), rest 1.8 s (was 3).
- New: BladePictures in the registry, the driver's true count (build/tools-bin/turn-time pictures 5). Goal of the owner: 120 real pictures a second in every direction.
- Checked: 77 tests in the usual groups, 3 known failures in the build.
- **More sharp sizes (kernel surface-mount-803ph4v6, EA8E7438, replaces _soqgf2h; NOT RUN):** 1440x960, 1800x1200, 1920x1280 beside 1200x800 and 1600x1067, drawn at 2880x1920, 3600x2400, 3840x2560 and shrunk by bladeFit. Turned: the same and 1600x1067 (numbers 130 to 159, metal/kext/turned_modes.h). Default sizes unchanged.
  Checked: 78 tests in the usual groups; in the build the 3 known failures and tests/test_panel.py, which still demanded the old list (test corrected, 4 of 4 now).
- **OPPO Pad Mini port** (github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release, release notes v0.2.4): macOS 27 runs directly on an ARM tablet, so ARM programs need no translation. They state 116.8 pictures a second in a 15 s full-screen drag, WindowServer 55-63 % of a core (was 77-80). Steps: a needless cache flush for each picture removed (+7.1), imported surfaces kept 500 ms (hits 0 to 98.5 %), encoding without a second thread, a fault in that switch's start-up order. Scanout: the chip copies the picture, waited for, one target (AdrenoMetal/GpuScanoutPresenter.h, MIT). The switch is not in our sources. To check here: how often a surface is imported anew, flushes for each picture. No code taken.
- **GPT and agy asked about 120 real pictures (27 Dec, 23:10; build/slow/gpt2.md, agy2.md).** Checked in the code and true: swapsQueued holds fLock while a picture is copied (about 1.6 ms), so fireVBL and doTransactionEnd wait; a turned OUTSIDE screen makes the laptop's pictures be waited for too (gBladeAnyTurned); bladeFit waits on the processor; TimingAsker could be reset by another program (corrected in the source, not in 803ph4v6). Does not apply now: "told before drawn" (blade_early_done is 0). Not checked: the chip's own scaler for larger desktops.
  Order: tools/pictures_test.sh on 803ph4v6 first (real pictures in 4 directions and 5 sizes), then the copy outside fLock, then the wait for each display by itself, then the scaler.
- **Kernel surface-mount-v4gwihft (1DE2861E) BUILT, NOT RUN; replaces 803ph4v6:** pictures are copied, and the chip's turn to them waited for, without fLock, so the refresh signal and the next picture are not kept back (outside monitors too); TimingAsker is not reset by other programs. Three screen buffers were there already (rootprobe/flip.inc), so that part of GPT's and agy's advice is done. Checked: 83 tests in the usual groups, only the 3 known failures in the build, four checksums right.
  Next, after tools/pictures_test.sh: debug.blade_panel_direct 1 upright if below 120; then the wait for every turned or larger picture; then the display chip's own scaler.

### 27 December, 23:42: v4gwihft RUNS; first true picture counts (tools/pictures_test.sh, a window moves; macOS lets it move 120 times a second everywhere)
| | real pictures a second | waited for the chip in the driver | copy |
|---|---|---|---|
| upright 1200x800 | 75 | 3.8 ms | 1.6 ms |
| 90 and 270 (1200x1800) | 53 | 0.9 | 1.5 |
| 180 | 59 | 1.0 | 1.5 |
| upright 1440, 1600, 1800, 1920 wide | 53, 59, 59, 53 | 1.1 | 1.5 |
The refresh time told to macOS when turned works (30 to 60 before). The count hardly depends on the size: a matter of timing. WindowServer begins a picture only at a refresh and only when the last was told as through (24 Dec, ws_timeline); that comes after drawing, chip and copy, about 10 ms, just after the refresh. Turned or larger, -waitUntilScheduled also keeps WindowServer's own thread until the chip is through.
**Kernel surface-mount-0jf8oy0p (A6A90765) BUILT, NOT RUN:** two switches, both off at start, usable without sudo: `sysctl debug.blade_early_done=500` (told that many microseconds after the hand-in; the December version told at once, likely before the submission had returned, which CoreDisplay loses: not proven) and the file /var/tmp/blade-together (turned and larger pictures overlap; no copy put off, the third last command buffer waited for). BladePictures also counts "never drawn" and "drawn into while shown". Compare: `bash tools/pictures_test.sh switches`. Checked: 84 tests in the usual groups, 3 known failures in the build. The crash of 24 Dec 19:35 happened with an early-start setting unknown: watch.

### 28 December, 00:00: 0jf8oy0p RAN; neither switch is the answer; found: CoreDisplay gave us two pictures instead of three
- `pictures_test.sh switches` (count in steps of about 5): 1200 wide: early 0/500/1000 = 75/69/69; 1600: neither 53, together 59, both 64; at 90 degrees 59/59/59. Nothing drawn into while shown. So "told too late" was not the main cause. Both are off.
- CoreDisplay (27.3.1): Display::IsReady = DisplaySurfacePool::IsReady: fewer pictures than the pool's limit, or one with use count 0. Display::GetNextSurface sets the limit to 3 ^ (bit 0x400000 of the device), which MPRebuildDevice takes from the size's flags: kDisplayModeAcceleratorBackedFlag, set by our driver for every size. So the limit was 2.
- **Kernel surface-mount built 28 Dec 00:0x (name and number below), NOT RUN:** the flag is gone (panel and outside monitors); kept in Diagnose Mode and with blade-pictures=2. The count is told every 4th picture.
- Name surface-mount-11h4apmn, F131E334. Checked: 85 tests in the usual groups, 3 known failures in the build, four checksums right.

### 28 December, 00:15: 11h4apmn RAN: three pictures bring 79 to 88 a second at 1200x800 (75 before), 79 upside down; every larger or turned-larger size showed NOTHING (0 a second)
- Without kDisplayModeAcceleratorBackedFlag CoreDisplay hands a larger desktop over unshrunk, for a display that shrinks by itself; scanoutSurfaceID takes only pictures of the panel's size. A way for later: the chip's own scaler (Linux: skl_scaler.c), which saves CoreDisplay's shrinking pass.
- **surface-mount-xq0xmf4z [True, True, True, True] CBBED704-AA32-3D8D-ADB6-67E6710B9B5C BUILT, NOT RUN:** larger sizes have the flag again; the panel's own sizes and outside monitors do not. 85 tests, 3 known failures.
- The main brake is still not known (two guesses were wrong). Next: sudo bash tools/ws_timeline.sh on this kernel, then python3 -I tools/timeline.py.

### 28 December, 00:40: xq0xmf4z (CBBED704) RUNS; 120 REAL PICTURES A SECOND in the picture chain; the brakes are found (tools/ws_events.sh: macOS's own events)
- `tools/inside_test.m` (something moves inside a still window, like scrolling): 1200x800 120, upside down 120; 1600x1067 89, 90 degrees 77; with `/var/tmp/blade-together` 1600x1067 120, 90 degrees 119. Flicker still to be judged by the owner.
- Brake 1 (larger or turned): our plug-in waits for the chip inside CoreDisplay's RunFullDisplayPipe, 4.6 ms on WindowServer's main thread; one picture took 9.5 ms. Overlapping removes it.
- Brake 2 (a program moves its own window, `move_test.m`: 73 to 77 everywhere): WindowManager, an ARM-only program, passes each move on after 7 ms (13 at worst). 60 % of its work is hao's bridging (sample: certified_patches 12 %, hao_thunk_native_args_mask 9 %, hao_swift_witness_native 8 %).
- Ruled out by measurement: SkyLight's back-off rule (starts at 90 % drawing, we have 30 %), asking twice for the same refresh, two instead of three pictures, the moment at which the test window moves.
- So all earlier counts with move_test measured WindowManager as well, not only the pictures.
- Open: whether dragging a window by its title bar goes through WindowManager too.

### 28 December: the overlap is the default (owner saw no flicker with the switch)
- **surface-mount-6ymuroto [True, True, True, True] 2818C268-EFF4-325E-A822-D07216FAB368 BUILT, NOT RUN:** turned and larger pictures overlap from the start; off while /var/tmp/blade-apart exists. 85 tests, 3 known failures in the build's own run.

### 28 December, 01:07: 6ymuroto (2818C268) RUNS: 118 to 120 real pictures a second in all four directions and upright at 1200, 1440, 1600 and 1800 wide
- Counted with tools/inside_test.m (movement inside a window, like scrolling), 2.2 s each, no switch files. 1920x1280 only 71 (83 before): the chip needs 8.5 ms and the copy 1.9 ms, one after the other, against 8.3 ms a refresh.
- Not measured: dragging a window by hand. A program that moves its own window: still about 75 (WindowManager, translated).

### 28 December, 01:20: dragging a window by hand is NOT at 120 yet (owner's own counts on 6ymuroto)
- 1920x1280: 50 to 60 pictures a second in steady dragging, WindowManager at 92 to 100 % of a core, WindowServer 82 to 95 %. 1600x1067: 49 over 10 s (pauses included). So the size is not what holds dragging back; WindowManager, translated, very likely is.
- Not tried: the same with macOS's window snapping switched off (System Settings, Desktop & Dock, Windows).
- The owner is content with the present state; it stays installed. Next: hao's bridging in WindowManager (certified_patches, hao_thunk_native_args_mask, hao_swift_witness_native), then 1920x1280, then the time a turn takes (1.3 s).

### 28 December: what WindowManager does while a window moves (sample of 1734 busy moments, 6ymuroto)
- 48 % translator (20 the call path itself, 16 argument checks, 12 Swift values; the largest single function, hao_swift_objects_args, 7 %), 27 % Intel libraries, 24 % translated code. Even a translator without any cost would only halve it.
- Next: `sudo bash tools/speed_moves.sh`, the same movement at 3.3 to 4.8 GHz (speed_auto.h speeds up only after 4 s of two busy processors, so a short drag stays at 3.3).
- Measured with tools/speed_moves.sh at 1600x1067 (app-moved window): 3.3 GHz 55 pictures a second, 3.8 61, 4.3 67, 4.8 67. 1200 wide at the automatic speed: 81 to 83.

### Kernel q_cgrvft, 28 December (built and checked, not started yet)
- Speed burst: while at least 32 pictures a second are shown and two processors are busy, up to 4.3 GHz, for 20 s at most until the picture stood still for a second. Not on the battery, not when hot (speed_auto.h, tests/test_speed.py).
- Translator out30: two checks at every call into Intel code: registers 59-97 -> 19-25 ns, "copies Swift values?" 22.5 -> 4.5 ns (alone, build/slow/checks.c). Expected 5 to 7 % less work for WindowManager; not measured there yet.
- Checked: 28 translator tests on this build, Tips, Weather, Clock and Passwords opened on it, 85 kernel tests, 16721 patch places, four sums. 1208 ARM programs prepared ahead, 1 failed (not looked at).
- To do after the start: drag with `build/tools-bin/turn-time pictures 10` (before 49 to 60); fan and heat during a drag.

### q_cgrvft runs since 28 December 09:49
- App-moved window at 1600x1067: 65 to 67 pictures a second at 3.3 GHz on the battery (6ymuroto: 55 at fixed 3.3), 72 to 77 on the charger with the burst. Dragged by hand by the owner: 58 (battery, just started), 60 (charger); before 49 to 60, so no clear gain there.
- Fault: the burst fell back to 3.3 GHz during a movement, because the number of busy processors is one instant's look. Rule changed (speed_auto.h), in the next kernel.
- By hand 60 is enough for the owner, on battery too (no burst there). Kernel ht30g39m (uuid F26684E4-1FC0-314C-A924-A40DC2AD0178): q_cgrvft plus the corrected burst rule; built, all checks passed, not started yet.

### Deep sleep, begun 28 December
- The firmware's saved DSDT has SS3 = 0 and SS4 = 1: S3 is not offered, S4 (hibernation) is, and Modern Standby (PEPD, INT33A1). So: quiet S0 rest first; hibernation is the riskier second way.
- Dark laptop 7.9 W, package C3 68 % (26 Dec). ioreg: every listed PCI device stands at power state 2 of 3; SSD and Wi-Fi links and their ports can do L1 and its substates, whether they are switched on is not known.
- Next: tools/sleep_find.sh (sudo, about 70 s): dark, and dark without Wi-Fi.

### Dark laptop, 28 December (sleep_find.sh on ht30g39m, about 3 minutes after the start)
- 13.1 W with Wi-Fi and without: not what holds it now. C3 at most 54 %. Register 0xe2 = 0x74008008: C10 is allowed by the firmware. WindowServer 10 %, graphics 1.4 W while dark (26 Dec, longer after a start: 7.9 W).
- Kernel 36kvf6m8 (built, checked, not started): debug.blade_dark_pictures=500: two pictures a second while the laptop's screen is dark, not once a monitor was offered by the dock (dark_pace.h); debug.blade_rest_why: the power controller's and the PCI links' answers, only read (rest_why.h, offsets from Linux 6.12).
- Next: sudo bash tools/sleep_why.sh, at least 5 minutes after the start.

### Kernel 36kvf6m8 did not start (28 December, twice, also in Diagnose Mode); cause found, corrected in g7xviqpd
- blade_metal_publish() handed blade_flip_start() a list of 6 pointers; the dark-screen change (blade_flip_calls.dark) made it 7. The seventh was written over the stack guard (`movq %rax,-0x30(%rbp)` in the finished kernel): __stack_chk_fail, a crash at every start when Metal is offered. The tests compared the two structures, not the room for them.
- Now BLADE_FLIP_CALLS = 7 with a static_assert in flip.inc and a test; in g7xviqpd's code the guard is not written any more.
- The crash screen had lost its message: painting it takes longer than another processor waits (a quarter second), whose NMI stopped it. panic() now sets pmap_tlb_flush_timeout first, which ends all such waiting (machine_timeout_suspended). Not seen in action yet.
- 36kvf6m8 is in build/faulty. g7xviqpd (uuid 11B2D3B4-31DF-3B7D-9C38-7829D6E62CCD): built, all checks passed, not started. The dark pace has never run on the hardware.

### g7xviqpd runs; first dark report; trial switch in hh114cba (28 December)
- g7xviqpd started; the screen went dark and came back cleanly (owner). The dark pace works but saves next to nothing: laptop 11.9 W and 11.7 W, 13 to 20 s parts, 4 minutes after the start. Package C3 at most, S0ix counter 0.
- The power controller's answers: longest waits accepted: touch controller 50 us, root port group B (Wi-Fi) 154 us, USB 500 us. The touch controller's 50 us is its "in use" value; Linux' drivers put it into the patient state, SurfaceTHC never does. A suspicion, not proven to be the blocker.
- hh114cba (uuid D3D0832D-F5FE-388E-A269-4ED4C870730A): debug.blade_rest_try (root, dark screen only, ended by the light) relaxes the touch controller and lets the power controller overlook wishes; the report reads the links' deeper rest (L1 substates) and the waits told to SSD and Wi-Fi. tools/sleep_why.sh tries five states. Built, all checks passed, not started.

### hh114cba runs; the waits are not what holds the chip at C3 (28 December)
- tools/sleep_why.sh, 112 s after the start (too early, 64 degrees: the watts are not to be compared with other days): as it is 12.0 W; touch patient 11.4; its wish overlooked 11.2; USB and Wi-Fi port too 11.2; all overlooked 13.5 (cores busier just then). Package C6 and deeper 0 % in all five. The mask was accepted (reads back 0x7fffdf).
- The touch controller was impatient again at the end of the trial (0x43042fcf): the patient state was not kept, or never taken. Without effect on the finding, its wish was overlooked as well.
- Links: SSD L1 with substates on at both ends already (nothing to change). Wi-Fi: the port has L1 on, the card's own end has it off, so that link never rests. NVIDIA port: L1 off, power state D0.
- Next suspects, none proven: the display engine, which goes on running without a picture (pipe, clocks; no DMC firmware, so no DC5/DC6), the Wi-Fi card's link, the NVIDIA port.

### Kernel kbxkovz4: may the screen's chip rest in the dark? (28 December; built, all checks passed, not started)
- uuid 79A2E4E5-6700-3B31-B884-80ED019977B5. debug.blade_rest_try bit 25: the Wi-Fi card's link may rest (L1). debug.blade_screen_deep 1: Intel's display firmware is loaded and DC5/DC6 allowed; 3: supplies 3 to 5 off too. Root, dark screen only; blade_screen_power(true) ends the trial first; after a failed end it refuses until the next start.
- The firmware (tgl_dmc_ver2_12.bin of linux-firmware, sha256 3c013ef0...) lies in build/display-firmware, is handed over by tools/sleep_why.sh and is in neither the kernel nor the pack (checked). Never publish it with the rest.
- Expected: the pipe still runs without a picture, so DC5 may not be entered. The report asks the panel whether it can show a picture by itself (DPCD 0x70); PSR would be the next step.

### kbxkovz4 runs; the firmware loads, the screen's chip does not rest (28 December)
- Run 81 s after the start, 78 degrees, the NVIDIA port at speed 3 in the first part (its chip probably still on): 27.3, 26.4, 15.0, 12.3 W are NOT savings of the trials. sleep_why.sh now waits until 10 minutes after a start.
- Package C6 and deeper 0 % in all four parts. Wi-Fi link at rest (both ends L1): no change of the package state.
- Intel's firmware: loaded, every word reads back right, DC6 allowed (0x45504 = 2), supplies 3 to 5 went off (0x5) and the trial ended without any watched register changed. DC5 and DC6 entered 0 times: the pipe goes on running (0x70008 = 0xc0000024).
- The panel can show a picture by itself (DPCD 0x70 = 3: PSR2 with Y), but asks 330 us of preparation (0x71 = 0x10); our picture has 36 lines without content at 120 Hz, about 183 us. Linux refuses PSR then. So: pipe, port and panel really off in the dark, and trained again for the light.

### Kernel mr8loox8: the built-in screen really off in the dark, a trial (28 December; built, all checks passed, not started)
- uuid CE8BFAB4-37C5-3437-8A45-2DE0652E9EA6. debug.blade_screen_deep 7 (root, dark only): rootprobe/screen_off.inc stops pipe, port, panel and clock and trains the link again with the firmware's own choices; three tries. Tested against a pretend chip and panel only (tests/screen_off.cpp).
- tools/sleep_why.sh: first 3 seconds off, then two measured parts; restarts the laptop if the kernel says the screen did not come back, or if the owner does not press Return within 60 s. Nothing of it runs outside the test.

### BELOW C3 (28 December, mr8loox8, 10 minutes after the start, charger, 42 degrees)
- Dark as it is: laptop 11.8 W, C3 57 %, nothing deeper. Screen really off: 9.7 W, still C3. Screen really off, all waits overlooked, Wi-Fi link at rest: 6.7 W, chip 3.6 W, C6 16 %, C8 14 %, C9 12 %. Both are needed: the waits alone had not helped before.
- The screen came back three times, picture right (owner pressed Return). How many tries it took is unknown: tools/deep_words.py still read 48 words of 56 and failed, so the automatic restart on a black screen would not have worked either; only the Return key watched. Corrected, with a test.
- S0ix still 0: C10 not reached.

### Kernel lqh8s88f: the dark laptop rests deeply by itself (28 December; built, all checks passed, not started)
- Second run of sleep_why.sh on mr8loox8 (898 s after the start, 44 degrees): the screen came back 6 of 6 times at the first try, about 106 ms, DC5 and DC6 entered. As it is 12.1 W; screen off and touch overlooked 10.3 W, C3; touch and Wi-Fi port overlooked and the Wi-Fi link at rest 7.0 W, C6 19 % C8 13 % C9 12 %; USB or all overlooked besides: no better.
- uuid FB77553E-8DA1-3E55-869D-EC402DCD55E1. rootprobe/screen_dark.inc: after debug.blade_dark_off (20) dark seconds the screen is really off and those two wishes are overlooked; light ends it; not in Diagnose Mode (-v), not with an outside monitor; three failures and it stops until the next start; a screen that did not come back is tried again at every key. The firmware file: /System/Volumes/Preboot/blade-display-firmware, put there by the installer, checked by the kernel.
- Test: tools/dark_now.sh (build/dark-now.txt).

### The dark laptop rests deeply by itself (28 December, lqh8s88f runs)
- tools/dark_now.sh, 602 s after the start, charger, 42 degrees: laptop 6.6 W (11.8 and 12.1 W before on the same day), chip 3.7 W, C6 20 % C8 15 % C9 11 %, C10 0 %. The screen came back at the first try, 106 ms; picture right (owner).
- The owner reports it working. The log shows no dark time since the start but the test's own, so lid and a long rest are not confirmed yet; on battery and with a dock: untested.
- Open: C10 and S0ix, graphics 1.1 W and cores 1.3 W while dark (WindowServer and others go on), hibernation.

### Lid closed 12:35 to 13:13 on battery: fan on, 100 to 77 % (28 December, lqh8s88f)
- About 17 W on average (942 mAh). VTDecoderXPCService started 12:54:57, 20 minutes after the dark began (the screen saver's default time): 23 min 19 s of processor time by 13:14; WallpaperAgent active in the same second. The old fault: WindowServer is not told that the screen is dark, so the moving screen saver plays under the lid. The screen itself came back.
- Also: modelmanagerd is refused by our own blade-skip and launchd tries it again every second (2945 times since the start), in the dark too.
- Not known: whether the deep rest was reached in the first 20 minutes (no reading of it from that time).
- To do: tell WindowServer about the dark (keep the moving screen saver when lit); quiet modelmanagerd without the retries; a record of the dark time (watts, rest levels) in the kernel's log.

### Kernel z7ki6r4l: the moving screen saver pauses in the dark (28 December; built, all checks passed, not started)
- uuid 0563BDF3-EFFF-3218-B63C-2FFEE549F3B0. The decoder of 12:54 was started by WallpaperAerialsExtension (launchd's log).
- rootprobe/darwin27/dark_apps.inc: while the built-in screen is really off, WallpaperAerialsExtension, legacyScreenSaver and ScreenSaverEngine are paused as pid_suspend() does it, looked for every 5 seconds, resumed when the light comes on. WindowServer is still not told of the dark (its sleep and wake path could leave the screen black).
- A program refused by blade-skip: posix_spawn answers xpcproxy only after 60 seconds (from 180 s after the start; a signal ends the wait).
- rootprobe/dark_record.inc: a line "blade-dark: ... s, laptop ... W ..." every ten minutes of screen-off and at the end. Look: log show --predicate 'process=="kernel" AND eventMessage CONTAINS "blade-dark"'.
- The first build stopped: blade_refuse_rest was used before it was declared.
- To test: 30 minutes and more with the lid closed on battery, screen saver on; wake; restart (does the waiting xpcproxy end at once?).

### The closed laptop is silent and rests (28 December, z7ki6r4l runs)
- Lid closed 13:37:48 to 14:55:47 on battery, 78 minutes, screen saver on. Fan 0 from about 13:39:30 to the end, 32 to 36 degrees. Kernel's record: laptop 2.5 to 2.7 W in the first 20 minutes, 3.2 to 3.3 W after the screen saver's start (13:58); C6 21 to 25 %, C8 13 to 17 %, C9 11 to 13 %, C10 0.
- The battery says 3253 to 2666 mAh, 587 mAh: about 5.3 W. The chip's laptop counter reads lower than the battery; take the battery's figure for battery life. Before: 942 mAh in 38 minutes.
- The film decoder used 19 s of processor time in 58 minutes (before: 23 min in 19 min); WallpaperAerialsExtension 2.7 s. WindowServer goes from under 1 % to 9.5 % when the screen saver starts and stays there: next.
- On the charger the dark laptop took about 6.6 W this noon (another measurement: display just off, soon after the start).
- Seen earlier: lid open and at rest the controller itself turns the fan at 3000 at 42 degrees, mode 1.

### Kernel zcjl28mx: silence soon after the lid closes (28 December; built, all checks passed, not started)
- uuid 6B98E8D6-7D95-3168-A40E-D7AC038774EE. The owner wants the fan off within 15 s of closing the lid; on z7ki6r4l it took about 95 s.
- BladeFan: lid closed and no screen lit (debug.blade_dark_alone 2): the notice "display off" (group 1, command 0x15, as Linux before a sleep) and the battery mode (2), within about 2 s; lid open or 55 degrees (75 at once): "display on" (0x16) and the normal rule. Begins only below 47 degrees. debug.blade_fan_quiet: 0 none, 1 mode, 2 notice, 3 both (now).
- Deep rest after 5 dark seconds under a closed lid instead of 20.
- NOT KNOWN: whether the controller stops the fan sooner for either; how keys and trackpad behave in the second after opening. The driver logs "the fan stands still, N s after the lid".
- Credit: Linux surface_aggregator (controller.c, core.c), surface_platform_profile.c.
- WindowServer in the dark: under 1 % until the screen saver starts, then about 9.5 %; cause not found.

### zcjl28mx ran; the notice was never sent; corrected kernel 156bnjhy (28 December; built, all checks passed, not started)
- zcjl28mx (lid closed 15:12:10 to 15:18:12, 2 minutes after the start): deep rest 7 s after the lid, 7.0 W over 355 s, keys, trackpad and all else worked. No "display off" line: sysctl_root() refuses a driver every setting without CTLFLAG_KERN, and debug.blade_dark_alone had none. The tests before did not cover it.
- 156bnjhy, uuid 00B0199E-B314-3EAE-9001-A3B8DFA34635: the flag set (seen in the finished kernel), a test for it, a log line "the kernel's word about the lid: readable"; quiet begins below 50 degrees and ends at a mean of 58 or one reading of 75.
- Not known still: whether the controller stops the fan sooner.

### 156bnjhy: the fan stands still 29 s after the lid (28 December, runs)
- Lid closed 15:31:16, under 3 minutes after the start, fan in mode 3 until then, 45 degrees, battery. "Display off" taken by the controller 0.4 s after the lid, mode 2 at 0.5 s, fan 0 at 28.6 s (read every 5 s; z7ki6r4l: about 95 s). Lid open 15:34:25: "display on" taken after 0.2 s, mode 1.
- The dark 185 s: 6.0 W, C8 27 %, C9 28 % (before: 13 and 10): the chip rests deeper; whether the notice does it is not proven.
- Goal 15 s not reached. Next: the same from mode 1 and cool, before anything is built. Then perhaps the fan's own profile (group 5, command 0x0e, 1: battery saver; not known on this model) or D0 exit (0x33).
- The owner skipped the second fan test (28 December): parked at 29 s. The log keeps every lid closing.

### Kernel 0wt5k4j3: the trackpad's scrolling speed can be set (28 December; built, all checks passed, not started)
- The owner wanted 20 % slower scrolling. com.apple.trackpad.scrolling set to 0.16 changed nothing: IOHIDPointerScrollFilter, which applies it, is ARM code only (the keyboard filter's fault again). The owner noticed; it had been reported as active too early.
- uuid AA6E5516-E1D7-3EA9-BCFD-A36B2FDA02AB. keyboard/scroll_filter.cpp: our own filter in its place, only scroll events of a trackpad: 0.3125 (macOS's own) as before, 0.16 four fifths, limits 0.4 and 3. Pointer, mice and touch untouched. Handed over by the kernel like the keyboard filter (BLADE_SCROLL).
- Look: hidutil dump services, "BladeScrollFilter", ScrollFactor. Not known: whether macOS hands the setting to the filter at login.

### Kernel h3f4zdfc: scrolling ten times too fast, put right (28 December; runs, owner: "perfect, works now")
- 0wt5k4j3 ran: the filter was loaded and took the setting (tools/scroll_check.m, 16 strokes by the owner: 55.8 points for each point of the fingers at 0.3125, 32.9 at 0; ratio 0.59 as meant). The owner still found it as fast as before.
- Cause: raw trackpad units (400 for an inch) are taken for lines, ten points each. Apple's filter multiplies by 0.1 and by a curve of the fingers' speed; the first version did neither.
- uuid CA1202EF-EAFC-38AF-B7D5-CE51C48E6CCD. scroll_filter.cpp now uses Apple's published IOHIDAcceleration code (compiled from private/src-hid, not in this repository) and the driver's curves. Made-up strokes of 611 units: 210 points in 1.5 s, 477 in 0.3 s, 742 in 0.12 s (measured before: about 6,200). com.apple.trackpad.scrolling 0.16: 0.91, 0.79 and 0.76 of the usual.
- Look: hidutil dump services: ScrollCurve 1, ScrollSetting. The pointer still goes without Apple's curve.

### Kernel zplp2_jm: may the USB-C part rest in the dark? (28 December; built, all checks passed, not started)
- C10 is still 0. Overlooking all waits did not help, so something is awake, not impatient. Suspect: the chip's own USB-C part (0:7.0, 7.1, 0d.0, 0d.2), always in D0 here; Linux puts it into D3 before a sleep. Not proven.
- uuid 85DAFA48-E043-3A62-B0A5-CC822D888E0A. rootprobe/rest_ports.h: into D3hot and back, only when nothing is plugged in and the part keeps its settings; the USB controller is stopped before and compared after. By hand only: debug.blade_rest_try bits 26 and 27; debug.blade_rest_ports tells what happened, with the processor's limits for C8 to C10.
- Test: tools/sleep_ports.sh (sudo, about 80 s dark). Risk: USB-C sockets deaf until a restart. Only tried on a pretend chip (tests/rest_ports.c).
- 28 December's changes were published up to 921d99a with the owner's yes.

### zplp2_jm ran: the USB-C part rests and comes back, nothing saved yet (28 December)
- tools/sleep_ports.sh, 602 s after the start, battery, 36 degrees: 5.8 W in all three parts, C8 13 to 14 % C9 11 to 12 %, C10 0. Thunderbolt controller and USB controller: went to rest and came back; screen back in 106 ms, seen by the owner.
- The two Thunderbolt ports were left awake: they forget their settings (No_Soft_Reset 0). So the trial was not complete. Next: they rest too and get their settings back. No limits (IRTL) set by the firmware for C8 to C10.
- C9 can only come from processors that all asked for C10 (our levels are C8 and C10): something else on the chip refuses it.
- Graphics 1.1 to 1.4 W in short dark tests, 0.0 W in the 78 minutes under the lid: not understood; the test now shows how long the graphics part is asleep.
- Same boot, after the test: a USB stick shows up on TXHC, the USB controller that had rested (owner, ioreg).

### Kernel wv_cj7ea: the two Thunderbolt ports rest too (28 December; built, all checks passed, not started)
- uuid CA322F9F-FA45-389E-933F-69557D4B14D5. Their first 256 bytes of settings are given back after the rest; debug.blade_rest_ports counts how many words. Test as before: tools/sleep_ports.sh, now with the graphics part's sleep in each part. By hand only.

### For other owners of the same laptop (28 December)
- The owner asked for everything another Surface Laptop Studio needs. Published: CLAUDE.md (guide), tools/new_laptop.sh (looks only), outside/xnulinux (two GPL build scripts the build needs), our seven drivers of wv_cj7ea as a release (tools/pack_kexts.py). Not published: FLAT.BIN (Apple's drivers), MAC.EFI (this disk's identifiers, Apple's logo). Never tried on a second laptop; three inputs have no recipe yet.
- wv_cj7ea runs (uuid read on 28 December); its dark test is still to come.
