"""Derive a read-only memory survey range from the verified research image."""
from inspect_macho import inspect,require
from entry_dryrun import dryrun
from pathlib import Path
import json
import sys


def collection_header(meta):
    lines=[]
    require(0<meta["size"]<1<<29 and meta["size"]%4096==0)
    lines.append(f'#define BLADE_SIZE {meta["size"]}ULL')
    def words(name,values):
        lines.append('static const unsigned int '+name+'[]={'+','.join(hex(x) for x in values)+'};')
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
    lines.append(f'#define BLADE_HEADER {meta["physical_header"]}ULL')
    lines.append('#define BLADE_MAP_CAP 262144ULL')
    end=meta["physical_end"]+4*4096+262144+(32<<20)
    require(end%4096==0 and end<=256<<20)
    lines.append(f'#define BLADE_SURVEY_END {end:#x}ULL')
    return '\n'.join(lines)+'\n'


def main():
    if sys.argv[1:]==["--collection"]:
        from collection_probe import checked_layout
        print(collection_header(checked_layout()),end='')
        return
    require(len(sys.argv)==1)
    root=Path('build/iig-research')
    kernel=root/'kernel.layout-probe'
    meta=inspect(str(kernel))
    require(meta['sha256']==json.loads((root/'kernel.json').read_text())['sha256'])
    end=dryrun(meta,kernel.read_bytes())['simulated_bytes']
    require(end%4096==0 and end<=256<<20)
    print(f'#define BLADE_SURVEY_END {end:#x}ULL')


if __name__=='__main__':
    main()
