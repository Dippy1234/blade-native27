#!/bin/bash
# Compares our translated code with the interpreter over pieces of the ARM programs on this Mac. No window, installs nothing.   bash tools/arm_compare.sh OUTFOLDER [RECORDS]
cd "$(dirname "$0")/.." || exit 1; O=$PWD/build/hao-jit/$1; R=${HAO_SRC:-$PWD/build/hao-jit/runtime}; N=${2:-300000}; B=build/compare; mkdir -p $B
C=$HOME/xnu86-kit/gpu-build/bin/mac-clang; F="-arch x86_64 -mmacosx-version-min=27.0 -march=x86-64-v2 -std=gnu11 -O2 -g -ffp-contract=off -w -I$R/include -I$R/../cryptex/swift -I$R/src -I$R/src/gen -I$R/src/translate -I$R/src/aot -I$R/src/bridge/abi -I$R/src/bridge/swift -I$R/src/loader -I$HOME/blade-native27/build/hao-tools/hao/cryptex/swift"
l=(); for s in $(sed -n '/^CORE :=/,/[^\\]$/p' "$R/Makefile" | tr -d '\\' | tr ' ' '\n' | grep '^src.*\.c$'); do l+=("$O/$(echo "$s" | tr / _).o"); done
$C $F -o $B/$1.new tests/arm_compare.c "$R/src/translate/stubs_oracle.c" "$O/src_translate_jit.c.o" "$O/cryptex_swift_hao_swmd_provider.c.o" "${l[@]}" 2>&1 | grep -E 'error|ndefined|"_' | head -30
[ -f $B/$1.new ] || exit 1; /usr/bin/codesign -f -s - --entitlements tests/jit.entitlements $B/$1.new 2>/dev/null; mv $B/$1.new $B/$1
if [ ! -s $B/files ]; then for a in /Applications/Rhino*.app/Contents /Applications/Antigravity.app/Contents "/Applications/Geekbench 7.app/Contents" /Applications/Affinity.app/Contents; do find "$a" -type f -size +2M 2>/dev/null | while IFS= read -r f; do case "$(file -b "$f")" in *arm64*) echo "$f";; esac; done | head -14; done > $B/files; for f in /System/Applications/{Maps,Podcasts,Freeform,Books,Music,Chess}.app/Contents/MacOS/*; do echo "$f"; done >> $B/files; fi
f=(); while IFS= read -r x; do f+=("$x"); done < $B/files; echo "${#f[@]} programs"
for k in 1 2 3; do m=$(( (k - 1) * 12 )); perl -e 'alarm 280; exec @ARGV' $B/$1 "${f[@]}" -n $N -s $((RANDOM * 32768 + RANDOM)) -m $m > $B/$1-$k.txt 2>&1 & done; wait; tail -qn 1 $B/$1-?.txt
