# Blade Native 27 | Codex project brief

15 December 2026 · Razer Blade 15 Advanced RZ09-0409 · Arch Linux development host

## Start here

Codex, begin implementation now. Use **Apple’s open-source XNU** as the kernel source. Study the local xnu86 port for reusable Intel changes. Build a separate x86-64 UEFI path to a source-built kernel. Do not substitute Anathema, a prebuilt kernel, a hosted module or a VM for this deliverable. Do not resume optimisation of the hosted project. Continue safe work when a dependency is missing and report the precise blocker with evidence.

The final test is a cold boot through the Razer’s one-time UEFI menu from the owner’s approximately 500 GB external drive. That drive must supply its own EFI files, kernel and macOS 27 root. XNU must control the hardware without Linux or a hypervisor. Verify the running kernel, system build, root device, login and desktop. With the drive removed, Arch must still boot normally.

Arch remains the default OS. Leave the hosted experiment running if it is already running. A physical boot test requires a planned interruption because the laptop cannot keep that Arch session running during a bare-metal boot. Do all possible development before scheduling that interruption.

## First session on Arch

1. Read applicable local project instructions. Work as the normal user. Check that the new directory is on the intended development filesystem, outside the hosted trees and the external target. Reject symlink redirection or an unrelated existing directory. On resume, inspect the existing native project and preserve its changes.
2. Create a private project at `~/blade-native27`. Keep the brief in `AGENTS.md` if that file is free, otherwise preserve it and use `NATIVE-BRIEF.md`. Initialise a local Git repository if appropriate. Ignore private inventory, build products, external checkouts, disk images, Apple binaries and logs. No publishing.
3. Run the following from Bash on the actual Blade after the path checks. A different host may build tools and fixtures, but must not be recorded as the Razer. Missing commands are findings. Do not install system packages or elevate privileges automatically.

```bash
umask 077
root="$HOME/blade-native27"
mkdir -p "$root"/{src,build,private,docs,tools,tests,efi} || exit 1
cd "$root" || exit 1
(
  uname -smr
  for field in product_name product_version bios_version; do
    cat "/sys/class/dmi/id/$field"
  done
  lscpu
  free -h
  df -h .
  findmnt -T .
  findmnt -rn -o TARGET,SOURCE,FSTYPE
  lsblk -b -o NAME,PATH,PKNAME,TYPE,SIZE,TRAN,MODEL,SERIAL,WWN,FSTYPE,MOUNTPOINTS
  ls -l /dev/disk/by-id/
  swapon --show
  lspci -nnk
  lsusb -t
  test -d /sys/firmware/efi && echo "UEFI host"
  command -v mokutil && mokutil --sb-state
  systemctl --user is-active blade27.service
  pgrep -l -f '[q]emu-system|[x]nudrmd|[v]m-boot27'
  for tool in git make clang ld.lld lld-link llvm-readobj llvm-objdump python3; do
    command -v "$tool" || echo "Unavailable: $tool"
  done
  for item in xnu86.ko fki.ko BootKC.kc; do
    p="$HOME/macos27/laptop/$item"
    if test -f "$p"; then file "$p"; sha256sum "$p"; fi
  done
) > "private/host-$(date -u +%Y%m%dT%H%M%SZ).txt" 2>&1
```

4. Review the private capture locally. Redact serials, UUIDs, credentials, keys, user data and unrelated paths from summaries. Record observed hardware, free space, active workloads and missing tools. If a workload is busy, use low-priority, limited builds. Never start the hosted Mac and its QEMU rig together. Leave both alone.
5. Fetch Apple's source in the new project if absent. Record the actual revision. Treat the default branch as a discovery snapshot. Do not label it macOS 27 without mapping the version.

```bash
cd "$HOME/blade-native27" || exit 1
if [ ! -e src/xnu ]; then
  git clone --filter=blob:none --no-checkout https://github.com/apple-oss-distributions/xnu.git src/xnu &&
    git -C src/xnu checkout --detach HEAD
fi
git -C src/xnu remote get-url origin
git -C src/xnu rev-parse HEAD
git -C src/xnu tag --sort=-version:refname | head -20
git -C src/xnu grep -n -E 'i386_init|struct boot_args|PE_init_platform|machine_startup' -- osfmk pexpert | head -80
```

