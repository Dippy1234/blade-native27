"""Bounded offline inspection of selected files in the unencrypted Blade APFS group."""
import struct
from functools import lru_cache
from apfs_system import BLOCK,checked,field,require

MASK=(1<<60)-1

class Volume:
    def __init__(self,f,start,size,block):
        self.f,self.start,self.size=f,start,size
        self.records=lru_cache(256)(self.records)
        self.resolve=lru_cache(512)(self.resolve)
        self.block=lru_cache(256)(self._block)
        sup=self.block(block)
        require(sup[32:36]==b'APSB')
        self.xid=field(sup,16)
        om=self.block(field(sup,128))
        require(field(om,24,'I')==0x4000000b)
        self.omap=field(om,48)
        self.root=field(sup,136)
        self.hashed=bool(field(sup,56)&9)

    def _block(self,n):
        require(0<n<self.size//BLOCK)
        self.f.seek(self.start+n*BLOCK)
        return checked(self.f.read(BLOCK))

    def node(self,number,omap,level):
        b=self.block(number)
        flags,l,n,skip,toc=struct.unpack_from('<HHIHH',b,32)
        require(l<=8 and (level is None or level==l) and 0<n<=512)
        require(bool(flags&1)==(level is None) and bool(flags&2)==(l==0) and bool(flags&4)==omap)
        require(field(b,28,'I')==(11 if omap else 14) and 0<field(b,16)<=self.xid)
        table=56+skip
        base=table+toc
        end=BLOCK-(40 if flags&1 else 0)
        require(base<end and toc>=n*(4 if omap else 8))
        rows=[]
        for i in range(n):
            if omap:
                k,v=struct.unpack_from('<HH',b,table+4*i)
                ks,vs=16,8 if l else 16
            else:k,ks,v,vs=struct.unpack_from('<4H',b,table+8*i)
            require(ks>=8 and vs<=v and base+k+ks<=end-v)
            rows.append((b[base+k:base+k+ks],b[end-v:end-v+vs]))
        return l,rows

    def resolve(self,oid):
        block,level=self.omap,None
        while True:
            l,rows=self.node(block,True,level)
            eligible=[(struct.unpack('<QQ',k),v) for k,v in rows if struct.unpack('<QQ',k)<=(oid,self.xid)]
            require(eligible)
            (key,tx),value=max(eligible)
            if not l:
                flags,n,block=struct.unpack('<IIQ',value)
                require(key==oid and not(flags&1) and n==BLOCK)
                b=self.block(block)
                require(field(b,8)==oid and field(b,16)==tx)
                return block
            block,level=field(value,0),l-1

    def records(self,ino,kind):
        def walk(oid,level=None):
            require(oid not in visited and len(visited)<512)
            visited.add(oid)
            l,rows=self.node(self.resolve(oid),False,level)
            keys=[(field(k,0)&MASK,field(k,0)>>60) for k,v in rows]
            require(keys==sorted(keys))
            for i,(k,v) in enumerate(rows):
                if not l:
                    if keys[i]==(ino,kind):yield k,v
                elif keys[i]<=(ino,kind) and (i+1==len(rows) or keys[i+1]>=(ino,kind)):
                    yield from walk(field(v,0),l-1)
        visited=set()
        return list(walk(self.root))

    def lookup(self,path):
        ino=2
        for component in path.split('/'):
            require(component not in ('','.','..'))
            hits=[]
            for k,v in self.records(ino,9):
                start=12 if self.hashed else 10
                require(len(k)>start and k[-1]==0 and len(v)>=18)
                if k[start:-1]==component.encode():hits.append(field(v,0))
            if not hits:raise FileNotFoundError(component)
            require(len(hits)==1)
            ino=hits[0]
        return ino

    def read(self,path,limit=64<<20):
        return b''.join(self.chunks(path,limit))

    def chunks(self,path,limit):
        ino=self.lookup(path)
        (_,inode),=self.records(ino,3)
        require(len(inode)>=96 and (field(inode,80,'H')&0xf000)==0x8000)
        count=field(inode,92,'H')
        pos=96+4*count
        size=None
        for i in range(count):
            kind,_,length=struct.unpack_from('<BBH',inode,96+i*4)
            require(pos+length<=len(inode))
            if kind==8:
                require(size is None and length>=8)
                size=field(inode,pos)
            pos+=(length+7)&~7
        if size is None:
            yield from self.compressed(ino,limit)
            return
        yield from self.extents(field(inode,8),size,limit)

    def compressed(self,ino,limit):
        from lzvn import fork
        attrs={}
        for key,val in self.records(ino,4):
            require(field(key,8,'H')==len(key)-10 and key[-1]==0 and key[10:] not in attrs)
            attrs[key[10:]]=val
        meta=attrs.get(b'com.apple.decmpfs\0',b'')
        ref=attrs.get(b'com.apple.ResourceFork\0',b'')
        require(len(meta)==20 and struct.unpack_from('<HH4sI',meta)==(2,16,b'fpmc',8))
        require(len(ref)==52 and struct.unpack_from('<HH',ref)==(1,48))
        size=field(meta,12)
        require(0<size<=min(limit,64<<20))
        data=b''.join(self.extents(field(ref,4),field(ref,12),65<<20))
        yield from fork(data,size)

    def extents(self,stream,size,limit):
        require(0<size<=limit)
        consumed=0
        for key,val in self.records(stream,8):
            if consumed>=size:break   # space reserved behind the end of a file that was growing
            n,physical=field(val,0)&((1<<56)-1),field(val,8)*BLOCK
            require(field(key,8)==consumed and 0<n and 0<physical<=self.size-n)
            self.f.seek(self.start+physical)
            require(n%BLOCK==0)
            remaining=min(n,size-consumed)
            while remaining:
                part=self.f.read(min(remaining,1<<20))
                require(part)
                remaining-=len(part)
                yield part
            consumed+=n
        require(size<=consumed)
