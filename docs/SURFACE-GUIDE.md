# Blade Native 27 on the Surface Laptop Studio: guide for working on it from the Surface

This guide is for the owner, and for Claude (Claude Code) running **on the Surface itself**, in macOS 27. Give Claude this
file first. It explains what the project is, how the Surface is set up, what works, how to look into problems from the
Surface, and which rules to follow.

---

## 1. What this is, in one paragraph

A kernel we build ourselves from Apple's open-source XNU (version xnu-12377, Intel) starts **macOS 27.2.1 (26B131)**
directly on a **Microsoft Surface Laptop Studio (2021)**, with no OpenCore, no Linux and no virtual machine underneath.
It began on a Razer Blade 15 (the "Blade"), which is still the **build machine**: everything is compiled there, under
Arch Linux, in `~/blade-native27`. The Surface runs the result.

## 2. The Surface's hardware

| Part | Detail |
|---|---|
| Model | Surface Laptop Studio (2021) |
| CPU | Intel Core i7-11370H (Tiger Lake) |
| Graphics | Intel Iris Xe, PCI 8086:9A49 (gfx 12, 96 units) |
| Screen | 2400 x 1600, 120 Hz, touch and pen (Intel THC 8086:A0D0) |
| Storage | 2 TB WD PC SN740 NVMe (SDDPTQE-2T00) |
| Wi-Fi | Intel AX200 |
| Keyboard / trackpad | Surface Aggregator over a serial line (UART 8086:A0A8) |

## 3. How the Surface is set up

**Internal drive (2 TB), erased for this project:**

| Partition | Size | What |
|---|---|---|
| disk0s1 | 210 MB (197 MiB usable) | EFI start-up partition (FAT32). After "Start Without USB": `EFI/BOOT/BOOTX64.EFI` (the start-up picker), `EFI/BLADE27/MAC.EFI` (our loader) and `EFI/BLADE27/FLAT.BIN` (our kernel with its drivers, about 115 MB: only ONE copy fits) |
| disk0s2 | 2 TB (grown by "Use the Whole Drive", 21 December 2026) | APFS container: Macintosh HD (system), Macintosh HD - Data, Preboot, VM |

**The BLADE USB stick (64 GB Samsung FIT), the "recovery stick":**

| Partition | What |
|---|---|
| 1, BLADE-EFI (1 GiB) | `EFI/BOOT/BOOTX64.EFI` (the picker), `EFI/BLADE27/MAC.EFI` + `FLAT.BIN` (macOS 27 on the internal drive), `EFI/BLADE27/RECOVERY.EFI` + `RECOVERY.BIN` (Recovery) |
| 2 | Apple's own macOS 26 Recovery (build 25G83), with one extra button: **Install macOS 27** |
| 3, BLADE-DATA (FAT32, 56 GB) | `blade27/`: the installer app, its script, macOS 27 in pieces, the start-up files, `result.txt` |