If offline, use a verified local Apple tree read-only or an independent copy. Never change branches, initialise submodules, fetch into or clean the hosted trees. Inspect source and build scripts before executing anything. Record URLs, commits, tags and local modifications in `docs/sources.md`.

## Evidence to recover from the existing work

The owner's Blade report was checked at 20:26 GMT on 15 December 2026. Treat this table as prior evidence. Update observations separately.

| Item | What to preserve or verify |
| --- | --- |
| Hardware | Core i7-11800H, 64 GiB, Tiger Lake UHD 8086:9a60, RTX 3080 Laptop 8 GB, previously reported device 249c. Intel drives the reported 2560 × 1440 240 Hz panel. Verify current routing, BIOS and IDs. |
| Arch | GNOME on Wayland. Preserve boot order, internal ESP, bootloader, kernel, drivers, user services and power settings. |
| Main hosted build | 27.2.1 (26B131), xnu86 and fki. Update 17 installed at 19:32. Last recorded main boot was 19:07. Isolated rehearsal reached login, loaded Rust in WindowServer and launched six apps. Main post-update login and pairing were unverified. |
| Separate experiment | 27.3 (26C62) under `~/macos27/work/try273/`. Migration completed, loginwindow crashes unresolved. Keep it isolated. Never mix its kernel, caches or frameworks into 26B131. |
| Earlier native control | Tahoe previously booted through OpenCore. Trackpad later worked with VoodooI2C-related components. If available, inspect a copy of the EFI for ACPI, USB, input and display clues. Verify compatibility afresh. No EFI transplant. |
| Graphics | XnuCpuMetal → Rust libxnu_m2v.dylib → Mesa Venus → XnuDrm → Linux xnudrmd and virglrenderer. These depend on host services. The RTX worker has no verified application result. |

Keep Update 17 and the installed renderer intact. At 1080p the single-run QEMU glass test measured 17.71/17.05 FPS for baseline and 16.88/13.67 for Update 17, installed/experimental renderer respectively. Update 17 small copies improved from 1.558 to 0.986 ms while 16 MiB copies rose from 7.484 to 9.346 ms. Clocks varied and the RTX was suspended before and after testing. These measurements do not predict native GPU performance. Leave the experimental renderer uninstalled.

### Read-only local investigation

- Under `~/macos27/laptop/`, read `boot27.sh`, `vm-boot27.sh`, sanitised portions of `vm-boot.log` and relevant configuration. Trace the actual execution chain, including any QEMU/KVM, module loader and guest boundaries. Filenames alone cannot establish where XNU runs.
- Inspect `~/xnu86-kit/`, `~/xnulinux/x86/` and matching build recipes. Locate the Apple baseline, patch series, generated headers, compiler targets and final links. Trace callers of FKI and Linux imports. Use static tools such as `readelf -h` and `nm -u` on ELF modules only. Never insert or unload modules.
- Under `~/macos27/`, consult `work/roadmap/STATUS.txt`, `work/roadmap/release/run-69e5f0d9e6.log`, `updates/17-blade/`, `rig/out/` and the earlier handover and roadmap if present. Graphics sources include `work/roadmap/{rust,gpu}`, `~/xnu86-kit/gpu-build/m2v`, `~/xnulinux/gpu/xnu-drm` and `~/xnulinux/x86/kexts/XnuCpuMetal`. Do not execute their release, rollback, benchmark or boot scripts.
- The owner’s latest local Codex inventory places `~/macos27/laptop/` on `/dev/nvme0n1p2`. Exclude the **entire parent disk** `/dev/nvme0n1` and all its partitions, plus any disk now backing those paths if numbering changes. Verify with `findmnt -T "$HOME/macos27/laptop"` and resolve the parent chain. Protect `laptop/macos27.qcow2` (~4.6 GB writable layer with apps, files and updates), its required `laptop/macos27-base.qcow2` (~35 GB base), all backups, `disk/stage5.qcow2` and the 27.3 experiment. Never attach, mount, convert, repair, snapshot or bypass locks on live disks. Use already extracted files or independent offline inputs. Defer unavailable evidence without interrupting the host.

## Implement these work items in order

### 1. Establish which Intel components actually exist

Build `tools/inspect_macho.py` with standard-library tests. Accept individual regular files, refuse block devices, bound all offsets and lengths, and report format, CPU type/subtype, slices, file type and UUID when present. Handle thin and universal Mach-O, FAT64, byte order, truncated headers and unknown wrappers. Identify ELF separately. Detect kernel collections and dyld caches as distinct formats. Mark unsupported containers unresolved. Do not infer CPU architecture from filenames, strings or a surrounding ELF file.

