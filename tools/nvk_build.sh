#!/bin/bash
# Builds NVK (Mesa's Vulkan for NVIDIA, 26.3.0-rc3) with NullMoth's patches for our chip: their own build/build_nvk.sh, with the tools of this project in place of
# Apple's (which do not run here). Nothing is installed. Needs private/nvk-tools, private/nvk-bindgen, private/rust, private/rust-tools, private/src-mesa.
# usage: tools/nvk_build.sh        result: build/nvk/out/libvulkan_nouveau.dylib
set -euo pipefail
cd "$(dirname "$0")/.."
R=$PWD; T=$HOME/.local/blade-toolchain/bin; N=$R/private/nvk-tools; O=$R/build/nvk; B=$O/bin
SDK=$(sed -n 's/.*-isysroot "\([^"]*\)".*/\1/p' "$HOME/xnu86-kit/gpu-build/bin/mac-clang")
[ -d "$SDK" ] || { echo "STOPPED: no macOS SDK"; exit 1; }
rm -rf "$B"; mkdir -p "$B" "$O/home"
for c in clang clang++; do
  cat > "$B/$c" <<W
#!/bin/sh
# the signature is the linker's business: said while only compiling, Mesa's checks of the compiler all fail
sign=-Wl,-adhoc_codesign
for a in "\$@"; do case "\$a" in -c|-E|-S|-fsyntax-only|--version|-v|-dumpversion|-print-*) sign=;; esac; done
exec "$T/$c" -isysroot "$SDK" --target=x86_64-apple-darwin -mmacosx-version-min=26.0 -B"$T" \$sign "\$@"
W
done
cp "$B/clang" "$B/cc"; cp "$B/clang++" "$B/c++"
for t in ar nm otool lipo strip install_name_tool ranlib git ld; do ln -s "$T/$t" "$B/$t"; done
for t in meson ninja glslang glslangValidator bison flex m4 python3 spirv-as spirv-val spirv-opt llvm-config; do ln -s "$N/bin/$t" "$B/$t"; done
printf '#!/bin/sh\nexec "%s" "$@"\n' "$N/bin/pkg-config.bin" > "$B/pkg-config"; chmod +x "$B/pkg-config"
ln -s "$R/private/nvk-bindgen/bin/bindgen" "$B/bindgen"; ln -s "$R/private/rust-tools/bin/cbindgen" "$B/cbindgen"
for t in rustc cargo rustdoc; do ln -s "$R/private/rust/bin/$t" "$B/$t"; done
chmod +x "$B"/clang "$B"/clang++ "$B"/cc "$B"/c++
export NVK_PATH=$B NVK_SYSROOT=$N NVK_JOBS=${NVK_JOBS:-7} NVK_FLOOR=26.0 CC=clang CXX=clang++ CARGO_HOME=$R/private/rust-home
export PKG_CONFIG_PATH=$N/lib/pkgconfig:$N/share/pkgconfig SDKROOT=$SDK CARGO_TARGET_X86_64_APPLE_DARWIN_LINKER=$B/clang
export RUSTFLAGS="-C linker=$B/clang"

# The headers. NullMoth compiles NVK against NVIDIA's 610.57.04 with a patch that brings nvos.h to 620; our driver is built from 620.70.06 and so are the headers here. On these
# their patch would run backwards without a word (and give NVK the wrong structures), so nvos.h is taken back first; the result must be NVIDIA's 620 file again.
K=$R/private/src-nv/open-gpu-kernel-modules; H=$O/ogkm-620; V=src/common/sdk/nvidia/inc
rm -rf "$H"; mkdir -p "$H"; cp -Rc "$K/src" "$K/kernel-open" "$H/"
patch -R -p1 -s -d "$H" < "$R/private/src-nv/nvidia-macos-driver/nvk/ogkm-nvos-620.patch"
cmp -s "$K/$V/nvos.h" "$H/$V/nvos.h" && { echo "STOPPED: nvos.h was not taken back"; exit 1; }
# 620 dropped the numbers of the Kepler classes, which NVK only compares with
for c in 'cla197 KEPLER_B 0xA197' 'cla0c0 KEPLER_COMPUTE_A 0xA0C0' 'cla1c0 KEPLER_COMPUTE_B 0xA1C0'; do
  set -- $c; [ -f "$H/$V/class/$1.h" ] || printf '#pragma once\n#ifndef %s\n#define %s (%s)\n#endif\n' "$2" "$2" "$3" > "$H/$V/class/$1.h"
done
# a helper for the kernel only, outside the part for the kernel in 620
"$B/python3" -I - "$H/src/nvidia/arch/nvalloc/unix/include/nv.h" <<'P'
import sys
p=sys.argv[1];s=open(p).read();a='static inline NvBool nv_verify_nvfp_control_or_put(';assert s.count(a)==1
i=s.index(a);j=s.index('\n}\n',i)+3
open(p,'w').write(s[:i]+'#if defined(NVRM)\n'+s[i:j]+'#endif\n'+s[j:])
P
nice -n 5 bash "$R/private/src-nv/nvidia-macos-driver/build/build_nvk.sh" "$R/private/src-mesa" "$H" "$O/out" 3.1 || { r=$?; echo "STOPPED by build_nvk.sh ($r)"; }
cmp "$K/$V/nvos.h" "$O/out/ogkm/$V/nvos.h" || { echo "STOPPED: NVK was built with the wrong nvos.h"; rm -f "$O/out/libvulkan_nouveau.dylib"; exit 1; }
[ ! -f "$O/out/libvulkan_nouveau.dylib" ] || codesign -f -s - "$O/out/libvulkan_nouveau.dylib"   # strip broke the signature
echo "headers: NVIDIA's 620.70.06"
exit "${r:-0}"
