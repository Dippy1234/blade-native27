#!/bin/bash
# Builds NullMoth's Metal driver (GPL 3, https://github.com/nullmoth/nvidia-macos-driver) for our kernel and macOS 27, in build/nullmoth-metal/NVMTL.bundle.
# With "release" it goes to build/nv-plugin/NVMTL.bundle instead, beside our own plug-in, without the diagnostics that cost speed: the one to install.
# Nothing is installed and no chip is used. The translator beside it is built once, apart (STATUS.md).      usage: bash tools/nullmoth_metal.sh [release]
cd "$(dirname "$0")/.." || exit 1
R=$PWD; W=$R/build/nullmoth-metal; S=$R/private/src-nv/nvidia-macos-driver/plugin; K=$HOME/xnu86-kit/gpu-build/bin; O=$W/NVMTL.bundle/Contents N=BladeMetal F=; [ "${1:-}" != release ] || { O=$R/build/nv-plugin/NVMTL.bundle/Contents N=NVMTL F=-DNVMTL_RELEASE=1; }
PY=$HOME/.local/share/uv/python/cpython-3.12.16-macos-x86_64-none/bin/python3.12
[ -f "$W/bundle/libnvmtl_translate.dylib" ] || { echo "STOPPED: the translator is not built"; exit 1; }
rm -rf "$W/plugin"; cp -Rc "$S" "$W/plugin" && "$PY" -I nullmoth/edit.py "$W/plugin" "$R/nullmoth" || exit 1
mkdir -p "$O/MacOS"
(cd "$W/plugin" && "$K/mac-clang" -bundle -fobjc-arc -O2 -w $F -I"$R/build/nvk/out/mesa/include" -o "$W/BladeMetal.new" NVMTLDevice.m nvmtl_dlss.c dlss/elfhost.c dlss/lnxlibc.c \
  -framework Foundation -framework Metal -framework IOSurface -framework IOKit -framework MetalFX -liconv) > "$W/build.log" 2>&1 || { grep -E 'error|_[A-Z]' "$W/build.log" | head -20; exit 1; }
mv "$W/BladeMetal.new" "$O/MacOS/$N"
cp -c "$W/bundle/libnvmtl_translate.dylib" "$W/bundle/nvmtl-air-dis" "$O/MacOS/" && cp -Rc "$W/bundle/air-runtime" "$O/MacOS/" && cp -c "$R/build/nvk/app/libvulkan_nouveau.dylib" "$O/MacOS/" || exit 1
echo "built: $(shasum -a 256 "$O/MacOS/$N" | cut -c1-12)"
