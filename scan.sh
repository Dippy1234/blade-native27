set -eu
umask 077
cd "$(dirname "$0")"
m=../macos27
r=$m/root/new/System/Library
grep -A1 ProductBuildVersion "$r/CoreServices/SystemVersion.plist" | grep -q '>26B131<'
nice -n 15 python3 tools/inspect_macho.py "$m/laptop/BootKC.kc" "$r/Kernels/kernel" "$m/root/new"/{sbin/launchd,usr/lib/dyld} "$r"/CoreServices/{Finder,Dock,loginwindow}.app/Contents/MacOS/* "$r"/PrivateFrameworks/SkyLight.framework/Versions/A/Resources/WindowServer "$m/work/ov/sys"/{sbin/launchd,usr/lib/dyld} "$m/work/ov/sys/System/Library"/{CoreServices/{Finder,Dock,loginwindow}.app/Contents/MacOS/*,PrivateFrameworks/SkyLight.framework/Versions/A/Resources/WindowServer} "$m/root/ros"/System/Library/dyld/dyld_shared_cache_x86_64* > private/26B131.jsonl
