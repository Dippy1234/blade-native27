#!/bin/bash
# BladeVideo.bundle, the plug-in that lets macOS use the chip's video decoder. Only builds: build/video-plugin/BladeVideo.bundle
set -euo pipefail; cd "$(dirname "$0")/.."
export PATH="$HOME/.local/blade-toolchain/bin:$PATH"; CC="$HOME/xnu86-kit/gpu-build/bin/mac-clang"; lib=/Library/GPUBundles/BladeMetal.bundle/Contents/Frameworks/libvulkan_intel.dylib
out=${BLADE_VIDEO_OUT:-build/video-plugin}; rm -rf "$out.new"; b="$out.new/BladeVideo.bundle/Contents"; mkdir -p "$b/MacOS" "$b/Frameworks"
cp video/plugin/Info.plist "$b/"
"$CC" -O2 -g0 -Wall -Wno-deprecated-declarations -fvisibility=hidden -bundle -Ibuild/mesa/src/include -o "$b/MacOS/BladeVideo" video/plugin/BladeVideo.c video/decode.c -framework VideoToolbox -framework CoreMedia -framework CoreVideo -framework CoreFoundation
# Its own copy of Mesa: programs often have the graphics' copy loaded, and Mesa reads the switch for video only once per copy.
cp "$lib" "$b/Frameworks/libblade_video.dylib"; chmod u+w "$b/Frameworks/libblade_video.dylib"
llvm-install-name-tool -id @loader_path/../Frameworks/libblade_video.dylib "$b/Frameworks/libblade_video.dylib"
"$CC" -O2 -g0 -Wall -fvisibility=hidden -dynamiclib -Ibuild/mesa/src/include -o "$b/Frameworks/libblade_adapter.dylib" video/plugin/adapter.c -install_name @loader_path/libblade_adapter.dylib -Wl,-reexport_framework,IOKit
llvm-install-name-tool -change /System/Library/Frameworks/IOKit.framework/Versions/A/IOKit @loader_path/libblade_adapter.dylib "$b/Frameworks/libblade_video.dylib"
codesign -f -s - "$b/Frameworks/libblade_adapter.dylib" 2>/dev/null
"$CC" -O2 -g0 -Wall -fvisibility=hidden -dynamiclib -o "$b/Frameworks/libblade_system.dylib" video/plugin/system.c -install_name @loader_path/libblade_system.dylib -Wl,-reexport_library,"$HOME/w/dvm/toolchains/sdks/MacOSX26.1.sdk/usr/lib/libSystem.B.tbd"
llvm-install-name-tool -change /usr/lib/libSystem.B.dylib @loader_path/libblade_system.dylib "$b/Frameworks/libblade_video.dylib"
codesign -f -s - "$b/Frameworks/libblade_system.dylib" 2>/dev/null
codesign -f -s - "$b/Frameworks/libblade_video.dylib" 2>/dev/null; codesign -f -s - "$out.new/BladeVideo.bundle" 2>/dev/null
codesign --verify --deep --strict "$out.new/BladeVideo.bundle"; plutil -lint -s "$b/Info.plist"
# The same decoder as a library, for the graphics driver's Frameworks folder
"$CC" -O2 -g0 -Wall -Wno-deprecated-declarations -fvisibility=hidden -dynamiclib -install_name @rpath/BladeVideo.dylib -Ibuild/mesa/src/include -o "$out.new/BladeVideo.dylib" video/plugin/BladeVideo.c video/decode.c -framework VideoToolbox -framework CoreMedia -framework CoreVideo -framework CoreFoundation
codesign -f -s - "$out.new/BladeVideo.dylib" 2>/dev/null; cp "$b/Frameworks/"*.dylib "$out.new/"
rm -rf "$out"; mv "$out.new" "$out"; du -sh "$out/BladeVideo.bundle" | cut -f1; echo BUILT
