#!/bin/bash
# The shape of every public C function of the macOS SDK, for tools/c_tables.py. About 3 minutes. Writes build/ctables and hao/tables.
#   bash tools/c_shapes/run.sh        after it: bash build/hao-jit/make.sh outN
cd "$(dirname "$0")/../.." || exit 1; here="$PWD/tools/c_shapes"; root="$PWD"
export SDK="${SDK:-$HOME/w/dvm/toolchains/sdks/MacOSX26.1.sdk}" PATH="$PWD/build/hao-jit/shim:$HOME/.local/blade-toolchain/bin:$HOME/xnu86-kit/gpu-build/bin:$HOME/.local/share/uv/python/cpython-3.12.16-macos-x86_64-none/bin:$PATH"
mkdir -p build/ctables/names; cd build/ctables || exit 1; cp "$here/unix.txt" "$here/fw.txt" .
names() {                                                       # the functions a header declares: name, tab, type as written
  f=$1; if [ "$f" = UNIX ]; then cp unix.txt names/UNIX.m; else printf '#import <%s/%s.h>\n' "$f" "$f" > "names/$f.m"; fi
  clang -target arm64-apple-macos26.1 -isysroot "$SDK" -fsyntax-only -w -fblocks -ferror-limit=0 -x objective-c -Xclang -ast-dump -fno-color-diagnostics "names/$f.m" 2>/dev/null | grep -E '^.-FunctionDecl ' |
    grep -vE "' (static|inline)|' extern inline| static( |$)" | sed -E "s/^.-FunctionDecl .* ([A-Za-z_][A-Za-z0-9_]*) '(.*)'.*$/\1	\2/" | sort -u > "names/$f.txt"; }
export -f names; { echo UNIX; cat fw.txt; } | xargs -P 7 -I{} bash -c 'names {}'
python3.12 "$here/shapes.py" 26.1 shapes.txt && python3.12 "$here/shapes.py" 11.0 shapes-old.txt shapes.txt || exit 1      # again as for macOS 11: what is withdrawn since
sort -u shapes.txt shapes-old.txt > all.txt; cd "$root" && python3.12 tools/c_tables.py build/ctables/all.txt build/hao-tools/hao/runtime/src/gen hao/tables
