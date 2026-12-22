#!/bin/bash
# Build the Surface's kernel for one macOS and put the install files in build/surface-ready-<build>. Installs nothing.
#   bash tools/rebuild.sh                      for the macOS that is running
#   bash tools/rebuild.sh /path/SystemVersion.plist     for an update that is on the disk but not started yet
#   STAGE_ONLY=1 bash tools/rebuild.sh         only the install files, from the newest kernel build
set -euo pipefail
cd "$(dirname "$0")/.."
PYDIR="$HOME/.local/share/uv/python/cpython-3.12.16-macos-x86_64-none/bin"
export PATH="$HOME/.local/blade-toolchain/bin:$PYDIR:$PATH"
PY="$PYDIR/python3.12"
plist="${1:-/System/Library/CoreServices/SystemVersion.plist}"
[ -f "$plist" ] || { echo "STOPPED: no version file at $plist"; exit 1; }
version="$(plutil -extract ProductVersion raw "$plist")"; build="$(plutil -extract ProductBuildVersion raw "$plist")"
case "$build" in 26B131|26C91) ;; *) echo "STOPPED: macOS $version ($build) has not been looked at yet."; exit 1;; esac
want="$(sed -n 's/^#define ROOT_VOLUME "\(.*\)"/\1/p' build/surface-install/binding.h)"
have="$(diskutil info / | awk '/Volume UUID/{print $3}')"
[ "$want" = "$have" ] || echo "NOTE: the running system is on another volume than this kernel is made for. Check before installing."
echo "Building for macOS $version ($build)"
if [ -z "${STAGE_ONLY:-}" ]; then
  if ! BLADE_OS_PLIST="$plist" nice -n 10 "$PY" tools/root_mount.py build/system-26B131-group-5moi1w0g/system.json \
      --laptop --launchd --desktop --surface --internal build/surface-install/result.txt > build/rebuild.log 2>&1; then
    echo "STOPPED: the build failed. The end of build/rebuild.log:"; tail -15 build/rebuild.log; exit 1
  fi
fi
out="build/surface-ready-$build"
PYTHONPATH=tools "$PY" - "$plist" "$out" "$build" <<'P'
import hashlib,json,sys
from pathlib import Path
import surface_write as W
plist,out,build=Path(sys.argv[1]),Path(sys.argv[2]),sys.argv[3]
W.OUT=Path('build/stage-'+build);W.OUT.mkdir(exist_ok=True)
folder=W.paired('internal')
marker=json.loads((folder/'verified.json').read_text())['marker_sha256']
if hashlib.sha256(plist.read_bytes()).hexdigest()!=marker:raise SystemExit(f'STOPPED: {folder} is for another macOS version')
mac,flat,folder,layout,args=W.loader('internal')
out.mkdir(exist_ok=True)
(out/'MAC.EFI').write_bytes(mac);(out/'FLAT.BIN').write_bytes(flat)
old=Path('build/surface-ready/install-to-efi.sh').read_text().split('\n')
swap={'READY=':f'READY="{out.resolve()}"','EFI_SHA=':f'EFI_SHA="{hashlib.sha256(mac).hexdigest()}"','FLAT_SHA=':f'FLAT_SHA="{hashlib.sha256(flat).hexdigest()}"'}
for key,line in swap.items():
    at,=[i for i,l in enumerate(old) if l.startswith(key)]
    old[at]=line
old.insert(1,'export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld')     # quiets dyld's "open() failed due to 2"
(out/'install-to-efi.sh').write_text('\n'.join(old))
(out/'build.json').write_text(json.dumps(dict(macos=build,kernel_build=folder.name,args=args),indent=2)+'\n')
print(f'Ready in {out} from {folder.name}')
P
bash -n "$out/install-to-efi.sh"
[ "$(shasum -a 256 "$out/FLAT.BIN" | cut -c1-64)" = "$(sed -n 's/^FLAT_SHA="\(.*\)"/\1/p' "$out/install-to-efi.sh")" ]
echo "Checked. Nothing was installed."
