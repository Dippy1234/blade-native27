# Intel path at ac9718f

| Subsystem | Apple source location | Hosted change or boundary | Linux service used | Native replacement | First test |
|---|---|---|---|---|---|
| CPU entry | osfmk/x86_64/start.s | xnu86 starts at vstart | module and foreign world | __start and _pstart | VSTART_ENTRY |
| Page tables | osfmk/x86_64/{boot_pt,pmap}.c | slot 511 sharing, patch 0003 | host mappings | Apple bootstrap page tables | check low identity and high kernel mappings |
| Interrupts | osfmk/i386/lapic_native.c | hosted IDT, 0006 | host interrupt delivery | native IDT and LAPIC | timer vector counter |
| Clocks | osfmk/i386/rtclock_native.c | hosted scheduling boundary | host scheduling | calibrated TSC | compare monotonic progress |
| ACPI | osfmk/i386/acpi.c | XnuPlatform data | host board description | validate RSDP/XSDT and MADT | enumerate CPUs |
| PCI | iokit/Kernel/IOService.cpp | hosted devices | Linux PCI drivers | matching ACPI and PCI families required | match 8086:9a17 |
| Memory | osfmk/i386/i386_vm_init.c | fki_contig_alloc_any | Linux pages | EFI descriptors and pmap | reserve runtime regions |
| Storage | bsd/kern/bsd_init.c | hosted disk, 0007 | NBD | xHCI, USB mass storage, SCSI, block, APFS | external marker after takeover |
| Console | pexpert/i386/pe_init.c | shared framebuffer | Linux display | GOP to Boot_Video | distinguish early kernel output |
| IOKit | iokit/Kernel/IOStartIOKit.cpp | XnuPlatform | FKI channels | native matching and driver collection | provider tree before root |
| Process startup | bsd/kern/kern_exec.c | Hao stub payload | host-specific services unverified per process | validate dyld and native or adapted runtime | PID 1 and library mappings |

These are boundaries to test. Direct FKI evidence is strongest for contiguous memory and channels. No hosted device implementation was copied into the native branch.

## Handoff contract
The diagnostic only calls returning firmware services. A future loader must select its own loaded-image device, GPT identity and expected APFS volume UUID exclusively. No default root search. Require signed compatible collection metadata and a bootable root before staging. Neither exists here.

* Parse LC_SEGMENT_64 with overflow and overlap checks, copy file ranges and zero virtual tails. Zero-VM __CTF in the extracted control is file-only. LC_UNIXTHREAD reports 0xffffff8000100000 there. This prebuilt input is for inspection only. Resolve entry against the new kernel's __HIB and symbols at link time. Reject unverified relocation or slide formats.
* Apple start.s lines 130–163 expect flat 32-bit protected mode with paging off and EAX pointing to low boot_args. Preserve low __HIB and 2 MiB text alignment. A future trampoline must leave UEFI long mode safely and establish those conditions. The assembly preserves EDI, installs GDT and transitions to long mode before calling _vstart. Never call this entry as an EFI function.
* Compile pexpert/pexpert/i386/boot.h via tools/layout.py. The loader supplies version 2 revision 1, EFI mode 64, command line, kernel range, slide, physical KC header, flattened Apple device tree and chosen memory map. XNU i386_init.c consumes the KC pointer via ml_static_ptovirt and i386_slide_and_rebase_image. Preserve the collection's chained fixups. Hosted rebase tables cannot substitute.
* Firmware supplies the final memory map, descriptor size/version, system table and runtime ranges, ACPI configuration tables and GOP framebuffer geometry. The loader must reserve low buffers, validate widths, convey ACPI via EFI/device tree, translate framebuffer format and stride, and avoid truncating high pointers. Only a later loader may exit services using a fresh map key. Synthetic checks cover layout only.
* Expected chain from build/entry/*.nm is _pstart → _vstart → PE_init_platform(FALSE) → _i386_init → PE_init_platform(TRUE). The inserted early debug event is Blade Native 27 XNU i386_init. It needs trace capture and final linked symbols. A string in an object is no execution evidence.

## Research executable dry run

Run bash tools/build_research.sh after the ABI control. The research executable is restricted to offline inspection. The preflight reads absolute fileset offsets and validates an Intel LC_UNIXTHREAD program counter inside the file-backed __HIB,__text section. No fixed start offset is assumed. The host harness runs the same validator on the standalone research file, then checks the entry against __start and _pstart. It checks the leading mov from EAX to EDI in osfmk/x86_64/start.s. The boot filesystem preflight still requires a collection. A standalone executable cannot meet that check.

tools/entry_dryrun.py maps only file-backed ranges into a non-executable byte array, checks zero tails, and rejects truncated or overlapping mappings. The simulated address is relative to the zero-slide Intel base from MakeInc.def. No physical mapping, collection rebasing, transfer or firmware calls occur. Current evidence ends before the trampoline, native driver startup and root discovery.

## Handoff rehearsal and physical memory survey

efi/handoff.c is a separate freestanding object. tools/handoff.py cross-compiles it for AMD64 EFI and runs a host harness using the same builder and Apple's Intel boot.h. The harness compiles the pinned device_tree.c lookup routines with host definitions for basic types, overflow checks and panic. Lookup verifies the synthetic /chosen/random-seed and /chosen/memory-map nodes. prng_random.c requires 64 bytes on x86_64. The deterministic test seed must never be used on hardware. The 256-byte example tree is incomplete, with no platform data, ACPI mappings or storage identification.

The synthetic unslid executable uses a zero KC header as allowed by vstart in osfmk/i386/i386_init.c. The separate collection reader checks the embedded kernel's MH_DYLIB_IN_CACHE flag, first __TEXT mapping, declared header address and file-backed entry. It does not authenticate or rebase a collection. Both EFI variants still return to firmware. The preflight surveys the research kernel's contiguous low-memory span in a snapshot. Its own pool allocation can affect the result. Free pages at this instant do not guarantee later allocation or a successful switch from EFI long mode.
