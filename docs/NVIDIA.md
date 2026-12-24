# The NVIDIA chip on the Surface Laptop Studio (RTX 3050 Ti Laptop, GA107) under macOS 27.3.1

State of 24 December 2026, tested on one laptop. The day-by-day record is in `STATUS.md`. Neither NVIDIA's firmware nor NullMoth's sources are in this repository.

## How it fits together
- **Kernel driver**: NullMoth's NVRM, built from NVIDIA's open kernel modules by `tools/nvidia_core.py`, which makes our changes in a private copy, and linked into our kernel (`BLADE_NVIDIA=1`).
- **Metal**: NullMoth's Metal driver on Mesa's NVK, built by `tools/nullmoth_metal.sh`, for chosen programs only. Everything else uses the Intel chip.
- **Choosing the programs**: Blade Select (`apps/blade-select`), a small application with two lists.
- **Power**: the chip is switched off when no program uses it. `tools/nvidia_power.sh` shows its state, `tools/nvidia_power_log.sh` (sudo) saves the driver's messages.

## What works
- The chip starts by itself; Geekbench 7's graphics test runs on it.
- Switching off after 60 idle seconds and on again for the next program: seen on the hardware, one full cycle. Driver asleep in about 3.9 s; on again in about 1.3 s.

## Switching the power off: three findings that may help on other laptops
The driver has an opt-in for this: `nvrtd3=1` and `nvrtd3res=<ACPI path of the chip's power resource>`; here the path is `\_SB.PC00.RP09.PRPD`.
1. **Apple's ACPI layer refuses the path.** `AppleACPIPlatformExpert::evaluateObject` answers "bad argument" (0xE00002C2) to every name longer than 4 letters, so `_OFF` never reached the firmware.
   What lies behind it takes full paths. We raise the limit in our kernel's own copy (`acpi_paths` in `tools/collection_probe.py`).
2. **Nobody gives the chip its PCI settings back.** After a sleep of the whole system macOS does; after a power cut while it runs it does not. We keep them before `_OFF` and put them back after `_ON`.
3. **The chip needs time after `_ON`.** It answers on the bus at once, but the size of its memory window (BAR1) is 256 MB again, and setting it to 4 GB straight away is ignored; the driver then gave the
   chip up as lost. Waiting for the end of the chip's own start-up program (low byte of 0x118234 = 0xFF, readable when bit 0 of 0x118128 is set; about 310 ms here) cures it: right at the first try.

Our changes for 2 and 3 are in `careful()` in `tools/nvidia_core.py`.

## Not done or not tested
- After a restart the chip stays on until a program has used it once.
- The saving in watts, many cycles in a row, and closing the lid with the chip off.
- The idle time is now 10 s instead of 60. That kernel runs and the owner reports it working; the switch-off itself is not yet confirmed in the log.
- Cyberpunk 2077 shows its menu, but no game starts from it.
- Apple's machine learning on this chip: 56 of our checks right, 4 wrong.
