#!/bin/bash
# Apple's keyboard filter (holding a key, Caps Lock and its light, sticky and slow keys) for Intel: macOS 27 has it as ARM code only, in a form hao cannot
# give to Apple's Intel IOKit. Built from Apple's published source; keyboard/private.h has what their headers leave out. Nothing is installed.
#   git clone --depth 1 --branch IOHIDFamily-2238.120.5  https://github.com/apple-oss-distributions/IOHIDFamily private/src-hid/IOHIDFamily
#   git clone --depth 1 --branch IOKitUser-100231.120.3  https://github.com/apple-oss-distributions/IOKitUser   private/src-hid/IOKitUser
#   and with history (--bare --filter=blob:none) as private/src-hid/hid-hist, for four headers that were published until 2022
set -euo pipefail
cd "$(dirname "$0")/.."
export PATH="$HOME/.local/blade-toolchain/bin:$PATH"
H="$PWD/private/src-hid/IOHIDFamily"; K="$PWD/private/src-hid/IOKitUser"; O="$PWD/build/keyboard"; I="$O/include"; C="$HOME/xnu86-kit/gpu-build/bin/mac-clang"
rm -rf "$I"; mkdir -p "$I/IOKit/hid" "$I/IOKit/hidsystem" "$I/IOKit/pwr_mgt" "$I/CoreFoundation"
find "$H/IOHIDFamily" "$H/IOHIDLib" -maxdepth 1 -name '*.h' -size +0 -exec ln -sf {} "$I/IOKit/hid/" \;     # the kernel's headers first, IOKit's over them
find "$K/hid.subproj" -name '*.h' -exec ln -sf {} "$I/IOKit/hid/" \;
find "$K/pwr_mgt.subproj" -name '*.h' -exec ln -sf {} "$I/IOKit/pwr_mgt/" \;
find "$H/IOHIDSystem" -name '*.h' -exec ln -sf {} "$I/IOKit/hidsystem/" \;
for x in Types FieldDefs MacroDefs StructDefs; do git -C private/src-hid/hid-hist show "1ca71a2:IOHIDFamily/IOHIDEvent$x.h" > "$O/t.h"; rm -f "$I/IOKit/hid/IOHIDEvent$x.h"; mv "$O/t.h" "$I/IOKit/hid/IOHIDEvent$x.h"; done
cat > "$I/CoreFoundation/CFRuntime.h" <<'X'
#pragma once
#include <CoreFoundation/CoreFoundation.h>
typedef struct { uintptr_t isa; uint64_t info; } CFRuntimeBase;
typedef struct { void *none; } CFRuntimeClass;
X
F=(-O2 -fobjc-arc -fblocks -w -mmacosx-version-min=26.0 -DPRIVATE "-I$H/IOHIDEventSystemPlugIns" "-I$I" "-I$I/IOKit/hid" "-I$I/IOKit/hidsystem" -include "$PWD/keyboard/private.h")
"${C}++" "${F[@]}" -std=gnu++20 -c "$H/IOHIDEventSystemPlugIns/IOHIDKeyboardFilter.mm" -o "$O/filter.o"
"${C}++" "${F[@]}" -std=gnu++20 -c "$H/IOHIDFamily/IOHIDUtility.cpp" -o "$O/utility.o"
"$C" "${F[@]}" -c "$H/IOHIDEventSystemPlugIns/AppleKeyboardStateManager.m" -o "$O/state.o"
"${C}++" -mmacosx-version-min=26.0 -bundle -o "$O/IOHIDKeyboardFilter" "$O/filter.o" "$O/utility.o" "$O/state.o" -framework IOKit -framework CoreFoundation -framework Foundation -lobjc -Wl,-exported_symbol,_IOHIDKeyboardFilterFactory
/usr/bin/codesign -f -s - -i com.apple.iokit.IOHIDKeyboardFilter -o runtime "$O/IOHIDKeyboardFilter"
/usr/bin/codesign --verify --strict "$O/IOHIDKeyboardFilter"
# Our own small filter for the trackpad's scrolling speed, in the place of another one that is ARM code only (keyboard/scroll_filter.cpp)
"${C}++" "${F[@]}" -std=gnu++20 -fvisibility=hidden -c "$PWD/keyboard/scroll_filter.cpp" -o "$O/scroll.o"
for x in "" Algorithm Table; do "${C}++" "${F[@]}" -std=gnu++20 -fvisibility=hidden -Wno-elaborated-enum-base -c "$H/IOHIDEventSystemPlugIns/IOHIDAcceleration$x.cpp" -o "$O/curve$x.o"; done
"${C}++" -mmacosx-version-min=26.0 -bundle -o "$O/IOHIDPointerScrollFilter" "$O/scroll.o" "$O/curve.o" "$O/curveAlgorithm.o" "$O/curveTable.o" -framework IOKit -framework CoreFoundation -Wl,-exported_symbol,_IOHIDPointerScrollFilterFactory
/usr/bin/codesign -f -s - -i com.apple.iokit.hid.IOHIDPointerScrollFilter -o runtime "$O/IOHIDPointerScrollFilter"
/usr/bin/codesign --verify --strict "$O/IOHIDPointerScrollFilter"
echo "BUILT $O/IOHIDKeyboardFilter and IOHIDPointerScrollFilter"
