#!/bin/bash
# Do two builds of our translator draw the same pictures? 10 pictures of the test program, every dot. No window, installs nothing.   bash tools/m2v_same.sh out-base out-async
cd "$(dirname "$0")/.." || exit 1
t=build/atcall; build/atcall/dev 2>/dev/null | grep -q 'queue yes' || { echo "STOPPED: no graphics chip in this start. Restart once from the Apple menu."; exit 1; }
save() { rm -f "$t/$2.raw"; DYLD_LIBRARY_PATH=$PWD/build/m2v/$1 perl -e 'alarm 40; exec @ARGV' $t/${APP:-ca-cost} 100 "$t/$2.raw" 2>"$t/$2.err" | grep -v 'processor time'; }
save "$1" a; save "$1" a2; save "$2" b
~/.local/share/uv/python/cpython-3.12.16-macos-x86_64-none/bin/python3.12 -I - "$1" "$2" <<'P'
import sys
n=2400*1600*4; r=[open(f'build/atcall/{k}.raw','rb').read() for k in('a','a2','b')]
print('pictures',[len(x)/n for x in r],'different ones',len({r[0][i:i+n] for i in range(0,len(r[0]),n)}))
def cmp(x,y):
    out=[]
    for i in range(0,min(len(x),len(y)),n):
        p,q=x[i:i+n],y[i:i+n]
        out.append(0 if p==q else (sum(p[j:j+4]!=q[j:j+4] for j in range(0,n,4)), max(abs(a-b) for a,b in zip(p[::7],q[::7]))))
    return out
print(sys.argv[1],'against itself:',cmp(r[0],r[1])); print(sys.argv[1],'against',sys.argv[2]+':',cmp(r[0],r[2]))
P
