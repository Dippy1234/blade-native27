#!/bin/bash
# Puts the release bundle (tools/nullmoth_metal.sh release) and our driver in build/nullmoth-install, with a list of every file, and writes the list's sum into the installer.
cd "$(dirname "$0")/.." || exit 1
N=build/nullmoth-install; F=$N/NVMTL.bundle/Contents; [ -d "$F/Resources" ] || { echo "the licences are missing in $F/Resources"; exit 1; }
rm -rf "$F/MacOS"; cp -Rc build/nv-plugin/NVMTL.bundle/Contents/MacOS "$F/MacOS" && cp build/nv-plugin/BladeMetal.bundle/Contents/MacOS/BladeMetal "$N/BladeMetal" || exit 1
(cd $N/NVMTL.bundle && find Contents -type f | LC_ALL=C sort | tr '\n' '\0' | xargs -0 shasum -a 256) > $N/SUMS
l=$(shasum -a 256 $N/SUMS | cut -c1-64); b=$(shasum -a 256 $N/BladeMetal | cut -c1-64)
sed -i '' -e "s/^list=[^ ]*/list=$l/" -e "s/^now=.*/now=$b/" tools/install_nullmoth.sh && echo "packed: $(wc -l < $N/SUMS | tr -d ' ') files, list ${l:0:12}, BladeMetal ${b:0:12}"
