"""A private copy of Apple's 27.3.1 system image that also holds an empty Data volume, both marked as one pair (volume group).
asr copies a pair as a pair; macOS does not let anyone pair an existing unsealed system volume, or write its links (firmlinks).
Only the two volume records change: the group ID, and the "inode numbers are shared in a group" flag on Data. No file of Apple's changes.
Make the copy with cp -c, add the volume with diskutil apfs addVolume DISK APFS Data -role D -nomount, eject, then run this on it."""
import os,sys,struct,uuid
B=4096
def fl(d):
    a=b=0
    for w in struct.unpack_from('<1022I',d,8):a+=w;b+=a
    m=0xffffffff;lo=m-(a+b)%m
    return struct.pack('<II',lo,m-(a+lo)%m)
def q(d,o,f='Q'):return struct.unpack_from('<'+f,d,o)[0]
def volumes(f):
    def rd(i):f.seek(i*B);return f.read(B)
    sb=rd(0);assert sb[32:36]==b'NXSB'
    st=q(sb,112);n=q(sb,104,'I')&0x7fffffff;best=None
    for i in range(st,st+n):
        d=rd(i)
        if d[32:36]==b'NXSB' and fl(d)==d[:8] and (best is None or q(d,16)>q(best,16)):best=d
    sb=best;om=rd(q(sb,160));out=[]
    want=[x for x in struct.unpack_from('<100Q',sb,184) if x]
    def walk(b):
        t=rd(b);assert fl(t)==t[:8]
        flags,lev,cnt,toff,tlen=struct.unpack_from('<HHIHH',t,32)
        base=56+toff+tlen;end=B-(40 if flags&1 else 0)
        for i in range(cnt):
            k,v=struct.unpack_from('<HH',t,56+toff+i*4)
            oid,x=struct.unpack_from('<QQ',t,base+k)
            if lev:yield from walk(q(t,end-v))
            else:yield oid,x,q(t,end-v+8)
    newest={}
    for oid,x,p in walk(q(om,48)):
        if oid in want and x>=newest.get(oid,(0,0))[0]:newest[oid]=(x,p)
    for oid,(x,p) in newest.items():
        d=rd(p);assert d[32:36]==b'APSB' and fl(d)==d[:8]
        out.append((p,d))
    return q(sb,16),out
p=sys.argv[1]
with open(p,'r+b') as f:
    _,v=volumes(f);r={q(d,964,'H'):(b,d) for b,d in v}
    assert set(r)=={1,0x40} and len(v)==2
    g=r[0x40][1][240:256]
    for b,d in r.values():
        assert d[1008:1024] in (bytes(16),g)
        d=bytearray(d);d[1008:1024]=g;d[40:48]=struct.pack('<Q',q(d,40)|0x10);d[:8]=fl(d);f.seek(b*B);f.write(d)
    f.flush();os.fsync(f.fileno())
print('group',uuid.UUID(bytes=g))
