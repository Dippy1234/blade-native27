# Blade Native 27

A source-built Apple XNU kernel (xnu-12377, Intel) that starts macOS 27.2.1 (26B131) directly on a Razer Blade 15 Advanced
(RZ09-0409, i7-11800H): no Linux and no virtual machine underneath. It starts from an external USB SSD through the laptop's
own boot menu (F12); the internal disk and its Arch Linux are left alone.

What works on the Blade: desktop and login, keyboard, trackpad and USB mouse, Intel graphics through our own kernel driver
and Mesa (Metal and Metal 4 tests pass, desktop drawn by the GPU, hardware pointer at 240 Hz), Wi-Fi (WPA3), shut down.
Not yet: Bluetooth, enterprise (802.1X) Wi-Fi, full-speed window dragging. `STATUS.md` is the day-by-day record with the
evidence for each step; `DEVELOPMENT.md` explains how it is built.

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
- hao by lythka (running arm64e macOS programs on Intel; sandbox headers, MIT licence in `rootprobe/darwin27/MIT.txt`):
  https://github.com/lythka/hao
- metal2vulkan by steelbrain (Metal shaders translated to Vulkan): https://github.com/steelbrain/metal2vulkan
- Mesa (Intel "anv" Vulkan driver, built for macOS here): https://gitlab.freedesktop.org/mesa/mesa
- Linux kernel `xe` / DRM interface headers, Intel Corporation and others, MIT (`rootprobe/gpu/drm-uapi`):
  https://www.kernel.org
- UniXNU: https://github.com/UniXNU/UniXNU , https://github.com/UniXNU/AdrenoMetal and https://unixnu.com
- onepluspad-2pro-macos by yzddmr6 (ARM64 platform reference): https://github.com/yzddmr6/onepluspad-2pro-macos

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

Apple, macOS, Metal and XNU are trademarks of Apple Inc. Razer and Blade are trademarks of Razer Inc. This is an
independent research project, not affiliated with or endorsed by either.
