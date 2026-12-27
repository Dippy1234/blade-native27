# ARM apps on Intel, faster: our changes to hao

macOS 27 has programs that exist only for Apple's own (ARM) chips. [hao](https://github.com/lythka/hao) by lythka (MIT) translates them so that they run on an Intel chip.
This folder has our changes to its `runtime`. They make big apps start faster and let more of them run. It is an addition to hao, not a replacement: all of hao's work is lythka's.
Our changes are under the same licence (MIT).

## What is different

- **Programs that write their own ARM code while they run** (JavaScript in Electron apps, .NET) work.
- **Apps are translated ahead of time as a whole**, and the finished code is used directly from the file. One block that cannot be prepared no longer spoils the whole file.
- **Finding translated code takes about 3 steps instead of over 1,000** in very big programs (`thash`; a simulation of a program with 218 parts and 3 million blocks).
- Many vector instructions, CRC32, SHA-256 and JavaScript's number rounding are translated directly; before, each was worked out step by step.
- Shorter code for comparisons, branches and memory access.
- The signature check of a big app uses several cores: 200 MB in about 50 ms with SHA instructions, about 215 ms on Intel chips without them, instead of about 630 ms.
- A program file is used through a view that keeps its bytes instead of a copy: about 200 MB less memory for each process of an Electron app.
- Direct branches in code a program writes while it runs are joined. Memory errors in such code are reported at the right instruction; before, every WebAssembly access outside its memory ended the app.
- **Functions no program of Apple's uses** (`tables/`, made by `tools/c_shapes/run.sh` and `tools/c_tables.py`): 201 that take or return structures by value, 825 with 1- or 2-byte results, 24 with packed arguments, 27 with a variable number, 69 with a va_list. Callbacks that get a `CMTime` or a MIDI message by value work too.
- **An ARM closure that takes the address of its result in x8** is recognised in 3,173 more functions of 533 programs: a move into vector register v8 passed for one of x8, and beginnings of functions the compiler shares were not followed. The screenshot tool of macOS 27.3.1 crashed at every start. Checked against LLVM (`tests/x8_rule.py`).
- Addresses with a mark in the top byte, C++ types in several files, a program's own `operator new`, and unknown instructions delivered to the program's own handler.
- Programs that are not Apple's are told they run on arm64 (`uname`, `hw.machine`, `hw.optional.arm64`); model and brand stay the computer's own.
- Mended: threads made with all signals blocked, Chromium's memory zones, Go programs that shared one file name, a jump to address 0, and faults two reviews found.

## Measured

Surface Laptop Studio, i7-11370H, macOS 27.3.1. Antigravity (an Electron app of about 200 MB), second start, until its window is there. The app's own sandbox was off in this test:

| | window | processor time |
|---|---|---|
| hao with our first changes (December 22) | 31.6 s | 94 s |
| now | 4.8 s | about 11 s |

These times move by about half a second with what else runs. A tiny ARM program needs 18 ms of processor time (before: 21 ms; an Intel program: about 4 ms).

## Build it

You need an Intel Mac or our kernel, Python 3.12 and a clang with the macOS SDK.

```bash
git clone https://github.com/lythka/hao && git -C hao checkout 63b057b
cp -R hao/runtime hao/runtime-new
python3 blade-native27/hao/generated_code.py hao/runtime hao/runtime-new
cd blade-native27 && HAO_SRC=../hao/runtime-new python3 tools/hao_build.py ../hao/out
```

`out` then has `libhao.dylib`, `libhao_identity.dylib` and `hao`. `HAO_CC` names another compiler. `HAO_EXTRA` adds options.
`generated_code.py` stops if hao's source is not exactly the version above, so nothing is changed by guessing.

## Which chips

- Built and used on: Intel 11th generation (Tiger Lake).
- Older chips: the translator can pretend that the newer instructions are missing (`HAO_CPU_FEATURES=baseline`). Our test programs give the same results that way. **Nobody has tried it on a real older chip yet.**
- Files prepared on one chip are not used on another. For older chips prepare them with `hao --aot --cpu=baseline`.

## Tests

`tests/test_new_translator.py` and the `tests/arm_*` programs it builds. `tools/arm_compare.sh` compares fast translation with the exact mode, `tools/arm_tools.py` macOS's own command line tools as ARM and as Intel, `tools/app_sweep.py` opens apps and says which live.

`tests/test_translator_speed.py`. `arm_rewrite.c` writes over its own code 89,000 times in three threads. `frozen_view.c` changes a file after it was opened. `arm_lanes.c` (307 vector instructions) and `arm_branches.c` (1,117 comparisons, branches, memory accesses and atomics) run with random and extreme values,
once translated and once in hao's exact mode (`HAO_INTERP=1`). Both must print the same.

## Does not work, or not known

- Apps with their own kernel or driver parts, and apps that ask for an Apple chip by name.
- Rhino 9 and Antigravity are the only big ARM-only apps we have really used; Rhino can freeze while drawing. The ARM halves of Affinity, Bambu Studio, Geekbench 7, uBlock Origin Lite and Proton Pass open and stay open; no work was done in them.
- ARM libraries inserted with `DYLD_INSERT_LIBRARIES`, and SVE, SME, SM3 and SM4 instructions.
- Shortcuts and Spotlight's helpers of macOS 27 still have faults of their own.

## Thanks

lythka for hao. Reviews of these changes were written by OpenAI's Codex and Google's Antigravity; what we took from them is in `patches/` and named in `generated_code.py`.
