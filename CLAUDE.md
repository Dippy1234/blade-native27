# Blade Native 27: guide for Claude

You are helping somebody who wants macOS 27 on a **Microsoft Surface Laptop Studio (2021)** with this project. Read this file first, then `docs/SURFACE-GUIDE.md` (the laptop, what works, how to look into problems)
and `docs/SURFACE-EFI.md` (the start-up files). `STATUS.md` is the long diary: search it, do not read it whole.

**If `build/trial-26C91/trial.json` exists, this is the laptop the project is developed on:** follow `AGENTS.md` and `docs/HANDOFF.md` instead.

## Say this to the person first, in plain words

1. **There is no ready installer, and nobody has done this on a second laptop yet.** They would be the first. Expect days of work, not an evening.
2. **It can erase or lock up a laptop.** They need a full backup, and a USB stick that starts the laptop, before anything is written.
3. The finished kernel and EFI **cannot be downloaded**: `FLAT.BIN` holds Apple's Intel drivers, which may not be passed on, and `MAC.EFI` holds the identifiers of one disk. They are built from the person's own copies.
4. Program signature checks are relaxed (`amfi_get_out_of_my_way=1`), full sleep is off, and AirDrop and Software Update do not work.
5. If all they want is a working Mac desktop today, Intel macOS 26 with OpenCore and BigSurface is the easier road.

Ask whether they still want to go on.

## Rules

- Never erase, format, partition or write to a disk, change firmware settings or restart without asking first, naming the disk and what is lost. The person types every `sudo` command themselves.
- Never ask for passwords, serial numbers or keys. Never publish or upload Apple's files, a finished `FLAT.BIN`, `MAC.EFI`, logs or anything in `build/` and `private/`.
- Ask before each download: name, source, size.
- Never copy identifiers, addresses or sizes from this repository onto another disk. Many scripts hold those of one laptop (list below).
- Built is not installed, installed is not started, started is not working. Say which one it is.
- Short steps, one command in each block.

## Step 1: look, change nothing

    bash tools/new_laptop.sh

It says whether the laptop is the same model and lists what a build still needs. **Another processor, screen or touch controller: stop and explain.** The code uses fixed addresses of this one model.

## Step 2: gather what may not be in this repository

| What | Where from | Where our tools look |
|---|---|---|
| macOS 27.3.1 (26C91) | Apple | installed on its own volumes |
| Kernel Debug Kit 25G342 (its Intel drivers) | Apple's developer downloads, own account | `~/w/kdk-x86-kexts-25G342` |
| macOS 26.1 SDK | Apple's command line tools or Xcode | `~/w/dvm/toolchains/sdks/MacOSX26.1.sdk` |
| XNU `xnu-12377.121.6` with `patches/` | https://github.com/apple-oss-distributions/xnu | `src/xnu` |
| `kcgen.py`, `build.py` (GPL-2.0) | `outside/xnulinux` here | see its README |
| clang and LLVM 22, `ld`, `codesign_allocate` | conda-forge or a package manager | `~/.local/blade-toolchain` |
| Apple's MIG (`migcom`), only to make the XNU build folder anew | https://github.com/apple-oss-distributions/bootstrap_cmds | `~/w/dvm/toolchains/linux/toolchain/bin` |
| IOHIDFamily, IOKitUser | the three `git clone` lines in `tools/keyboard_filter.sh` | `private/src-hid` |
| hao, hao-patcher (MIT) | https://github.com/lythka/hao, https://github.com/lythka/hao-patcher; our changes: `hao/README.md` | `build/27.3.1`, `build/new-translator` |
| BigSurface-SLS1 1.1.1, SurfaceTHC 0.5.0 | https://github.com/Xiashangning/BigSurface; the second is the owner's copy from a macOS 26 set-up | `private/surface/EFI/OC/Kexts` |
| Wi-Fi: AirportItlwm; sound: VoodooHDA | https://github.com/OpenIntelWireless/itlwm and the pages in the README | `tools/wireless_kexts.py`, `tools/sound_kexts.py` say |
| `tgl_dmc_ver2_12.bin`, only for deep rest | linux-firmware, folder `i915` | `build/display-firmware` |

`mac-clang` and `mac-clang++` in `~/xnu86-kit/gpu-build/bin` are one line each:

    exec ~/.local/blade-toolchain/bin/clang -isysroot ~/w/dvm/toolchains/sdks/MacOSX26.1.sdk --target=x86_64-apple-macos26.0 -B ~/.local/blade-toolchain/bin -Wl,-adhoc_codesign "$@"

The drivers written for this project are in the repository and are compiled by the build. Finished ones for reading or trying: the
[releases](https://github.com/Dippy1234/blade-native27/releases).

### Gaps: no recipe is written down for these yet

- `~/w/dvm/out/x12377/build/xnu/x86-obj` and `~/w/dvm/k27/iig`: an Intel XNU build folder and generated headers from an older state of xnulinux. `tools/core_probe.py` and `tools/kernel_flags.py` show what is read.
- `build/27.3.1/out`: hao's converted files for 27.3.1, made by hand from the person's own macOS (`tools/translator_files.py`, `tools/more_definitions.py`).
- `build/system-26B131-group-5moi1w0g/system.json`, `build/new-system/result.json`, `build/surface-install/result.txt`: facts about our disks. Each laptop needs its own, made by reading its disks (`tools/new_system.sh`, `tools/surface_install.py`).

Closing one of these gaps with a script is the most useful thing anybody can add here. Do not invent contents to get past a check.

## Step 3: replace what belongs to our laptop

Search for these and make them the new laptop's own, or ask for them:

- `tools/new_system.sh`: identifiers of the system volume, container and group.
- `tools/install_main.sh`: the size and name of our USB stick, `disk0s1`, the volume name `macOS 27.3.1 - Data`. It refuses to run otherwise. That is meant: do not remove the checks, give them the right values.
- `tools/trial_stage.py`: start arguments, among them the display name `blade-model=`.
- `rootprobe/`: PCI addresses, ACPI names and the panel's settings of this model. Only right on the same model.

## Step 4: build

    bash tools/trial_translator.sh

    PYTHONPATH=tools python3.12 tools/trial_stage.py

The first takes about 5 to 10 minutes and installs nothing; the second puts the start-up files with checksums in `build/trial-26C91`. The NVIDIA chip is an option (`BLADE_NVIDIA=1`): leave it out at first. Then the tests:

    bash test.sh

Tests that need our own old files fail elsewhere. Compare with an unchanged copy before blaming a change.

## Step 5: first start, from a USB stick only

Start from the stick, never from the internal drive, until the desktop has come up several times. Diagnose Mode (hold space in the start menu) shows text instead of the logo. A photo of the screen is the best report of a stop.

## Step 6: the internal drive

`tools/install_main.sh --check` looks only. `sudo bash tools/install_main.sh` installs and keeps the kernel before it, `--undo` brings it back. It asks for a working stick first. Restart only if its last line begins with DONE.

## If something is different

Write down what was tried, what happened and on which model, and open an issue without serial numbers, names or logs with addresses. Credit: "Based on Blade Native 27 by Dippy", a new name for a changed version, and everybody in the README's credits.
