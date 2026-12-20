#!/bin/bash
# Mesa's Intel Vulkan driver for macOS on the Blade. Needs nbuild (Arch's own mesa_clc and vtn_bindgen2) and bin/pkg-config.
set -eu
cd "$(dirname "$0")"; export PYTHONPATH=$PWD/py PATH=$PWD/tools-native:$PWD/bin:$PATH
[ "${1:-}" = fresh ] && rm -rf mbuild
C=~/xnu86-kit/gpu-build/bin/mac-clang
printf '' > nulls.S; $C -c nulls.S -o nulls.o
[ -f mbuild/build.ninja ] || nice -n 10 python3 -m mesonbuild.mesonmain setup mbuild src --cross-file cross.txt --buildtype=release \
  -Dvulkan-drivers=intel -Dgallium-drivers= -Dplatforms= -Dglx=disabled -Degl=disabled -Dgbm=disabled -Dllvm=disabled -Dopengl=false \
  -Dgles1=disabled -Dgles2=disabled -Dvideo-codecs= -Dzstd=disabled -Dxmlconfig=disabled -Dbuild-tests=false -Dmesa-clc=system \
  -Dprecomp-compiler=system -Dintel-rt=disabled -Dintel-elk=false > mbuild.log 2>&1 || { tail -5 mbuild.log; exit 1; }
build() { nice -n 10 ninja -j10 -k 0 -C mbuild > mninja.log 2>&1 || { echo "failed: $(grep -c '^FAILED' mninja.log)"; grep '^FAILED' mninja.log | cut -c1-140 | head -20
  grep -E 'error:|undefined symbol' mninja.log | sort | uniq -c | sort -rn | cut -c1-220 | head -40; exit 1; }; }
L=mbuild/src/intel/vulkan/libvulkan_intel.dylib
# Entry points the driver lacks: ELF leaves them empty; here they are defined as 0. Any other missing name stops the build.
build
llvm-nm -m -u $L | grep 'dynamically looked up' > lookups.txt || true
if grep -v ' weak external ' lookups.txt; then echo "names no library defines (above)"; exit 1; fi
sed -n 's/.* weak external \(_[A-Za-z0-9_]*\) (dynamically looked up)$/\1/p' lookups.txt | awk '{ print "\t.private_extern " $1 "\n\t.globl " $1 "\n" $1 " = 0" }' > nulls.S
$C -c nulls.S -o nulls.o
build
if llvm-nm -m -u $L | grep 'dynamically looked up' | head -5 | grep .; then exit 1; fi
ls -l $L; llvm-objdump --macho --dylibs-used $L; echo "empty entry points: $(wc -l < lookups.txt)"
