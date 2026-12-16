#!/bin/bash
set -euo pipefail
umask 077
cd "$(dirname "$0")"
python3 tools/audit_extra.py
ld="$HOME/w/dvm/toolchains/linux/toolchain/bin/aarch64-apple-darwin-ld"
nice -n 15 "$ld" -r -arch x86_64 -platform_version macos 26.0 26.1 -o build/checked.o build/partial.o build/extra/{processor,thread}.o
llvm-nm build/checked.o >build/checked.nm
llvm-nm -u -j build/checked.o | LC_ALL=C sort -u >build/checked.unresolved
LC_ALL=C sort -u build/partial.unresolved >build/baseline.sorted
LC_ALL=C comm -23 build/baseline.sorted build/checked.unresolved >build/resolved.txt
LC_ALL=C comm -13 build/baseline.sorted build/checked.unresolved >build/new-imports.txt
wc -l build/{resolved.txt,new-imports.txt,checked.unresolved}
sha256sum build/checked.o
