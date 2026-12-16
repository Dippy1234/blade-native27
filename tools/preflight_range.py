"""Derive a read-only memory survey range from the verified research image."""
from inspect_macho import inspect,require
from entry_dryrun import dryrun
from pathlib import Path
import json
root=Path('build/iig-research')
p=root/'kernel.layout-probe'
m=inspect(str(p))
require(m['sha256']==json.loads((root/'kernel.json').read_text())['sha256'])
layout=dryrun(m,p.read_bytes())
end=layout['simulated_bytes']
import sys
if sys.argv[1:]==["--collection"]:
    from collection_probe import checked_layout
    meta=checked_layout()
    require(0<meta["size"]<1<<29 and meta["size"]%4096==0)
    print(f'#define BLADE_SIZE {meta["size"]}ULL')
    def words(name,values):
        print('static const unsigned int '+name+'[]={'+','.join(hex(x) for x in values)+'};')
    digest=bytes.fromhex(meta["sha256"])
    words("blade_digest",[int.from_bytes(digest[i:i+4],"big") for i in range(0,32,4)])
    # Fractional square and cube roots of the first primes, by integer bisection.
    def fraction(p,k):
        lo,hi=0,1<<40
        while hi-lo>1:
            mid=(lo+hi)//2
            if mid**k<=p<<(32*k):lo=mid
            else:hi=mid
        return lo&0xffffffff
    primes=[n for n in range(2,312) if all(n%d for d in range(2,n))]
    require(len(primes)==64)
    words("sha_initial",[fraction(p,2) for p in primes[:8]])
    words("sha_round",[fraction(p,3) for p in primes])
    print(f'#define BLADE_HEADER {meta["physical_header"]}ULL')
    print('#define BLADE_MAP_CAP 262144ULL')
    end=meta["physical_end"]+4*4096+262144+(32<<20)
else:require(len(sys.argv)==1)
require(end%4096==0 and end<=256<<20)
print(f'#define BLADE_SURVEY_END {end:#x}ULL')
