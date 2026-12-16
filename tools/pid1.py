"""Trace Intel launchd load commands offline, without executing any macOS binary."""
from pathlib import Path
import struct,json
from functools import lru_cache
from inspect_macho import require,inspect
from runtime import base,regular,arch

def loads(raw,kind):
    magic,cpu,_,typ,count,size=struct.unpack_from('<6I',raw)
    require((magic,cpu,typ)==(0xfeedfacf,0x1000007,kind) and count<=size//8 and size<=len(raw)-32)
    p=32
    found={}
    for _ in range(count):
        require(p+8<=32+size)
        cmd,n=struct.unpack_from('<II',raw,p)
        require(n>=8 and not n%8 and p+n<=size+32)
        if cmd in (12,0x80000018,0x8000001f,0x80000023,0x20):
            require(n>=24)
            offset=struct.unpack_from('<I',raw,p+8)[0]
            require(24<=offset<n)
            end=raw.index(b'\0',p+offset,p+n)
            dep=raw[p+offset:end].decode()
            require(dep and dep not in found)
            found[dep]=cmd==0x80000018
        p+=n
    require(p==32+size)
    return found

def cache():
    folder=base/'root/ros/System/Library/dyld'
    name='dyld_shared_cache_x86_64'
    maps=[]
    for p in [folder/name,*sorted(folder.glob(name+'.[0-9][0-9]'))]:
        with regular(folder,p.name).open('rb') as f:
            magic,off,n=struct.unpack('<16sII',f.read(24))
            require(magic==b'dyld_v1  x86_64\0' and 24<=off<1<<20 and 0<n<=1024)
            f.seek(off)
            for _ in range(n):
                va,length,pos=struct.unpack('<QQQ8x',f.read(32))
                require(pos+length<=p.stat().st_size)
                maps.append((va,va+length,pos,p))
    lines=regular(folder,name+'.map').read_text().splitlines()
    entries={}
    for i,line in enumerate(lines):
        if line.startswith('/') and lines[i+1].split()[0]=='__TEXT':
            entries[line]=int(lines[i+1].split()[1],16)
    def resolve(key):
        va=entries[key]
        (lo,hi,pos,p),=[m for m in maps if m[0]<=va<m[1]]
        with p.open('rb') as f:
            f.seek(pos+va-lo)
            h=f.read(32)
            size=struct.unpack_from('<I',h,20)[0]
            require(size<=1<<20 and va+32+size<=hi)
            return loads(h+f.read(size),6)
    return entries,resolve

def runtime_graph():
    stage,=Path('build').glob('runtime-26B131-*/verified.json')
    hashes=json.loads(stage.read_text())
    stock=regular(base/'root/new','sbin/launchd')
    require('x86_64' not in arch(inspect(str(stock))))
    local={}
    for key in hashes:
        if key.startswith('RuntimeAdditions/usr/lib/hao/') and key.endswith('.dylib'):
            local[key[len('RuntimeAdditions'):]]=key
    entries,resolve=cache()
    @lru_cache(maxsize=None)
    def dependencies(key):
        if key in entries and key not in local:
            return resolve(key)
        name=local.get(key,'SystemRoot'+key)
        require(name in hashes)
        path=regular(stage.parent,name)
        meta=inspect(str(path))
        require(meta['sha256']==hashes[name]['sha256'])
        intel,=[v for v in meta.get('slices',[meta]) if v['arch']=='x86_64']
        with path.open('rb') as f:
            f.seek(intel.get('offset',0))
            header=f.read(32)
            size=struct.unpack_from('<I',header,20)[0]
            require(size<=1<<20 and size+32<=intel.get('size',path.stat().st_size))
            return loads(header+f.read(size),6 if key in local else 2)
    return stage.parent,hashes,entries.keys()|local.keys(),dependencies

def trace(start='/sbin/launchd',graph=None):
    _,_,available,dependencies=graph or runtime_graph()
    queue=[start]
    edges={}
    missing={}
    while queue:
        key=queue.pop()
        if key in edges:continue
        deps=dependencies(key)
        edges[key]=deps
        for dep,weak in deps.items():
            if dep in available:queue.append(dep)
            else:missing.setdefault(dep,[]).append(dict(parent=key,weak=weak))
    return dict(images=len(edges),references=sum(map(len,edges.values())),edges=edges,missing=missing,
                stock_launchd_intel=False,installed=False,executed=False)

if __name__=='__main__':
    result=trace()
    Path('build/pid1.json').write_text(json.dumps(result,indent=2))
    print(result['images'],result['references'],len(result['missing']),list(result['missing'])[:8])
