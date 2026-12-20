"""Narrow read-only parser for the 26B131 restore and grouped research containers."""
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

def system(f,offset,size,used=False):
    """used: macOS has run from it, and may have added volumes of its own (Update, Recovery)."""
    require(offset>=0 and offset%BLOCK==0 and size%BLOCK==0 and offset+size<=f.seek(0,os.SEEK_END))   # works for a partition too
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
    require(checkpoint and max(checkpoint)[0]>=field(sb,16))
    latest=max(checkpoint)[2]
    if field(sb,16)==field(latest,16):
        require(latest[8:984]==sb[8:984] and latest[992:]==sb[992:])
    require(latest[32:88]==sb[32:88] and latest[104:128]==sb[104:128])
    require(max(checkpoint)[1]==start+(field(latest,136,'I')+field(latest,140,'I')-1)%slots)
    sb=max(checkpoint)[2]
    xid=field(sb,16)
    limit=field(sb,180,'I')
    require(0<limit<=100)
    volumes=[x for x in struct.unpack_from(f'<{limit}Q',sb,184) if x]
    require((len(volumes) in (1,4) or used and 4<len(volumes)<=16) and len(set(volumes))==len(volumes))
    def physical(i,kind):
        b=read(i,kind)
        require(field(b,8)==i and 0<field(b,16)<=xid)
        return b
    om=physical(field(sb,160),0x4000000b)
    tree=physical(field(om,48),0x40000002)
    require(field(tree,28,'I')==11 and struct.unpack_from('<HHIHH',tree,32)==(7,0,len(volumes),0,448))
    by_role={}
    for i in range(len(volumes)):
        k,v=struct.unpack_from('<HH',tree,56+i*4)
        require(504+k+16<=4056-v and v>=16)
        oid,tx=struct.unpack_from('<QQ',tree,504+k)
        flags,length,block=struct.unpack_from('<IIQ',tree,4056-v)
        require(oid in volumes and 0<tx<=xid and flags==0 and length==BLOCK)
        vol=read(block,13)
        require(vol[32:36]==b'APSB' and field(vol,8)==oid and field(vol,16)==tx)
        slot=field(vol,36,'I')
        require(slot<limit and field(sb,184+slot*8)==oid)
        role=field(vol,964,'H')
        require(role not in by_role and any(vol[240:256]) and any(sb[72:88]))
        by_role[role]=dict(block=block,uuid=str(uuid.UUID(bytes=vol[240:256])).upper(),
                           group=str(uuid.UUID(bytes=vol[1008:1024])).upper(),tx=tx)
    require(set(by_role) in ({1},{1,64,16,8}) or used and set(by_role)>{1,64,16,8})
    root=by_role[1]
    result=dict(role='System',volume=root['uuid'],container=str(uuid.UUID(bytes=sb[72:88])).upper(),
                grouped=bool(uuid.UUID(root['group']).int),xid=xid,volume_block=root['block'],
                checkpoint=max(checkpoint)[1],size=size)
    if len(volumes)>1:
        require(result['grouped'] and root['group']==by_role[64]['group']==by_role[64]['uuid'])
        require(len({r['uuid'] for r in by_role.values()})==len(volumes))
        require(not any(uuid.UUID(by_role[r]['group']).int for r in (8,16)))
        result['members']={name:by_role[r] for name,r in [('Data',64),('Preboot',16),('VM',8)]}
    return result
