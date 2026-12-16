"""Narrow read-only parser for the single-volume 26B131 APFS restore image."""
import os,stat,struct,uuid
from inspect_macho import require

BLOCK=4096

def field(data,pos,fmt='Q'):
    return struct.unpack_from('<'+fmt,data,pos)[0]

def checked(data):
    require(len(data)==BLOCK)
    a=b=0
    for word in struct.unpack_from('<1022I',data,8):
        a+=word
        b+=a
    m=0xffffffff
    low=m-(a+b)%m
    require(data[:8]==struct.pack('<II',low,m-(a+low)%m))
    return data

def regular(path):
    require(stat.S_ISREG(path.lstat().st_mode))
    f=os.fdopen(os.open(path,os.O_RDONLY|os.O_NONBLOCK|os.O_NOFOLLOW),'rb')
    require(stat.S_ISREG(os.fstat(f.fileno()).st_mode))
    return f

def system(f,offset,size):
    require(offset>=0 and offset%BLOCK==0 and size%BLOCK==0 and offset+size<=os.fstat(f.fileno()).st_size)
    count=size//BLOCK
    def read(i,kind):
        require(0<=i<count)
        f.seek(offset+i*BLOCK)
        data=checked(f.read(BLOCK))
        require(field(data,24,'I')==kind)
        return data
    sb=read(0,0x80000001)
    require(sb[32:36]==b'NXSB' and field(sb,36,'I')==BLOCK and field(sb,40)==count)
    start=field(sb,112)
    slots=field(sb,104,'I')
    require(0<slots<=1024 and 0<start<=count-slots)
    checkpoint=[]
    for i in range(start,start+slots):
        f.seek(offset+i*BLOCK)
        data=f.read(BLOCK)
        if data[32:36]==b'NXSB':
            checked(data)
            require(data[72:88]==sb[72:88] and field(data,24,'I')==0x80000001)
            checkpoint.append((field(data,16),i,data))
    require(checkpoint and max(checkpoint)[2][8:984]==sb[8:984] and max(checkpoint)[2][992:]==sb[992:])
    sb=max(checkpoint)[2]
    xid=field(sb,16)
    limit=field(sb,180,'I')
    require(0<limit<=100)
    volumes=[x for x in struct.unpack_from(f'<{limit}Q',sb,184) if x]
    require(len(volumes)==1)
    def physical(i,kind):
        b=read(i,kind)
        require(field(b,8)==i and 0<field(b,16)<=xid)
        return b
    om=physical(field(sb,160),0x4000000b)
    tree=physical(field(om,48),0x40000002)
    require(field(tree,28,'I')==11 and struct.unpack_from('<HHIHH',tree,32)==(7,0,1,0,448))
    k,v=struct.unpack_from('<HH',tree,56)
    require(504+k+16<=4056-v and v>=16)
    oid,tx=struct.unpack_from('<QQ',tree,504+k)
    flags,length,block=struct.unpack_from('<IIQ',tree,4056-v)
    require(oid==volumes[0] and 0<tx<=xid and flags==0 and length==BLOCK)
    vol=read(block,13)
    require(vol[32:36]==b'APSB' and field(vol,8)==oid and field(vol,16)==tx)
    require(field(vol,964,'H')==1 and any(vol[240:256]) and any(sb[72:88]))
    return dict(role='System',volume=str(uuid.UUID(bytes=vol[240:256])).upper(),
                container=str(uuid.UUID(bytes=sb[72:88])).upper(),grouped=any(vol[1008:1024]),
                xid=xid,volume_block=block,checkpoint=max(checkpoint)[1],size=size)
