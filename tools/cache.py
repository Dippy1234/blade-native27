"""Locate a mapped image by VA and hash its discontiguous mapped bytes."""
import glob,struct,hashlib,json
from inspect_macho import require
base='../macos27/root/ros/System/Library/dyld/dyld_shared_cache_x86_64'
paths=[base]+sorted(glob.glob(base+'.[0-9][0-9]'))
maps=[]
for p in paths:
    with open(p,'rb') as f:
        h=f.read(104)
        assert h[:16]==b'dyld_v1  x86_64\0'
        off,num=struct.unpack_from('<II',h,16)
        require(num<1024)
        f.seek(off)
        for i in range(num):
            va,n,pos=struct.unpack('<QQQ8x',f.read(32))
            maps.append((va,va+n,pos,p))
with open(base+'.map') as f:
    for line in f:
        if line.strip()=='/usr/lib/libSystem.B.dylib': break
    else: raise ValueError('missing libSystem')
    digest=hashlib.sha256()
    ranges=[]
    for line in f:
        if not line.strip():break
        name,start,_,end=line.split()
        if name=="__LINKEDIT": continue # shared across images
        a,b=int(start,16),int(end,16)
        (lo,hi,pos,path),=[m for m in maps if m[0]<=a<b<=m[1]]
        require(b-a<64<<20)
        with open(path,'rb') as sub:
            sub.seek(pos+a-lo)
            data=sub.read(b-a)
            require(len(data)==b-a)
        if not ranges:
            magic,cpu,subtype,kind=struct.unpack_from('<IIII',data)
            require((magic,cpu,kind)==(0xfeedfacf,0x1000007,6))
        digest.update(data)
        ranges.append((name,start,end,path))
    print(json.dumps(dict(cpu=cpu,subtype=subtype,ranges=ranges,mapped_sha256=digest.hexdigest())))
