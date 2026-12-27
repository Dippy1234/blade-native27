# Hand-over: Blade Native 27 on the Surface Laptop Studio (for the next AI assistant)

Written 21 December 2026, last updated the same evening (latest state: macOS 27 starts on the Surface without the
stick; the owner now works from macOS on the Surface). Read this first, then `docs/SURFACE-GUIDE.md` (detail, commands) and `STATUS.md` (full history,
newest at the bottom).

## Newest (27 December 2026, evening)

Kernel 1efjrbj7 runs (translator out29). Read the last sections of `STATUS.md` (from "27 December 2026, afternoon: any ARM program") first; the way to test ARM programs is `tests/test_new_translator.py`, `tools/app_sweep.py`, `tests/other_programs.c`.
Open: a hard crash without a trace on 27 December 18:11 while every System Settings pane was opened during a build; Rhino freezes while drawing; Messages' helper imagent; ARM libraries inserted with DYLD_INSERT_LIBRARIES.

## 24 December 2026, evening

- macOS 27.3.1 (26C91) on the internal drive; kernels are built and installed on the Surface itself (`tools/install_main.sh`). The model name is the laptop's own, `SurfaceLaptopStudio1964,1`; the Mac names below are no longer used.
- What works and what does not: the table at the top of `README.md`. Newest facts and measurements: the end of `STATUS.md`.
- Running: our own build of the Metal translator (`translator/`). Which kernel runs: compare `sysctl kern.uuid` with the uuid of `build/surface-mount-N/kernel.mount-probe`.
- Next: confirm the Spotlight addition, a quiet sleep (`tools/sleep_look.sh`), lower processor use of the window server, refresh rate choice and rotation for outside monitors.
- **For another laptop:** nothing here starts unchanged. The disks, chips, ACPI tables and firmware addresses in the tools belong to our two laptops. Read before running, and never let a script write to a disk its owner has not named.

## 0. Newer than the rest of this file (22 December 2026)

The Surface now builds its own kernels (`tools/rebuild.sh`), so section 5's "Building kernels ... still need the Blade" is out of date. Details: the end of `STATUS.md`.

- Works, confirmed by the owner: touch with one finger, speakers, built-in microphone and its volume slider, the USB menu with a safe copy (`tools/usb_menu.sh`).
- The owner chose the model name Mac17,11 (`blade-model=`), knowing that it also goes to Apple. Serial number, UUID and processor stay real. Off by default.
- WindowServer's processor use comes from display sizes larger than the panel: CoreDisplay shrinks each picture in `RunFullDisplayPipe` and makes its colour
  tables anew (337 % of a core at 1680x1120, 47 % at 1200x800; `tools/drag_test.sh`). Use 1200x800 until that is fixed.
- Open: a fix for the larger sizes; WindowServer's stops in `MetalContext::StartComposite`; macOS 27.3.1 works from the USB menu (22 December: Wi-Fi, Safari, menu bar; see the end of `STATUS.md`); starting it without the stick: `tools/install_main.sh`, not run yet.

## 1. The project in short

A **source-built Intel XNU kernel** starts **macOS 27.2.1 (26B131)** on PCs without OpenCore and without a VM. Our own UEFI
loader (`efi/`) reads a prebuilt kernel collection file (`FLAT.BIN`: kernel + an explicit list of drivers), switches off
devices it does not hand over, leaves the firmware and jumps into the kernel.

- **Surface Laptop Studio 2021** (i7-11370H, Iris Xe 8086:9A49, 2 TB WD SN740 NVMe, Intel AX200): macOS 27 is installed
  on the internal drive. This is the current focus.
- **Razer Blade 15 (2021)**: the build machine (Arch Linux on its internal Sabrent drive). Its own macOS 27 runs from a
  Micron USB SSD. **Never touch the Micron for Surface work.**
- Public repo: `github.com/Dippy1234/blade-native27`, branch `native`.

## 2. The owner (how to work with them)

- **They cannot code.** Plain words, short steps, exact copy-paste commands, one per block. You do all coding and testing.
- **They run every `sudo`, boot, restart and disk step themselves.** Ask before any disk write, reboot, deletion, package
  install or download (say name, source, size). Ask before running any virtual machine.
- They answer mostly with **photos of the screen**. Read them carefully (the text at the top left of a loader screen says
  exactly where it stopped).
- **No fake labels**: report a feature only when it really works on the hardware. Say plainly what is untested.
- **Never** ask for, print or log account names, passwords, Wi-Fi names/keys, serial numbers, MAC addresses, or the
  `dsmos.key`. Never open their OpenCore `config.plist`.
- **Never commit or redistribute Apple binaries.** Patch at build time from the owner's own copies.
- **GitHub is public:** push only when the owner says to publish.
- Do not spoof an Apple-silicon identity to Apple's servers.
- Update `STATUS.md` after each milestone. Run the tests (`bash test.sh`) and report passed/failed/skipped.

## 3. How the Surface is laid out now

| Where | What |
|---|---|
| Surface disk0s1 (EFI, FAT32, 197 MiB usable) | `EFI/BOOT/BOOTX64.EFI` = start-up picker, `EFI/BLADE27/MAC.EFI` = loader, `EFI/BLADE27/FLAT.BIN` = kernel collection (~115 MB, only ONE copy fits) |
| Surface disk0s2 | APFS, macOS 27, grown to the whole 2 TB (21 December 2026) |
| BLADE USB stick p1 (1 GiB ESP) | picker + `MAC.EFI`/`FLAT.BIN` (internal macOS) + `RECOVERY.EFI`/`RECOVERY.BIN` (Recovery) |
| BLADE USB stick p2 | Apple's macOS 26 Recovery (25G83) with an extra **Install macOS 27** button |
| BLADE USB stick p3 BLADE-DATA (FAT32) | `blade27/`: installer app, `install27.sh`, macOS 27 in pieces, `startup/` files |

