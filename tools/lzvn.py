"""Bounded decoder for independent 64 KiB blocks in type 8 decmpfs forks."""
import struct
from inspect_macho import require

def decode(src,size):
    require(0<size<=65536 and 0<len(src)<=65537)
    if src[0]==6 and len(src)==size+1:
        return src[1:]
    out=bytearray()
    pos=distance=0
    while pos<len(src):
        op=src[pos]
        pos+=1
        if op==6:
            require(len(src)>=pos+7 and len(out)==size)
            return bytes(out)
        if op in (14,22):continue
        require(op>>4 not in (7,13))
        literal=match=0
        if op>=224:
            count=op&15
            if not count:
                require(pos<len(src))
                count=16+src[pos]
                pos+=1
            if op>=240:match=count
            else:literal=count
        elif 160<=op<192:
            require(pos+2<=len(src))
            word=src[pos]+256*src[pos+1]
            pos+=2
            literal=(op>>3)&3
            match=3+4*(op&7)+(word&3)
            distance=word>>2
        else:
            literal=op>>6
            match=3+((op>>3)&7)
            high=op&7
            if high==6:require(op>=64)
            elif high==7:
                require(pos+2<=len(src))
                distance=src[pos]+256*src[pos+1]
                pos+=2
            else:
                require(pos<len(src))
                distance=256*high+src[pos]
                pos+=1
        require(pos+literal<=len(src) and len(out)+literal+match<=size)
        out.extend(src[pos:pos+literal])
        pos+=literal
        if match:
            require(0<distance<=len(out))
            n=min(match,distance)
            pattern=out[len(out)-distance:len(out)-distance+n]
            out.extend((pattern*((match+n-1)//n))[:match])
    raise ValueError('missing LZVN terminator')

def fork(data,size):
    require(0<size<=64<<20)
    count=(size+65535)//65536
    require(4*(count+1)<=len(data))
    offsets=struct.unpack_from('<%dI'%(count+1),data)
    require(offsets[0]==4*(count+1) and offsets[-1]==len(data))
    for j,(lo,hi) in enumerate(zip(offsets,offsets[1:])):
        require(0<hi-lo<=65537 and hi<=len(data))
        yield decode(data[lo:hi],min(65536,size-j*65536))
