#!/bin/bash
# After a build with "-C profile-generate" lies in build/m2v/out-learn: records which code the test program uses, builds the translator around that (out-learned), compares. Installs nothing.
cd "$(dirname "$0")/.." || exit 1
T=$PWD/build/atcall/pgo; P=$PWD/private/rust-llvm-tools/new/llvm-tools-nightly-x86_64-apple-darwin/llvm-tools-preview/lib/rustlib/x86_64-apple-darwin/bin/llvm-profdata
for i in $(seq 1200); do [ -f build/m2v/out-learn/libxnu_m2v.dylib ] && ! pgrep -qf "cargo build --release --offline" && break; sleep 1; done
[ -f build/m2v/out-learn/libxnu_m2v.dylib ] || { echo "no recording build"; exit 1; }
rm -rf "$T/raw2"; mkdir -p "$T/raw2"
DYLD_LIBRARY_PATH=$PWD/build/m2v/out-learn perl -e 'alarm 60; exec @ARGV' build/atcall/ca-cost 300 2>&1 | tail -1 | cut -c1-90
ls -la "$T/raw2" | awk '{print $5,$9}'; "$P" merge -o "$T/m2v.profdata" "$T"/raw2/*.profraw || exit 1; "$P" show "$T/m2v.profdata" | tail -4
M2V_FLAGS="-C profile-use=$T/m2v.profdata" nice bash tools/m2v_build.sh </dev/null | tail -5
cmp -s build/m2v/libxnu_m2v.dylib build/m2v/out-learn/libxnu_m2v.dylib && { echo "build failed"; exit 1; }
mkdir -p build/m2v/out-learned; cp build/m2v/libxnu_m2v.dylib build/m2v/out-learned/; date
bash tools/m2v_compare.sh 5 200 out-base out-learned; cat build/atcall/compare.txt | tr '\n' ';'; echo; echo FINISHED