**The start-up picker** (`EFI/BOOT/BOOTX64.EFI`, like a Mac's): it starts macOS at once. Hold **Option (Alt)**, Esc or
the space bar while the Surface starts to see **Macintosh HD** and **Options** (Recovery, found on the BLADE stick), Shut Down
and Restart; started from the stick it always shows. Arrow keys and Return, a tap, or the trackpad.

**Starting:**
- **With the stick:** plug it in, start the Surface while holding **Volume Down**, so it starts from USB.
- **Without the stick** (after pressing **Start Without USB** once in the installer window): just press power. The
  Surface's firmware starts `EFI/BOOT/BOOTX64.EFI` from the internal drive. If it does not, open the Surface UEFI
  (hold **Volume Up**, press power) and put **Internal Storage** first in the boot order.
- **Recovery:** start from the stick and choose **Options** in the picker. Recovery's window has **Install macOS 27**,
  with **Start Without USB** (copies the picker, loader and kernel to disk0s1) and **Use the Whole Drive** (the same, then
  grows macOS to the whole 2 TB; nothing is erased).

**How an update gets onto the Surface:** the Blade builds a new kernel, writes it to the stick
(`python3 tools/surface_write.py --write --boot-only`), and refreshes the installer files
(`python3 tools/surface_install.py extras`). On the Surface: start from the stick (it now holds the new kernel), or open
Recovery and press **Install macOS 27 > Start Without USB** to put the new kernel on the internal drive.

## 4. What works (tested on the Surface, 21 December 2026)

- Our kernel starts Apple's macOS 26 Recovery from the stick, and macOS 27 from the internal drive.
- Install from Recovery: one window, type ERASE, macOS 27 is copied to the internal drive and every byte checked.
- Login screen, account creation, desktop.
- Keyboard, trackpad (BigSurface driver), Wi-Fi.
- **Graphics acceleration**: our own GPU driver (BladeGPU) on the Iris Xe, Metal through Mesa's Intel Vulkan driver.
  macOS calls it "Intel Iris Xe Graphics".
- Shut Down and Restart work normally.
- Touch screen: gestures with several fingers.

### Findings, 21 December 2026 (start-up picker and starting without the stick)

- **The picker works** on the Surface (from the stick and from the internal drive): Macintosh HD, Options, Shut Down,
  Restart, with touch, trackpad and keys. Started from USB it always shows; from the internal drive hold Option (Alt).
- **"Use the Whole Drive" first failed** with "copying to /dev/disk0s1 failed (full?)": disk0s1 has 197 MiB and the old
  115 MB `FLAT.BIN` plus the new copy do not both fit. Cleared from Recovery's Terminal with
  `rm -f /Volumes/EFI/EFI/BLADE27/FLAT.BIN /Volumes/EFI/EFI/BLADE27/FLAT.BIN.new`. The installer now removes the old
  kernel first when there is no room for two (the stick still holds a copy). After that it worked: 2 TB in use.
- **Starting from the internal drive stopped** in our loader with "Collection entry blocked by an unknown bus master,
  storage or boot USB": the loader expected to have been started from the USB stick. Fixed (`ISO_NO_BOOT_USB`): started
  from the internal drive, it switches off both USB controllers and the NVMe like every other device; unknown devices
  still stop it. **Works: macOS 27 starts without the stick** (owner, 21 December 2026). On the way, Start Without USB once said "no
  room" with disk0s1 nearly empty (wrong FAT free count); `fsck_msdos -y /dev/disk0s1` in Recovery fixed it.
- Start-up is faster: no start-up text (`-v`), no service tracing or extra logs, in both macOS and Recovery.

## 5. Known problems (what to work on)

| Problem | What is known |
|---|---|
| Everything feels slow with acceleration on | Not measured yet. Collect the lines in section 7.2 first. |
| One-finger touch does not work | Gestures work. One finger goes through `SurfacePointer` (a virtual HID device made by SurfaceTHC). Check whether a driver attaches to it (section 7.4). |
| Trackpad click needs slightly too much pressure | Click levels are set in our copy of BigSurfaceHIDDriver: Light / Medium / Firm = 150 / 180 / 230 (were 380 / 400 / 420). A resting finger reads about 138. Settings > Trackpad > Click picks between them. |
| FAT (USB sticks, the EFI partition) does not mount properly in our macOS 27 | `sudo diskutil mount disk0s1` hangs inside macOS 27 even with the msdosfs driver in the kernel collection (21 December 2026). Do EFI work from Recovery (macOS 26), which mounts FAT fine. The installer stops instead of formatting a partition it could not open. |
| macOS 27 writes to the stick's Recovery partition when the stick is plugged in | The Blade repairs it at the next stick write. Prefer starting without the stick. |
| No screen brightness control | Not done yet. |
| Bluetooth off | Turned off on purpose (`blade-bt=0`). |
| `dyld[...]: open() failed due to 2` lines in Terminal | Harmless: an optional file our build does not have. |
| Native Software Update | Planned: our own updater that downloads Apple's public files and converts them. Apple-silicon spoofing is NOT done. |

## 6. Rules (the owner's, non-negotiable)

- **The owner cannot code.** Claude does the work and explains it in plain words. Every command the owner must type goes
  in its own copy-paste block.
- **The owner runs every `sudo` command and every start-up or disk step themselves.** Claude prepares; the owner runs.
- **Ask before** writing to any disk or partition, erasing anything, installing drivers or packages, or downloading a
  file (say its name, where it comes from and its size).
- **Never** ask for, print or save the macOS account name or password, Wi-Fi names or passwords, serial numbers,
  MAC addresses or Bluetooth keys. Never open an OpenCore `config.plist` (it holds serial numbers).
- **Never** change the Surface's firmware (UEFI) settings, NVRAM or boot entries automatically.
- **Never** commit or share Apple's binaries. Only our own code goes to GitHub.
- **No fake labels:** report a feature as working only when it really works, with what was tested.
- Every change must be reversible: keep backups and say how to undo.
- The GitHub repository (`Dippy1234/blade-native27`) is public: push only after the owner has tested and says publish.

## 7. Looking into problems from the Surface (read only, safe)

Paste these into **Terminal** (Applications > Utilities > Terminal). None of them changes anything.

### 7.1 The start-up log

Our kernel writes its own log every 2 seconds while macOS runs:

```
tail -60 /private/var/db/blade-boot.log
```

### 7.2 Graphics

```
grep -E "blade-flip|blade-pointer|blade-gpu:|blade-metal|blade-screen|shown to the next" /private/var/db/blade-boot.log | tail -30
```

- `blade-gpu: service ready` and `blade-metal: offered to macOS`: the GPU driver runs.
- `blade-flip: ready, 3 pictures of 2400x1600`: smooth page flips are on. `not the screen it knows (...)`: off, with
  the register values that did not match.
- `blade-pointer: ready`: the hardware pointer is on.
- `from one shown to the next handed in: N times, avg X us`: how long WindowServer takes per picture (lower is better;
  8300 us is 120 frames a second).
- `blade-metal: the last try did not end in a shutdown, drawing in software`: the previous start ended with the power
  button, so this start draws without the GPU (a safety net). The next start after a normal Shut Down tries the GPU again.

```
system_profiler SPDisplaysDataType | grep -E "Chipset|Metal|Resolution"
```

### 7.3 Trackpad pressure

Click normally 3-4 times, then:

```
ioreg -l -w0 | grep -E '"(ForceMode|ForceThreshold|PressureLastClickPeak|PressureTouchPeak|ForceClicks)"'
```

`ForceThreshold` is the level a press must reach; `PressureTouchPeak` is a light touch; `PressureLastClickPeak` the last click.

### 7.4 Touch screen

```
ioreg -l -w0 -r -c SurfaceTHC | head -40
ioreg -l -w0 -r -c SurfacePointer | head -60
```

`Received` should grow while you touch the screen. Under `SurfacePointer` there should be an `IOHIDEventDriver`; if there
is none, one-finger touch has no driver.

### 7.5 Drivers and devices

```
kmutil showloaded --list-only 2>/dev/null | grep -v com.apple | head -30
ioreg -p IOService -w0 -l | grep -E '"IOPCIPrimaryMatch"|"IOName"' | head -80
```

### 7.6 Crashes

```
ls -lt /Library/Logs/DiagnosticReports | head -20
```

## 8. What Claude on the Surface can and cannot do

**Can:** run the read-only checks above, explain what they show, write a short report (for example
`~/Desktop/surface-report.md`), and read this repository from GitHub.

**Cannot (yet):** build the kernel or drivers. The build needs the Blade's Arch Linux tools and Apple's kernel kit
there. So the loop is:

1. On the Surface: Claude collects the facts and writes a report.
2. The owner brings the report to the Blade (GitHub, a photo, or a file).
3. On the Blade: Claude changes the code, builds, tests, and writes the stick.
4. On the Surface: start from the stick, or press **Start Without USB** in the installer to update the internal drive.

**Do not** on the Surface: write to `disk0s1` or `disk0s2` by hand, run `bless`, change NVRAM, delete
`/private/var/db/blade-*` files, or erase the stick.

## 9. Where things are on the Blade (build machine)

| What | Where |
|---|---|
| Project | `~/blade-native27` (branch `native`) |
| Day-by-day record with evidence | `STATUS.md` |
| Surface stick writer | `tools/surface_write.py` (`--write`, `--boot-only`; the stick holds the picker, macOS's and Recovery's loaders) |
| Start-up picker | `efi/picker.c`, pictures `tools/picker_art.py` |
| Surface installer (app, script, stick files) | `tools/surface_install.py`, `tools/surface_install27.sh`, `tools/surface_installer/main.m` |
| Surface drivers (owner's copies, with the click-level change) | `tools/surface_kexts.py` |
| GPU driver | `rootprobe/blade_gpu.inc`, `rootprobe/flip.inc`, `rootprobe/pointer.inc`, `tools/metal_bundle.py` |
| Build for the Surface's internal drive | `python3 tools/root_mount.py build/system-26B131-group-5moi1w0g/disk.img --laptop --launchd --desktop --surface --internal build/surface-install/result.txt` |
| Tests | `bash test.sh` |

## 10. Credits for the Surface drivers

- BigSurface (keyboard, trackpad, Surface Aggregator) by Xiashangning: https://github.com/Xiashangning/BigSurface
- VoodooInput and VoodooSerial, from the BigSurface bundle
- SurfaceTHC 0.5.0 (touch screen), the owner's own copy
- AirportItlwm / itlwm (Wi-Fi), OpenIntelWireless: https://github.com/OpenIntelWireless
