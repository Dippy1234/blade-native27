# Blade Native 27: macOS 27 on the Surface Laptop Studio and the Razer Blade 15

A source-built Apple XNU kernel (xnu-12377, Intel) that starts macOS 27 (27.2.1 and 27.3.1) directly on the hardware: no
OpenCore, no Linux and no virtual machine underneath.

## Surface Laptop Studio (2021): macOS 27

Microsoft Surface Laptop Studio, i7-11370H, Intel Iris Xe (8086:9A49), 2 TB NVMe, Intel AX200.

- **One USB stick** holds everything: our loader and kernel, Apple's own macOS 26 Recovery, and macOS 27. Recovery gets
  an extra button, **Install macOS 27**, which opens a window: type ERASE and macOS 27 is copied onto the internal drive
  and every byte is checked. No Terminal needed.
- **Start Without USB** (in the same window) copies the start-up picker, loader and kernel onto the Surface's own EFI
  partition: **the Surface starts macOS 27 by itself, no stick** (confirmed 21 December 2026). **Use the Whole Drive**
  does the same and grows macOS to the whole 2 TB.
- **A start-up picker like a Mac's**: hold Option (Alt) while starting for Macintosh HD, Options (Recovery, from the
  stick), Shut Down and Restart; keys, touch or trackpad. Our own drawings.

What works on the Surface (tested 21 and 22 December 2026): starting without the stick, the start-up picker, the whole 2 TB,
Apple's Recovery from the stick, install to the internal drive,
login and desktop, keyboard and trackpad (BigSurface), Wi-Fi, **graphics acceleration** (our own kernel driver for the
Iris Xe with Mesa: Metal), the touch screen as a real touch screen (our BladeTouch driver, one finger and more), **speakers and the built-in
microphone** (Realtek ALC274 through VoodooHDA), a USB menu with a safe copy of the kernel, shut down and restart.
System Information shows Metal 4, but it is not complete: no ray tracing and no machine learning encoder.
Known faults: at display sizes larger than the panel WindowServer uses a lot of processor time (dragging a window: 337 % of a core at 1680x1120,
47 % at 1200x800, so use 1200x800 for now). It also stops now and then, probably out of graphics memory (back to the login screen).
Not tested: headphones and the headset microphone.
Not yet: screen brightness, Bluetooth, full speed (the desktop still feels slow), USB sticks inside
macOS 27 (FAT does not mount yet; Recovery reads them), Recovery on the internal drive, Software Update.

