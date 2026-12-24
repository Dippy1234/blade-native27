#!/bin/bash
# Every test of one build of our translator, off-screen, installs nothing.   bash tools/m2v_tests.sh out-async2 [out-base]
cd "$(dirname "$0")/.." || exit 1
new=$1; old=${2:-out-base}; t=build/atcall; bad=0
with() { DYLD_LIBRARY_PATH=$PWD/build/m2v/$new perl -e 'alarm shift; exec @ARGV' "$@" 2>&1; }
ok() { if [ "$1" = 0 ]; then echo "passed: $2"; else echo "FAILED: $2"; bad=1; fi; }
[ -f "build/m2v/$new/libxnu_m2v.dylib" ] || { echo "FAILED: no build $new"; exit 1; }
said=$(bash tools/m2v_same.sh "$old" "$new"); echo "$said"; grep -q "against $new: \[0, 0, 0, 0, 0, 0, 0, 0, 0, 0\]" <<<"$said"; ok $? "pictures the same"
with 30 $t/depth-bounds | grep -q '^all right'; ok $? "depth bounds"
said=$(with 40 build/auto-plugin/queue-check); c=$?; [ $c = 0 ] && ! grep -q 'queue NONE' <<<"$said" && grep -q '^queue XcmQueue' <<<"$said"; ok $? "queues"
for k in 2 3 13; do with 40 build/auto-plugin/gl-cases $k | grep -q 'dot 255,128,0'; ok $? "OpenGL $k"; done
said=$(with 75 $t/ca-cost 4000 | grep 'processor time'); [ -n "$said" ]; ok $? "4000 pictures without a stop: $said"
for i in 1 2 3; do with 60 $t/ca-cost 800 > $t/many-$i.txt & done; wait; [ "$(cat $t/many-?.txt | grep -c 'processor time')" = 3 ]; ok $? "three programs at once"
for i in $(seq 12); do with 15 $t/ca-cost 3 | grep -q 'processor time' || { echo "start $i"; break; }; done | grep -q start; [ $? = 1 ]; ok $? "12 starts and ends"
[ $bad = 0 ] && echo "ALL PASSED" || echo "NOT READY"; exit $bad
