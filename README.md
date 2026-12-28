# Blade Native 27: macOS 27 on the Surface Laptop Studio and the Razer Blade 15

> **This is an experiment, not a finished product. It is not fully working on the Surface Laptop Studio yet.** It can crash and lose unsaved work, real sleep does not work,
> Software Update does not work, and Apple's program checks are relaxed. Keep a backup and a rescue USB stick, and do not use it as your only computer.
> Short list: [what works and what does not](#what-works-and-what-does-not). Another laptop: [read this first](#on-another-laptop).

A source-built Apple XNU kernel (xnu-12377, Intel) that starts macOS 27 (27.2.1 and 27.3.1) directly on the hardware: no
OpenCore, no Linux and no virtual machine underneath.


**Want this on your own Surface Laptop Studio?** Open this folder in Claude Code: it reads [`CLAUDE.md`](CLAUDE.md), a guide from the first check (`bash tools/new_laptop.sh`, only looks) to the first start.
There is no ready installer: the kernel holds Apple's drivers, which may not be passed on, so everybody builds it from their own macOS. Nobody has done it on a second laptop yet, and some steps
still have no recipe; the guide names them. Our own drivers are ready to download under [releases](https://github.com/Dippy1234/blade-native27/releases).

## What works and what does not

Surface Laptop Studio 2021 with macOS 27.3.1, as of 27 December 2026. One laptop, one tester.

| Works | Works in part | Does not work |
|---|---|---|
| Starts from the internal drive, no OpenCore, no virtual machine | Thunderbolt 4 dock: mouse, keyboard and two monitors; no refresh rate choice, its network and sound are not done | Real sleep: only the screen goes dark, the fan can keep running |
| Desktop drawn by the Intel chip, 120 Hz screen | Turning a monitor: 180 degrees works but glitches; 90 and 270 not confirmed | AirDrop |
| Wi-Fi, speakers, microphone, camera | Metal 4: no ray tracing on the Intel chip | Software Update |
| Keyboard, trackpad, touch screen | ARM-only programs: many run through a translator (Rhino 9 opens but can freeze while drawing); ARM-only .pkg installers were refused (a fix is in, not tried yet) | Shortcuts (a change is in, not confirmed) |
| Battery status, brightness, light sensor, fan control | NVIDIA RTX 3050 Ti for chosen programs; Cyberpunk 2077 is not playable | Play/pause key |
| YouTube up to 4K on the graphics chip in Safari | NTFS drives open read-only; FAT and exFAT sticks not confirmed | HEVC and AV1 video on the chip |
| Preview, Maps, Photo Booth | Bluetooth works; not every device is tested | Cmd-Shift-5; Messages' helper crashes when Messages opens |

Crashes still happen: on 24 December the laptop stopped several times, some of them without a known cause, and once more on 27 December.

## On another laptop

This is made for two exact laptops: the Surface Laptop Studio 2021 and the Razer Blade 15 Advanced 2021. The kernel, drivers and tables name their chips, so **it will not start as it is on another model.**

You can use it as a starting point. Give [Claude Code](https://claude.com/claude-code) or another coding assistant the link to this page, tell it your exact laptop model, and ask it to read this page, `docs/HANDOFF.md`
and `DEVELOPMENT.md` first. Ask for a plan and a list of what your hardware needs before anything is built. Expect weeks of work, many failed starts, and parts that never work.

Before you try: back up everything, use an **external** drive, have a rescue USB stick, and do not let any tool write to a disk you did not name yourself. The scripts here know our two laptops' disks, not yours.
You bring your own macOS from Apple; nothing of Apple's is in this repository. Apple's licence allows macOS on Apple computers only, so check what that means for you.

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
Not yet on 27.2.1 (27.3.1 below has more): screen brightness, Bluetooth, full speed, USB sticks inside
macOS 27 (FAT does not mount yet; Recovery reads them), Recovery on the internal drive, Software Update.

**macOS 27.3.1 (26C91), on the internal drive since 22 December 2026.** Apple's system volume is not patched and the Surface starts it without
a stick. Its programs are for Apple silicon only; a translator inside the kernel (made with [hao](https://github.com/lythka/hao)) runs them, and
any other ARM program too. Working there: desktop, menu bar, Wi-Fi, sound, microphone, touch, and:

- **Battery status**: percentage, charging, time left (our BladeBattery driver, which only reads from the Surface's controller).
- **Video on the graphics chip in Safari**: H.264 and VP9, YouTube at 1080p.
- **Maps**: the kernel carries out the misaligned SSE instructions in Apple's map code that Intel chips refuse. Find My, Weather and
  Journal crashed at the same place; they were not confirmed one by one.
- **Camera** in QuickTime Player and Photo Booth (our BladeCamera driver tells macOS which camera it is).
- **Screen sleep and the lid** (since 23 December): the screen goes dark by itself or when the lid closes, and a key or opening the lid brings it back (our kernel,
  `rootprobe/backlight.inc`, and our BladeLid driver). The laptop itself stays awake.
- **Preview keeps its pictures** (23 December): the kernel misread every decimal number a program handed over in a list (`rootprobe/whole_number.h`). Large HDR photos are still slow (about 10 s).
- **macOS 27's new system calls** `pipe2`, `dup3` and `getumask` (`rootprobe/darwin27/new_calls.inc`): `curl` and everything built on its library died without them.
- **Screen brightness**: the slider, and automatic brightness from the Surface's light sensor (our BladeLight driver; a dim room reads as 0).
- **Touch on the Dock** too: the touch driver now says that a contact is a finger; the Dock ignores anything else.
- Screen sizes 1200x800, 1600x1067 and 2400x1600 at 120 Hz. 1600x1067 is smooth since 23 December.
- **Bluetooth** (23 December): the Surface's Intel chip, with a small driver of ours (BladeBluetooth) and changes to Apple's Bluetooth program in memory,
  both after Eric-BlueToolFixup. Confirmed by the owner; which kinds of devices work, and headphone sound, is not recorded yet.
- **Fan** (23 December): our BladeFan driver tells the Surface's controller which mode to use for the processor's temperature. Measured: about
  7,900 turns a minute in the strongest mode, about 4,400 in the normal one.
- The window server's load is about halved; memory use of the graphics driver is halved.

Known faults on 27.3.1: Shortcuts does not start, Spotlight's helpers crash (see above), the play/pause key does nothing, a media helper keeps about one
core busy. Full sleep is switched off, so an empty battery simply turns the laptop off, and it still takes a good deal of power while doing nothing: about 13 W, or 11.5 W with deeper rest for the processor (`debug.blade_idle`) and sleep for the graphics part (`debug.blade_gpu_rest`), both on by themselves since 23 December. (An earlier version of this page said 24 W; that was a fault in our measuring script.) The black band that sometimes crossed the screen has not been seen since a change of one cache setting on 23 December; that is a few hours' experience, not a proof. Not yet: AirDrop, HEVC and AV1 video, WebGL,
Software Update. Program signature checks (AMFI) are relaxed, so open only programs you trust.

**The NVIDIA chip (RTX 3050 Ti Laptop) runs programs** (24 December): it starts by itself, draws with Metal for the programs you choose, and its power is cut when none of them
is open. The screen belongs to the Intel chip. How it works, what was found and what is not tested: **`docs/NVIDIA.md`**. It is an option of the build (`BLADE_NVIDIA=1`).

**Also new on 24 December**: our own build of the ARM translator (Rhino 9 runs; ARM-only .pkg installers are still refused), Bambu Studio (Intel, OpenGL), a start with Apple's logo (text only in
Diagnose Mode: hold space at power-on), an Intel build of Apple's keyboard filter for key repeat, Caps Lock and Print Screen (installed; not confirmed key by key), and Wi-Fi at 847 Mbit/s instead of 70 (one setting).

**Later on 24 December**:

- **Thunderbolt 4 dock** (`thunder/`): the firmware makes the connection, our BladeThunder driver lights up to two monitors, and they are real screens for macOS (`metal/kext/BladeOutside.cpp`).
  Seen: 2560x1440 at 60 Hz and 3440x1440 at up to 100 Hz. macOS's pictures are shown on them without being copied first.
- **Touch with monitors attached**: macOS gives the built-in screen another identity then; the touch driver now follows it.
- **A smoother desktop** (`translator/`): our own build of the Metal translator, in which opening a drawing step does not wait for the one before.
- **NTFS drives** open read-only (`rootprobe/darwin27/lifs.inc`): macOS 27.3.1's file system service and the Intel driver of macOS 26 speak slightly different versions of one language; the kernel translates.
- **Blade Monitor** (`apps/blade-monitor/`): processor, memory, both graphics chips, heat and fan in the menu bar.
- **Spotlight** (`spotlight/`, `rootprobe/darwin27/spotlight_env.inc`): Apple's Intel Spotlight calls a method that no Intel library of 27.3.1 has. We add it to these two programs. Built, not confirmed.

**27 December 2026**, running on the laptop:

- **From power-on to the login screen in 16.6 seconds**, 12.1 of them in the laptop's own firmware and our loader.
- **ARM programs open much faster** and are translated ahead of time: `hao/README.md`.
- **Automatic processor speed** (`rootprobe/darwin27/speed_auto.h`): 3.3 GHz in everyday use, 3.8 GHz when two or more cores stay busy, back when it is calm or hot. In a short test 3.3 GHz took 26 W against 37 W, and 18 % longer.
- YouTube 4K (VP9) in Safari on the graphics chip (`video/plugin/Safari4K.m`).

**Also 27 December, in the kernel that runs since the evening** (first minutes only; long use is still to come):

- **ARM programs of other makers**: about 1,100 public macOS functions were called wrongly, because hao's lists hold what Apple's own programs use. `tools/c_shapes` reads the shapes out of the SDK. Programs that are not Apple's are told they run on ARM.
- **Cmd-Shift-5** (the screenshot tool no longer crashes at its start, but the shortcut still does not work for the owner) and about 3,000 more places in 533 programs: a wrong answer to "where does this function put its result" (`tests/x8_rule.py`).
- **Programs that just vanished**: with the boot setting `amfi_get_out_of_my_way=1` macOS counts every program as Apple's own and ends it for small mistakes that other programs are allowed on a Mac (`tests/other_programs.c`). The kernel now looks for Apple's own mark: before, 4 of 18 harmless things were deadly, now none.
- **Chess and everything with Apple's image library** lost 12 seconds at the start through a repair of ours for old games (`metal/old_copy.h`); 0.15 seconds in a test now, and Chess opens in 2 seconds and rests.
- **Less work for the window server's main thread** (`translator/`).

**28 December 2026**, running on the laptop:

- **Deep rest in the dark** (`rootprobe/screen_dark.inc`, `screen_deep.inc`, `screen_off.inc`): when the screen has been dark for 20 seconds (5 with the lid closed) it is switched off
  completely and the chip rests deeper. 12 to 7 W by the laptop's own counter while the screen is dark; with the lid closed, 78 minutes took about 5.3 W from the battery. It is not a real
  sleep: that is about 11 % of the (worn) battery in an hour. The deepest rest (C10) is not reached. It needs Intel's display firmware `tgl_dmc_ver2_12.bin` (linux-firmware, not included).
- **A closed lid is quiet**: the fan stops about half a minute after it, and moving screen savers pause while the screen is off.
- **Trackpad scrolling** (`keyboard/scroll_filter.cpp`): macOS 27's filter for it is ARM code only; without it scrolling was about ten times too fast and the setting did nothing. Now both are right.
  The setting for the pointer's speed probably still does nothing.

All findings, day by day, with what went wrong: `STATUS.md`.

**The model name** programs see is the laptop's own: `SurfaceLaptopStudio1964,1` (1964 is Microsoft's model number; macOS wants the form "letters digits,digits"), by the start argument
`blade-model=`. Without it macOS makes "MSFT0,2" from the firmware. Seen in `hw.model` on 24 December.

**AirDrop does not work yet.** The newer Intel Wi-Fi driver starts, Wi-Fi works with it, Apple's direct link (AWDL) is up and data from an iPhone arrives, but
the phone does not show the laptop. It is an option of the build and off by default. What is known: `STATUS.md`, 23 December.

The Surface's start-up files, how to make and save them: **`docs/SURFACE-EFI.md`**. Working on it from the Surface itself (with Claude Code): **`docs/SURFACE-GUIDE.md`**. Handing the work to another AI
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

## Licence

Made by [Dippy](https://github.com/Dippy1234). You may use, copy, change and share the parts written for this project, under these rules:
- **Give credit:** show "Based on Blade Native 27 by Dippy" with a link to this page.
- **Use a new name:** a changed version needs its own name. Don't call it Blade Native.
- **Say you changed it.**

The full text is in [LICENSE](LICENSE). Files and patches that come from other projects, or that name their own licence (GPL, LGPL, MIT), stay under that licence,
and the people listed below keep their credit.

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
- Linux's Surface platform profile and fan drivers, Maximilian Luz, Ivor Wanders and the linux-surface contributors (the controller's performance modes and
  the question for the fan's speed, used by `battery/kext/BladeFan.cpp`): https://github.com/linux-surface/linux-surface and https://www.kernel.org
- Eric-BlueToolFixup by Ersiter (GPL-2.0, `bluetooth/kext/LICENSE`): the places in Apple's Bluetooth program that Intel chips need changed, found with its
  patterns, and `bluetooth/kext/BtdAdvAddress.hpp`, copied unchanged: https://github.com/Ersiter/Eric-BlueToolFixup
- and the work it stands on: BlueToolFixup / BrcmPatchRAM by Acidanthera and Dhinak G (https://github.com/acidanthera/BrcmPatchRAM), BTLEAdvFixup,
  crazyhulk (https://github.com/crazyhulk), ForbiddenItlwm by retropineaple (https://github.com/retropineaple/ForbiddenItlwm),
  IntelBTUnified by laguillo (the compressed pages problem; https://github.com/laguillo/IntelBTUnified)
- OpenIntelWireless's IntelBluetoothFirmware and IntelBTPatcher (firmware, and the idea of correcting a command on its way to the chip):
  https://github.com/OpenIntelWireless/IntelBluetoothFirmware
- Linux's i915 again for the sleep of the graphics part (`rootprobe/gpu_rest.inc` follows the order and numbers of `intel_rc6.c` and `intel_uncore.c`), MIT, Intel Corporation:
  https://www.kernel.org
- Linux's Thunderbolt driver (`thunder/kext/BladeThunder.cpp`, `thunder_state.h`; GPL-2.0) and i915 (switching the monitors on, MIT), Intel Corporation and the Linux contributors:
  https://www.kernel.org
- NullMoth NVIDIA Driver for macOS (GPL-3.0; not included, compiled by `tools/nvidia_core.py` with small changes made at build time): https://github.com/nullmoth/nvidia-macos-driver
- NVIDIA open GPU kernel modules 620.70.06 (MIT and GPL-2.0; not included): https://github.com/NVIDIA/open-gpu-kernel-modules
- The same NullMoth project's Metal driver and its shader translator, a fork of metal2vulkan (GPL-3.0 and LGPL-3.0; not included). Our changes to them are in `nullmoth/`, under
  the licences named in each file
- Mesa's NVK (Vulkan for NVIDIA chips), built with NullMoth's patches: https://gitlab.freedesktop.org/mesa/mesa
- hao-patcher by lythka (MIT; not included, our changes are in `hao/`): https://github.com/lythka/hao-patcher
- Apple's IOHIDFamily source (the keyboard filter and the scrolling curves; not included): https://github.com/apple-oss-distributions/IOHIDFamily
- Written with Claude Code; second opinions and some drafts by OpenAI's Codex and Google's Gemini (named where a file began as such a draft)
- Linux's `intel_idle` (the rest states of Tiger Lake and when each is worth it, `rootprobe/deep_idle.h`) and i915 (the order for switching a panel's light off and on,
  and the cache table that led to the black band's likely cause), Intel Corporation and the Linux contributors: https://www.kernel.org
- For the deep rest in the dark: Linux's i915 (display firmware, power wells, switching a panel off and on; MIT, Intel Corporation) and its power controller driver `intel_pmc_core`
  (GPL-2.0), https://www.kernel.org; quo's ithc-linux (the touch controller): https://github.com/quo/ithc-linux
- Linux's Surface drivers `surface_aggregator` and `surface_platform_profile` (the fan's modes, the notice that the display is off; GPL-2.0), Maximilian Luz and the linux-surface project:
  https://github.com/linux-surface
- Mesa's Intel driver (the same cache settings seen from the other side), MIT: https://gitlab.freedesktop.org/mesa/mesa
- For AirDrop: Eric-AirportItlwm by Ersiter, source of 21 December (GPL-2.0; compiled by `tools/airportitlwm_build.py`, not included), which stands on itlwm by
  zxystd / OpenIntelWireless, laobamac's itlwm (https://github.com/laobamac/itlwm), OpenBSD's drivers by Stefan Sperling and others, ForbiddenItlwm and
  OWL by seemoo-lab (the open AWDL; https://github.com/seemoo-lab/owl); its README names everyone
- SimpleBCM by laobamac (how the missing AirDrop plug-in can be given to macOS 27; the plug-in is Apple's and is not included):
  https://github.com/laobamac/SimpleBCM
- MacKernelSDK by Acidanthera (headers for building kernel drivers; not included): https://github.com/acidanthera/MacKernelSDK
- Linux kernel `xe` / DRM interface headers, Intel Corporation and others, MIT (`rootprobe/gpu/drm-uapi`):
  https://www.kernel.org
- UniXNU: https://github.com/UniXNU/UniXNU , https://github.com/UniXNU/AdrenoMetal and https://unixnu.com
- onepluspad-2pro-macos by yzddmr6 (ARM64 platform reference): https://github.com/yzddmr6/onepluspad-2pro-macos

**Drivers loaded on the Surface (not included here; the owner's own copies)**
- BigSurface by Xiashangning (keyboard, trackpad, Surface Aggregator; with VoodooSerial and VoodooInput):
  https://github.com/Xiashangning/BigSurface . The build lowers its click-pressure levels in a copy; the original is untouched.
- SurfaceTHC 0.5.0 (touch screen)
- Eric-AirportItlwm by Ersiter, the Fix31 build (Wi-Fi): https://github.com/Ersiter/Eric-AirportItlwm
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