**macOS 27.3.1 (26C91), on the internal drive since 22 December 2026.** Apple's system volume is not patched and the Surface starts it without
a stick. Its programs are for Apple silicon only; a translator inside the kernel (made with [hao](https://github.com/lythka/hao)) runs them, and
any other ARM program too. Working there: desktop, menu bar, Wi-Fi, sound, microphone, touch, and:

- **Battery status**: percentage, charging, time left (our BladeBattery driver, which only reads from the Surface's controller).
- **Video on the graphics chip in Safari**: H.264 and VP9, YouTube at 1080p.
- **Maps**: the kernel carries out the misaligned SSE instructions in Apple's map code that Intel chips refuse. Find My, Weather and
  Journal crashed at the same place; they were not confirmed one by one.
- **Camera** in QuickTime Player and Photo Booth (our BladeCamera driver tells macOS which camera it is).
- **Screen brightness**: the slider, and automatic brightness from the Surface's light sensor (our BladeLight driver; a dim room reads as 0).
- **Touch on the Dock** too: the touch driver now says that a contact is a finger; the Dock ignores anything else.
- Screen sizes 1200x800, 1600x1067 and 2400x1600 at 120 Hz; 1600x1067 costs a lot of processor time, so use 1200x800.
- The window server's load is about halved; memory use of the graphics driver is halved.

Known faults on 27.3.1: Shortcuts does not start, Spotlight's helpers crash, the play/pause key does nothing, a media helper keeps about one
core busy. Sleep is switched off, so an empty battery simply turns the laptop off. Parts of windows sometimes turn black (cause unknown). Not yet: Bluetooth, HEVC and AV1 video, WebGL,
Software Update. Program signature checks (AMFI) are relaxed, so open only programs you trust.

Working on it from the Surface itself (with Claude Code): **`docs/SURFACE-GUIDE.md`**. Handing the work to another AI
assistant: **`docs/HANDOFF.md`** (state, rules, next steps).

## Razer Blade 15 Advanced (2021)

The project began on a Razer Blade 15 Advanced (RZ09-0409, i7-11800H), which is also the build machine. There it starts
from an external USB SSD through the laptop's own boot menu (F12); the internal disk and its Arch Linux are left alone.

What works on the Blade: desktop and login, keyboard, trackpad and USB mouse, Intel graphics through our own kernel driver
and Mesa (Metal and Metal 4 tests pass, desktop drawn by the GPU, hardware pointer at 240 Hz), Wi-Fi (WPA3), shut down.
Not yet: Bluetooth, enterprise (802.1X) Wi-Fi, full-speed window dragging.

`STATUS.md` is the day-by-day record with the evidence for each step; `DEVELOPMENT.md` explains how it is built.

## What is in this repository and what is not

Only our own code, patches, tools, tests and notes. Apple's binaries (kernel collection, kernel extensions, macOS system
files), third-party driver binaries, boot logs and anything private stay on the build machine (`build/`, `private/` and
`src/` are not part of the repository). Nothing here redistributes Apple software.

## Credits

This work stands on other people's projects and documentation. Thank you to all of them.

**Apple open source**
- XNU kernel source: https://github.com/apple-oss-distributions/xnu
- libdispatch: https://github.com/apple-oss-distributions/libdispatch
- LZFSE / LZVN decoder: https://github.com/lzfse/lzfse

**Projects this one builds on or learned from**
- xnulinux by AFK-surf (XNU on Linux, the hosted Mac this project grew out of; its patches, XnuCpuMetal display and
  accelerator kexts and recipes): https://github.com/AFK-surf/xnulinux
- hao by lythka (running arm64e macOS programs on Intel; sandbox headers, MIT licence in `rootprobe/darwin27/MIT.txt`; the misaligned SSE repair, `rootprobe/sse/LICENSE`):
  https://github.com/lythka/hao
- metal2vulkan by steelbrain (Metal shaders translated to Vulkan): https://github.com/steelbrain/metal2vulkan
- Mesa (Intel "anv" Vulkan driver, built for macOS here): https://gitlab.freedesktop.org/mesa/mesa
- Linux's Surface battery driver by Maximilian Luz (the controller's battery commands and their layout): https://github.com/linux-surface/linux-surface
- Linux kernel `xe` / DRM interface headers, Intel Corporation and others, MIT (`rootprobe/gpu/drm-uapi`):
  https://www.kernel.org
- UniXNU: https://github.com/UniXNU/UniXNU , https://github.com/UniXNU/AdrenoMetal and https://unixnu.com
- onepluspad-2pro-macos by yzddmr6 (ARM64 platform reference): https://github.com/yzddmr6/onepluspad-2pro-macos

**Drivers loaded on the Surface (not included here; the owner's own copies)**
- BigSurface by Xiashangning (keyboard, trackpad, Surface Aggregator; with VoodooSerial and VoodooInput):
  https://github.com/Xiashangning/BigSurface . The build lowers its click-pressure levels in a copy; the original is untouched.
- SurfaceTHC 0.5.0 (touch screen)
- VoodooHDA 3.6.8, CloverHackyColor's version (sound; BSD-2-Clause), built from its source with the changes in `tools/sound_kexts.py`:
  https://github.com/CloverHackyColor/VoodooHDA
- Looked at and not used: TGLDmic by labrouss (microphones on Intel's audio DSP): https://github.com/labrouss/TGLDmic

**Drivers loaded on the Blade (not included here; the owner's own copies)**
- Eric-AirportItlwm by Ersiter (Intel Wi-Fi for macOS 26/27, the Fix31 build): https://github.com/Ersiter/Eric-AirportItlwm
- OpenIntelWireless itlwm / AirportItlwm and IntelBluetoothFirmware: https://github.com/OpenIntelWireless
- VoodooI2C (trackpad): https://github.com/VoodooI2C/VoodooI2C
- OpenCore and the acidanthera kexts, from the owner's earlier OpenCore setup: https://github.com/acidanthera

**Specifications and documentation**
- UEFI Forum specifications (UEFI 2.8, 2.9, 2.10 and PI): https://uefi.org/specifications
- TianoCore EDK II / OVMF: https://github.com/tianocore/edk2
- Intel 64 and IA-32 Software Developer's Manuals: https://www.intel.com/sdm
- QEMU documentation: https://www.qemu.org/docs/master

Apple, macOS, Metal and XNU are trademarks of Apple Inc. Razer and Blade are trademarks of Razer Inc. Microsoft and Surface are trademarks of Microsoft Corporation. This is an
independent research project, not affiliated with or endorsed by any of them.
