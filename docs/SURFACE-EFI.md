# The Surface's start-up files (its EFI)

What the Surface Laptop Studio (2021, i7-11370H) needs on its EFI partition to start macOS 27.3.1 with this project:

| File | What it is | Made by |
|---|---|---|
| `EFI/BOOT/BOOTX64.EFI` | the first program the firmware starts: the menu | `efi/picker.c`, `tools/picker_draw.m` |
| `EFI/BLADE27/MAC.EFI` | the loader | `efi/`, `tools/root_mount.py` |
| `EFI/BLADE27/FLAT.BIN` | the kernel with all drivers in one file (about 120 MB) | `tools/trial_translator.sh`, then `tools/trial_stage.py` |

There is no OpenCore and no `config.plist`. All settings are built in.

## Why the finished files are not here

- `FLAT.BIN` contains Apple's Intel drivers. They may not be passed on, so each person builds it from their own copy of Apple's Kernel Debug Kit.
- `MAC.EFI` knows the disk and the macOS installation it was made for. On another laptop, or after a new installation, it finds nothing.

So a ready EFI folder from someone else would not start your laptop even if it could be offered.

## What can be downloaded: our own drivers

[Surface Laptop Studio kexts, 28 December 2026](https://github.com/Dippy1234/blade-native27/releases/tag/surface-kexts-20261228), GPL-2.0, made from this source with `tools/pack_kexts.py`:

- BladeBattery (battery and fan) and BladeLight (light sensor) need BigSurface. They may work with Intel macOS 26 under OpenCore; **nobody has tried that**.
- BladeCamera, BladeLid, BladeTouch, BladeBluetooth and BladeThunder (the dock) do nothing useful without this project's kernel.

They were tried on one laptop only. Have a start-up USB stick ready and add one at a time.

## Making them

1. Get the outside files listed in the README ("What is in this repository and what is not") and set up the tools as in `docs/SURFACE-GUIDE.md`.
2. `bash tools/trial_translator.sh` builds the kernel.
3. `PYTHONPATH=tools python3.12 tools/trial_stage.py` puts the loader and the kernel in `build/trial-26C91` with their checksums.
4. `sudo bash tools/install_main.sh` installs them and keeps the kernel that was there. `--undo` puts it back. It asks for a start-up stick first, so that
   there is always a second way to start.

## Saving them

- `sudo bash tools/save_efi.sh` copies the whole EFI partition and makes a clean folder with only the three files above in `~/Surface-EFI`, with checksums.
  The partition is opened for reading only. Keep the result to yourself, for the reasons above.
- `sudo bash tools/backup_efi.sh` makes the USB stick start the laptop's present kernel.
