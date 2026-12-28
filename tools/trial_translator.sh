#!/bin/bash
# A trial kernel for 27.3.1 with the translator inside (rootprobe/translator.c). It is only built: nothing is staged or installed.
set -euo pipefail
cd "$(dirname "$0")/.."
PY="$HOME/.local/share/uv/python/cpython-3.12.16-macos-x86_64-none/bin"
export PATH="$HOME/.local/blade-toolchain/bin:$PY:$PATH" BLADE_OS_PLIST=build/versions/SystemVersion-26C91.plist
python3.12 tools/more_definitions.py                       # definitions for functions that are new in 27.3.1
export BLADE_TRANSLATOR=build/more-26C91/out:build/27.3.1/work/embed-26C91:"/Volumes/macOS 27.3.1"
export BLADE_TRANSLATOR_CRYPTEXES=/System/Volumes/Preboot/Cryptexes-26C91
[ -r "/Volumes/macOS 27.3.1/usr/bin/true" ] || { echo "the macOS 27.3.1 volume is not open"; exit 1; }
[ -s build/new-system/result.json ] || { echo "no new system: run tools/new_system.sh"; exit 1; }
if [ "${BLADE_WIFI:-}" = awdl ]; then export BLADE_D2D="$PWD/private/ersiter/d2d/awdl_d2d.bundle/Contents/MacOS/awdl_d2d"; fi
bash tools/keyboard_filter.sh > build/keyboard/build.log 2>&1 || { tail -5 build/keyboard/build.log; exit 1; }
export BLADE_KEYS="$PWD/build/keyboard/IOHIDKeyboardFilter" BLADE_SCROLL="$PWD/build/keyboard/IOHIDPointerScrollFilter"
nice -n 10 python3.12 tools/root_mount.py build/system-26B131-group-5moi1w0g/system.json --laptop --launchd --desktop --surface \
  --internal build/surface-install/result.txt --override-binding build/new-system/result.json > build/trial-translator.log 2>&1 || { tail -25 build/trial-translator.log; exit 1; }
grep -E '^translator:' build/trial-translator.log
folder="$(sed -n '1s/.*\(surface-mount-.*\)/\1/p' build/trial-translator.log)"; if [ "${BLADE_WIFI:-}" = awdl ]; then touch "build/$folder/wifi-awdl"; fi; echo "$folder" > build/trial-translator.name; echo "BUILT build/$folder"
