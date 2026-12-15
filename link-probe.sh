#!/bin/bash
set -euo pipefail
umask 077
cd "$(dirname "$0")"
ld="$HOME/w/dvm/toolchains/linux/toolchain/bin/aarch64-apple-darwin-ld"
objects=()
for unit in startup sched_prim bootprofile vm_init bsd_init ubc_subr pe_init pe_bootargs pe_kprintf pe_interrupt; do
  objects+=("build/core/$unit.o")
done
nice -n 15 "$ld" -r -arch x86_64 -platform_version macos 26.0 26.1 -o build/partial.o -force_load build/entry/intel.a "${objects[@]}"
llvm-nm build/partial.o >build/partial.nm
llvm-nm -u -j build/partial.o | sort -u >build/partial.unresolved
file build/partial.o
sha256sum build/partial.o
wc -l build/partial.unresolved
grep -E ' (__start|_pstart|_vstart|_i386_init|_PE_init_platform|_bsd_init)$' build/partial.nm
