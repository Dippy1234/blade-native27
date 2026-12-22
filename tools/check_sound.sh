#!/bin/bash
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld    # quiets "open() failed due to 2"
# Shows what the sound drivers found. Only reads. Writes what it shows to build/sound/check.txt too.
cd "$(dirname "$0")/.."; mkdir -p build/sound
{ date; echo "== started with"; sysctl -n kern.bootargs | tr ' ' '\n' | grep -E 'tgldmic|blade-model' || true
echo "== drivers"; for c in VoodooHDADevice VoodooHDAEngine TGLDmic; do echo "$c: $(ioreg -r -c $c -d 1 | grep -c "<class $c,")"; done
ioreg -r -c TGLDmic -d 1 -w0 | grep -E '"TGLDmic|"Phase|"State' | cut -c1-300
echo "== sound chip"; build/sound/vhda-msgbuf | head -600
echo "== devices in macOS"; system_profiler SPAudioDataType 2>/dev/null
} > build/sound/check.txt 2>&1
grep -E '^== |^Voodoo|^TGL|^-tgld|"TGLDmic|[Cc]odec #|Subsystem|HDA Codec|not found|Output|Input|Speaker|Headphone|Microphone' build/sound/check.txt | cut -c1-160 | head -60
echo; echo "Saved in build/sound/check.txt"
