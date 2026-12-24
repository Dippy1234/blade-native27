#!/bin/bash
# Builds our graphics translator (build/m2v: steelbrain's metal2vulkan and the bridge from Dippy1234/xnulinux-intel). Result: build/m2v/libxnu_m2v.dylib. Installs nothing.
cd "$(dirname "$0")/.." || exit 1
R=$PWD; W=$R/build/${M2V_TREE:-m2v}; K=$HOME/xnu86-kit/gpu-build/bin; B=$HOME/.local/blade-toolchain/bin
export PATH=$R/private/rust/bin:$B:$PATH CARGO_HOME=$R/private/rust-home CC=$K/mac-clang CXX=$K/mac-clang++ AR=$B/llvm-ar SDKROOT=$HOME/w/dvm/toolchains/sdks/MacOSX26.1.sdk MACOSX_DEPLOYMENT_TARGET=26.0
export CARGO_TARGET_X86_64_APPLE_DARWIN_LINKER=$K/mac-clang
export RUSTC_BOOTSTRAP=1 RUSTFLAGS="--remap-path-prefix=$W=/src --remap-path-prefix=$CARGO_HOME=/cargo --remap-path-prefix=$HOME=/build ${M2V_FLAGS:-}"
cd "$W/xnu-m2v-bridge" || exit 1
nice cargo ${M2V_DO:-build} --release --offline -j 3 --target-dir "$W/target" > "$W/cargo.log" 2>&1 & job=$!
# There is no swap to speak of: stop before the memory runs out.
( while kill -0 $job 2>/dev/null; do
	left=$(memory_pressure -Q 2>/dev/null | awk '/percentage/{print $NF+0}')
	[ -n "$left" ] && [ "$left" -lt 18 ] && { echo "STOPPED: only $left % of the memory left" >> "$W/cargo.log"; pkill -P $job; kill $job; break; }
	sleep 1
done ) & 
wait $job || { grep STOPPED "$W/cargo.log"; grep -A8 -E '^error' "$W/cargo.log" | head -${LINES_SHOWN:-50}; exit 1; }
[ "${M2V_DO:-build}" = build ] || { echo "checked"; exit 0; }
cp "$W/target/release/libxnu_m2v.dylib" "$W/t.new" && "$B/install_name_tool" -id @rpath/libxnu_m2v.dylib "$W/t.new" 2>/dev/null && codesign -f -s - "$W/t.new" 2>/dev/null
mv "$W/t.new" "$W/libxnu_m2v.dylib" && ls -l "$W/libxnu_m2v.dylib"
