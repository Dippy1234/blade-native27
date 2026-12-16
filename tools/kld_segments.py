"""Apply libsa/conf/Makefile.template segment names to the Intel bootstrap object."""
import struct
from inspect_macho import require

def sections(data):
    require(len(data)>=32)
    magic,cpu,_,kind,n,size=struct.unpack_from('<6I',data)
    require((magic,cpu,kind)==(0xfeedfacf,0x1000007,1) and 32+size<=len(data))
    pos=32
    for _ in range(n):
        require(pos+8<=32+size)
        cmd,length=struct.unpack_from('<II',data,pos)
        require(length>=8 and pos+length<=32+size)
        if cmd==25:
            require(length>=72)
            count,=struct.unpack_from('<I',data,pos+64)
            require(length==72+80*count)
            for off in range(pos+72,pos+length,80):
                name,seg,sz,flags=struct.unpack_from('<16s16s8xQ16xI',data,off)
                if not flags & 0x02000000:
                    yield off,name.rstrip(b'\0'),seg.rstrip(b'\0'),sz
        pos+=length
    require(pos==32+size)

def bootstrap(data):
    result=bytearray(data)
    found=set()
    for off,name,seg,size in sections(data):
        require(seg in (b'__TEXT',b'__DATA',b'__DATA_CONST'))
        target=b'__KLD' if seg==b'__TEXT' else b'__KLDDATA'
        result[off+16:off+32]=target.ljust(16,b'\0')
        if name in (b'__mod_init_func',b'__mod_term_func'):
            require(size==8 and target==b'__KLDDATA')
            found.add(name)
    require(len(found)==2)
    return result