Start from the stick: hold **Volume Down**, press power. The picker always shows from USB; choose **Options** for
Recovery. From the internal drive: press power; hold **Option (Alt)** for the picker.

Recovery's **Install macOS 27** window: **Erase and Install** (type ERASE), **Start Without USB** (copy picker, loader,
kernel to disk0s1), **Use the Whole Drive** (same, then grow APFS to 2 TB; nothing erased).

## 4. What works (confirmed by the owner on the Surface)

Recovery from the stick; macOS 27 install; login, desktop; keyboard, trackpad, tap to click; Wi-Fi; Shut Down/Restart;
**GPU acceleration** (our BladeGPU driver + Metal via Mesa's Intel Vulkan driver, "Intel Iris Xe Graphics");
multi-finger touch gestures; **the start-up picker**; Use the Whole Drive (2 TB).

## 5. Where it stands right now (open, in order)

1. **DONE 21 December 2026: macOS 27 starts on the Surface without the stick** (picker + loader + kernel on disk0s1,
   loader fix `ISO_NO_BOOT_USB`, commit 6f84e86). From now on the owner works from macOS on the Surface. Keep the stick
   for Recovery (picker > Options) and for putting new kernels on disk0s1 (Recovery > Install macOS 27 > Start Without
   USB). If Start Without USB says "no room" although disk0s1 is nearly empty, run in Recovery's Terminal:
   `diskutil unmount disk0s1; fsck_msdos -y /dev/disk0s1; diskutil mount disk0s1` (the FAT free count went wrong once
   after a copy ran out of room; the installer now does this itself, from the next stick update).
2. **Everything feels slow** with acceleration on. Not measured. Ask the owner for:
   `grep -E "blade-flip|blade-pointer|blade-gpu:|blade-metal|blade-screen|shown to the next" /private/var/db/blade-boot.log | tail -30`
3. **One-finger touch** does not work (gestures do). Ask for `ioreg -l -w0 -r -c SurfacePointer | head -60`.
4. **FAT does not mount inside our macOS 27** (`sudo diskutil mount disk0s1` hangs, USB sticks unreadable) even with
   msdosfs in the collection. Do EFI work from Recovery until fixed.
5. Trackpad click still slightly too firm (levels 150/180/230 in `tools/surface_kexts.py`; owner's resting finger ~138).
6. Later: Recovery on the internal drive (now only on the stick), a loader that finds its partition at run time (the
   current one has the partition UUID built in, so it cannot be shared yet), (brightness and Bluetooth work on 27.3.1; the open list is at the end of `STATUS.md`),
   NTFS, our own Software Update, an in-macOS updater app.

**Working from macOS on the Surface:** reading logs and settings, the diagnostic commands in `docs/SURFACE-GUIDE.md`
section 7, and editing this repo all work there. Building kernels and writing the stick still need the Blade (Linux tools,
the owner's Apple files). The EFI partition cannot be changed from inside macOS 27 yet (FAT mount hangs, problem 4):
use Recovery for that.

## 6. Build and update loop (on the Blade, from `~/blade-native27`)

```
# kernel builds (the full option list is in STATUS.md, e.g. its line with "--laptop --launchd --desktop --surface"):
python3 tools/root_mount.py SYSTEM_IMAGE --laptop --launchd --desktop --surface --internal build/surface-install/result.txt
python3 tools/root_mount.py SYSTEM_IMAGE --laptop --launchd --desktop --surface --recovery
python3 tools/surface_write.py                    # stage: picker + both loaders + startup/ files (no writing)
bash test.sh                                      # 165 tests, 4 skipped is normal
python3 tools/surface_install.py extras           # installer app, script, startup/ files onto BLADE-DATA
python3 tools/surface_write.py --write --boot-only   # stick's boot partition (finds the stick by model/USB id)
```

Rehearse installer-script changes with fake `diskutil` before the owner runs them (there is no real Mac on the Blade).
Run heavy builds with `nice`. `~/xnulinux`, `~/xnu86-kit`, `~/macos27`, `~/w` are read-only. Never touch the Blade's
Arch EFI, boot order, NVRAM or firmware settings.

## 7. Not yet on the stick

The last installer change (`tools/surface_install27.sh`: runs `fsck_msdos` when disk0s1 looks short of room) is in the repo
but not yet on the BLADE stick. Put it there from the Blade with `python3 tools/surface_install.py extras`.

## 8. Key files

| File | What |
|---|---|
| `efi/picker.c`, `tools/picker_art.py` | start-up picker and its own drawings |
| `efi/collection_entry.h`, `entry/isolate.h` | hand-over to the kernel; device isolation lists (Surface/Blade) |
| `efi/system_probe.h`, `efi/preflight.h` | finding the macOS partition, reading `FLAT.BIN` (`BLADE_FLAT_PATH`) |
| `tools/drivers.py`, `tools/root_mount.py` | driver allow-list, kernel collection build |
| `tools/surface_write.py`, `tools/image.py` | stick builder, FAT image writer |
| `tools/surface_install27.sh`, `tools/surface_install.py`, `tools/surface_installer/main.m` | installer script, its staging, its window |
| `tools/surface_kexts.py`, `tools/metal_bundle.py`, `rootprobe/*.inc` | trackpad click levels, GPU bundle, in-kernel GPU/screen code |
| `docs/SURFACE-GUIDE.md` | full guide and read-only diagnostic commands |
