#!/bin/bash
# Processor time a picture in the test program with different builds of our translator, taking turns. No window, installs nothing.   bash tools/m2v_compare.sh ROUNDS PICTURES out-base out-tuned ...
cd "$(dirname "$0")/.." || exit 1
r=$1; p=$2; shift 2; run() { DYLD_LIBRARY_PATH=$PWD/build/m2v/$1 perl -e 'alarm 25; exec @ARGV' build/atcall/${APP:-ca-cost} "$p" 2>/dev/null | awk -v n="$1" '{gsub(/,/,""); print n,$1,$18,$22,$25}'; }
for v in "$@"; do run "$v" >/dev/null; done
for i in $(seq "$r"); do for v in "$@"; do run "$v"; done; done | tee build/atcall/compare.txt | awk '{n[$1]++; for(i=2;i<=5;i++) s[$1,i]+=$i} END{for(k in n) printf "%-12s %d runs, ms a picture: all threads %.2f, main thread works %.2f, is busy for %.2f (middle), %.2f (95 of 100)\n",k,n[k],s[k,2]/n[k],s[k,3]/n[k],s[k,4]/n[k],s[k,5]/n[k]}' | sort