From independent, owner-provided inputs, inventory the kernel, BootKC contents, launchd, dyld, shared cache and subcaches, libSystem, WindowServer, loginwindow, Finder and Dock. Record build, source, SHA-256 and executable architecture per item. Check whether the hosted project recompiles, translates or substitutes any component. Trace a launchd dependency through dyld to the cache. Verify CPU features and ABI compatibility. A cache containing Intel libraries does not establish that every required executable has an Intel slice.

Prefer 27.2.1 (26B131) as the first compatibility target because it is the owner’s working reference. Derive the Darwin/XNU version from trustworthy build records or the matching kernel. Compare to Apple tags and local source history. If no matching public source exists, label any earlier XNU build a bring-up control. Report missing Intel binaries precisely. Continue independent kernel and EFI work even if user space is blocked. Do not claim a working macOS 27 desktop based on a Darwin prompt.

### 2. Produce an independent XNU build

Create `docs/xnu-port.md` with columns for subsystem, Apple source location, hosted change, Linux service used, native replacement and first test. Cover CPU entry, page tables, interrupts, clocks, ACPI, PCI, memory allocation, storage, console, IOKit and process startup. Prefer original Apple Intel implementations where available. Port only justified changes as small reviewable patches on a separate native branch. A Linux .ko cannot be renamed into an EFI kernel.

Read the pinned XNU README and makefiles. Inventory SDK headers, Mach tools, MIG, compiler, linker, build prerequisites and signing or collection requirements. Check the existing local toolchain first. The owner's M4 Mac mini is an optional cross-build host if accessible. Verify its SDK and free space before staging anything. Apple documents the following example, conditional on the SDK actually being present.

```bash
make SDKROOT=macosx.internal ARCH_CONFIGS=X86_64 KERNEL_CONFIGS=DEVELOPMENT
```

Do not assume public Xcode includes that SDK. Record the first missing dependency, its consumer and a reproducible test. Implement `tools/check_build.py` and a repeatable build wrapper using the verified environment. Save compiler versions, source revision, applied diffs, build log, symbols, UUID and SHA-256. Verify Mach-O x86_64 output and resolve any remaining host dependencies. An independently built kernel still needs compatible platform drivers and a suitable boot collection.

### 3. Build an x64 UEFI diagnostic now

In `efi/`, implement a minimal EFI application using a locally available toolchain. Print a distinctive Blade Native 27 marker, firmware architecture, GOP mode, memory map summary, ACPI pointer availability and loaded-image device path. Return cleanly to firmware without changing variables or exiting boot services. Build into a directory under `build/` with fallback path `EFI/BOOT/BOOTX64.EFI`. Verify PE32+ AMD64 and EFI application subsystem. Add a reproducible build command and automated header checks. Use synthetic inputs to test parsers even if the compiler is missing.

For the later loader, derive the interface from the selected XNU source. Trace the entry point, expected processor state, Mach-O segments and relocations, boot_args layout, EFI memory descriptors, device tree, ACPI tables, framebuffer and kernel collection metadata. Document which layer supplies each field. Add bounds tests and a dry run before transferring control. Only the actual loader may exit boot services. Capture a distinctive early XNU marker from source and retain a symbolicated last checkpoint. Distinguish firmware output from kernel output.

### 4. Prove external root access before installing

Identify the actual drive transport. For USB, map the exact physical port, xHCI controller PCI ID, bridge VID/PID and UAS or mass-storage path. For Thunderbolt or native PCIe, trace the actual controller instead. Verify required drivers can load before root mount. Firmware visibility alone ends too early to prove this. Test enumeration after kernel takeover, read a unique marker from a disposable test volume and match the intended APFS volume UUID. If the root disappears, debug the controller, bridge, driver dependencies and port mapping before changing user space.

Start with firmware framebuffer output, basic USB keyboard and mouse and a minimal read-only diagnostic root where feasible. Then test APFS root, launchd, dyld, WindowServer, loginwindow and desktop in sequence. Preserve the first failure log for each change. Only then prioritise internal input, battery, audio, networking, sleep and graphics. Track Metal acceleration separately. Prior Tahoe NVIDIA and Reims experiments are research references only. Never assume Linux Vulkan services exist in native XNU.

