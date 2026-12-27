# Our change to the graphics translator

macOS draws with Metal; on the Surface's Intel chip, [metal2vulkan](https://github.com/steelbrain/metal2vulkan) by steelbrain turns that into Vulkan for Mesa's driver.
The patches here are what we changed for a smoother desktop. They are under metal2vulkan's own licence (GPL-2.0-or-later or LGPL-3.0-or-later, at your choice).

- **Opening a drawing step no longer waits for the one before.** The program's thread checks the call and goes on; the second thread opens the step when its turn comes.
- **`small-blocks.patch`**: memory in blocks of 4 MB instead of 64 MB. With 64 MB each program of the desktop held about 265 MB of the shared memory; videos crashed.
- **`fewer-checks.patch`** (27 December): passes whose layers read the picture below them go to the second thread as well. Main thread's work a picture 7.3 to 2.2 ms, with glass effects 13.2 to 3.7 ms; 20 of 20 pictures the same. In use since the evening of 27 December.
- Depth bounds test, a larger limit for fragment functions (190,000), and 16 MB stacks for the threads that build pipelines.

**Base:** metal2vulkan `4c6a29c40926a1a2bb6cdfa5d76c3bd37329d982`, then the nine patches and the C bridge of
[xnulinux-intel](https://github.com/Dippy1234/xnulinux-intel) (branch `macos27-intel`), then with `patch -p1`: `open-later.patch`, `small-blocks.patch`, `fewer-checks.patch`, the last two inside the metal2vulkan folder.

**Measured on 24 December 2026** (Iris Xe, i7-11370H; `tools/ca_cost.m`, a Core Animation tree drawn off-screen at 2400x1600; middle of 4 runs of 200 pictures):

| | before | with this change |
|---|---|---|
| Main thread busy, a picture | 8.4 ms | 6.7 ms |
| Slow pictures (95 of 100 are faster) | 12.1 ms | 8.6 ms |

"Before" is the library that was installed, an earlier build from another computer, so part of the difference can come from the build itself; against our own plain build it was 7.8 and 6.5 ms in one run.
Ten saved pictures were equal to the old version's in every dot. On the real desktop the owner calls it smooth; the window server's processor use did not go down.
In its first start there was one stall of about 6 seconds; none in the next start. The likely cause, not proven, is a pipeline built for the first time.
metal2vulkan's own unit tests were not run on this change.

Tools: `tools/m2v_build.sh`, `tools/m2v_tests.sh`, `tools/m2v_compare.sh`, `tools/m2v_same.sh`, `tools/install_m2v.sh` (with `--undo`). They expect the source tree in `build/`.
