"""Simulate copying the research kernel into an ordinary non-executable byte array."""
import hashlib,json
from pathlib import Path
from inspect_macho import require,inspect
from plan import plan

def dryrun(meta,raw):
    plan(meta)
    require(len(meta['names'])==len(meta['segments']))
    require(meta['names'].count('__HIB')==1 and meta['names'].count('__TEXT')==1)
    base=0xffffff8000000000
    ranges=[]
    high=0
    sources=[]
    for name,(va,vs,off,n,prot) in zip(meta['names'],meta['segments']):
        if not vs:continue
        start=va-base
        require(0x100000<=start<start+vs<=256<<20 and start%4096==0)
        require(0<=off<=off+n<=len(raw) and not prot&~7)
        if n:
            require(all(off+n<=a or b<=off for a,b in sources))
            sources.append((off,off+n))
        if name=='__TEXT':require(start==0x200000)
        if name=='__HIB':
            require(start==0x100000 and start+vs<=0x200000 and va<=meta['rip']<va+n)
        ranges.append((name,start,vs,off,n))
        high=max(high,start+vs)
    mem=bytearray(high)
    zero=0
    for name,start,vs,off,n in ranges:
        mem[start:start+n]=raw[off:off+n]
        require(not any(memoryview(mem)[start+n:start+vs]))
        zero+=vs-n
    entry=meta['rip']-base
    require(mem[entry:entry+2]==b'\x89\xc7')
    return dict(entry=entry,ranges=ranges,zero_fill=zero,simulated_bytes=high,
                memory_sha256=hashlib.sha256(mem).hexdigest(),transfer=False,
                boot_collection=False,relocations_applied=False)

if __name__=='__main__':
    out=Path('build/iig-research')
    path=out/'kernel.layout-probe'
    meta=inspect(str(path))
    raw=path.read_bytes()
    require(hashlib.sha256(raw).hexdigest()==meta['sha256'])
    result=dryrun(meta,raw)
    (out/'dryrun.json').write_text(json.dumps(result,indent=2))
    print(hex(result['entry']),len(result['ranges']),'ranges',result['zero_fill'],'zero-filled bytes, no transfer')