## External drive protection and installation

**No disk write is authorised by this brief.** The user wants a future installation on the approximately 500 GB external disk. Its identity and permission to erase existing contents have not been established. Continue coding and testing with regular files in the new workspace while unresolved.

1. Implement a read-only target report using `lsblk --json --bytes`, mount and swap data, stable by-id links and device ancestry. Include model, exact bytes, masked serial, transport, partitions, labels and active holders. Approximately 500 GB can appear as 466 GiB. Never identify a target by capacity or a transient device name alone.
2. Exclude all internal storage, the reported Linux SSD, all disks backing root, home, boot, EFI, swap, project data, LVM, RAID and encrypted mappings. Reject mounted, busy, ambiguous or unidentifiable targets. Test with synthetic fixtures for two equal-size drives, a USB bridge with no serial, changed device names, mounted children, mapped root, missing target and an unambiguous idle external candidate. A passing result permits a proposal only.
3. Build a candidate GPT image in a new regular file. Inspect its partition table, independent FAT32 ESP, fallback loader, APFS container and root selection. Distinguish a diagnostic ESP from complete boot media. Verify the loader points to the external root, with no fallback to internal volumes. Do not assume the hosted qcow2 pair forms a native image.
4. Before any physical write, show the exact target, current contents, backup status, proposed layout, affected partitions and recovery plan. Obtain explicit approval for the named device and destructive scope. Recheck identity and usage immediately before writing. Abort on any change. Prefer a single self-contained external image. If separate installer media is necessary, identify it independently and obtain approval. Never overwrite the boot source while using it.
5. Before any bare-metal test, arrange a maintenance window and a clean shutdown of active work with the owner. Confirm a verified backup and a way to isolate internal storage from experimental writes. If isolation cannot be established, defer the installer. Never change Arch EFI files, boot order, NVRAM, firmware settings or Secure Boot automatically. Use the one-time boot menu. If firmware refuses the loader, record the reason and stop that test.
6. With approved media, record each milestone and verify the mounted root and EFI source. Reboot independently from the external drive, then power down, disconnect it and verify Arch boots as before. Check that the hosted files and service configuration remain intact. Do not automatically launch, roll back or repair the hosted installation.

## End-of-session contract

Deliver working code, tests and evidence in the new directory. Run the tests and report passed, failed and skipped counts. Record the exact command and reason for every skipped hardware test. Update `STATUS.md` after each milestone with source revision, evidence path, first blocker and next executable command. Never report a later stage based on an earlier one.

| Milestone | Required evidence |
| --- | --- |
| Inventory | Redacted host and target report, protected disks and version matrix |
| Build | Reproducible source-built Intel kernel and symbols, or exact dependency failure |
| UEFI | Verified EFI binary, then separately a physical Razer marker |
| XNU | Kernel-origin checkpoint after firmware handoff |
| Storage | External marker read by XNU and confirmed external root |
| System | Build ID, native process architecture, login and responsive desktop |
| Recovery | Repeat cold boot and successful Arch boot with external drive disconnected |

If blocked on Apple inputs, finish the EFI diagnostic, architecture inspector, disk exclusion tests and source comparison. Keep a small local change history. Do not send files, logs, identifiers or reports externally.

## Sources and how to use them

- [Apple XNU source and build instructions](https://github.com/apple-oss-distributions/xnu) and [published tags](https://github.com/apple-oss-distributions/xnu/tags) are the primary kernel references. Apple documents Intel builds. Verify the exact revision and SDK locally.
- [XNULinux](https://github.com/AFK-surf/xnulinux) documents an ARM64 Linux-hosted architecture and FKI services. Compare the local x86 fork directly before drawing conclusions.
- [UniXNU](https://github.com/UniXNU/UniXNU) and [OnePlus Pad 2 Pro macOS](https://github.com/yzddmr6/onepluspad-2pro-macos) provide examples of UEFI integration and hardware-specific porting on ARM64. Use their debugging methods only. Their binaries and device trees do not establish Intel support.
- [UEFI Forum specifications](https://uefi.org/specifications) cover x64 image loading, boot services, device paths, GOP and firmware handoff. Match the relevant revision to the machine.
- Owner evidence includes Blade-macOS27-Project.md, the subsequent local Codex disk inventory, previous native Tahoe work and the Razer hardware history. Verify current local state before acting.

