#!/bin/bash
# Builds NullMoth's shader translator in build/nullmoth-metal (about 4 minutes; its crates must be in private/rust-home). usage: bash tools/nullmoth_translator.sh
cd "$(dirname "$0")/.." || exit 1
R=$PWD; W=$R/build/nullmoth-metal; K=$HOME/xnu86-kit/gpu-build/bin; B=$HOME/.local/blade-toolchain/bin; PY=$HOME/.local/share/uv/python/cpython-3.12.16-macos-x86_64-none/bin/python3.12
[ -d "$W/translator" ] || cp -Rc private/src-nv/nvidia-macos-driver/translator "$W/translator"
"$PY" -I nullmoth/edit_translator.py "$W/translator" || exit 1
export PATH=$R/private/rust/bin:$B:$PATH CARGO_HOME=$R/private/rust-home CC=$K/mac-clang CXX=$K/mac-clang++ AR=$B/llvm-ar SDKROOT=$HOME/w/dvm/toolchains/sdks/MacOSX26.1.sdk MACOSX_DEPLOYMENT_TARGET=26.0 CARGO_TARGET_X86_64_APPLE_DARWIN_LINKER=$K/mac-clang
export RUSTFLAGS="--remap-path-prefix=$W=/src --remap-path-prefix=$CARGO_HOME=/cargo --remap-path-prefix=$HOME=/build"
(cd "$W/translator/wrapper" && cargo build --release --locked --offline -j 6 --target-dir "$W/target") > "$W/cargo.log" 2>&1 || { grep -A8 -E '^error' "$W/cargo.log" | head -40; exit 1; }
cp "$W/target/release/libnvmtl_translate.dylib" "$W/t.new" && "$B/install_name_tool" -id @rpath/libnvmtl_translate.dylib "$W/t.new" 2>/dev/null && codesign -f -s - "$W/t.new" 2>/dev/null && mv "$W/t.new" "$W/bundle/libnvmtl_translate.dylib" && echo "translator: $(shasum -a 256 "$W/bundle/libnvmtl_translate.dylib" | cut -c1-12)"
