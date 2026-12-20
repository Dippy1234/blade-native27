#!/usr/bin/env python3
"""Name addresses in macOS 27's x86_64 shared cache: cache_symbols.py [--slide HEX] ADDRESS...  Reads only."""
import bisect,mmap,struct,sys
from pathlib import Path
BASE=Path.home()/'macos27/root/ros/System/Library/dyld/dyld_shared_cache_x86_64'
class Cache:
    def __init__(self,base=BASE):
        self.maps=[]
        for p in sorted(base.parent.glob(base.name+'*')):
            if p.suffix in ('.map','.atlas','.symbols'):continue
            with p.open('rb') as f:m=mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ)
            if m[:5]!=b'dyld_':continue
            at,n=struct.unpack_from('<II',m,16)
            for i in range(n):
                va,size,off=struct.unpack_from('<QQQ',m,at+32*i);self.maps.append((va,size,off,m))
            if p==base:
                io,ic=struct.unpack_from('<II',m,0x1c0);self.images=[]
                for i in range(ic):
                    va,_,_,po,_=struct.unpack_from('<QQQII',m,io+32*i);self.images.append((va,m[po:m.find(b'\0',po)].decode()))
        self.text=[];self.tables={}
        for va,name in self.images:
            for seg in self.segments(va):
                if seg[0]=='__TEXT':self.text.append((seg[1],seg[1]+seg[2],name,va))
        self.text.sort()
    def read(self,va,n):
        for a,s,o,m in self.maps:
            if a<=va<a+s:return m[o+va-a:o+va-a+n]
        raise KeyError(hex(va))
    def commands(self,va):
        n,size=struct.unpack('<II',self.read(va+16,8));raw=self.read(va+32,size);at=0
        for _ in range(n):
            c,l=struct.unpack_from('<II',raw,at);yield c,raw[at:at+l];at+=l
    def segments(self,va):
        return [(r[8:24].rstrip(b'\0').decode(),*struct.unpack_from('<QQQQ',r,24)) for c,r in self.commands(va) if c==0x19]
    def symbols(self,va):
        if va in self.tables:return self.tables[va]
        link=next(s for s in self.segments(va) if s[0]=='__LINKEDIT');out=[]
        for c,r in self.commands(va):
            if c==2:
                so,n,st,ss=struct.unpack_from('<4I',r,8);raw=self.read(link[1]+so-link[3],16*n);strs=link[1]+st-link[3]
                for i in range(n):
                    x,t,_,_,v=struct.unpack_from('<IBBHQ',raw,16*i)
                    if t&0xe==0xe and not t&0xe0:out.append((v,strs+x))
        out.sort();self.tables[va]=out;return out
    def name(self,address):
        i=bisect.bisect(self.text,(address+1,))-1
        if i<0 or address>=self.text[i][1]:return '?'
        _,_,path,va=self.text[i];syms=self.symbols(va);j=bisect.bisect(syms,(address,1<<64))-1
        label='?'
        if j>=0:
            raw=self.read(syms[j][1],400);label=raw.split(b'\0')[0].decode(errors='replace')+f'+{address-syms[j][0]:#x}'
        return f'{path.rsplit("/",1)[-1]} {label}'
if __name__=='__main__':
    a=sys.argv[1:];slide=0
    if a[:1]==['--slide']:slide=int(a[1],16);a=a[2:]
    c=Cache()
    for x in a:print(x,hex(int(x,16)-slide),c.name(int(x,16)-slide))
