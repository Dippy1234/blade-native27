#!/usr/bin/env python3
"""The pack for rootprobe/translator_view.h: for each ARM-only program, the Intel slice and where it goes. Apple's bytes are not in it."""
import struct
FAT=0xcafebabe;X86=0x01000007;ARM=0x0100000c;ALIGN=1<<14

def fnv(b):
    h=0xcbf29ce484222325
    for c in b:h=((h^c)*0x100000001b3)&(1<<64)-1
    return h

def parts(data):
    """[(cpu, subtype, offset, size)] of a thin or universal program."""
    if data[:4]==b'\xcf\xfa\xed\xfe':
        cpu,sub=struct.unpack_from('<II',data,4);return [(cpu,sub,0,len(data))]
    magic,n=struct.unpack_from('>II',data)
    if magic!=FAT or not 0<n<16:raise ValueError('not a program')
    return [struct.unpack_from('>IIII',data,8+20*i) for i in range(n)]

def view(own,stub):
    """(size of the view, pieces, header): the file hao_fat.combine() would write, as places in Apple's file and in the stub."""
    slices=parts(own)
    if any(s[0]==X86 for s in slices) or not any(s[0]==ARM for s in slices):raise ValueError('not an ARM-only program')
    (cpu,sub,_,size),=parts(stub)
    if cpu!=X86:raise ValueError('the stub is not Intel code')
    rows=[(c,s,z,('file',o)) for c,s,o,z in slices]+[(cpu,sub,size,('stub',0))]
    at=ALIGN;header=struct.pack('>II',FAT,len(rows));pieces=[]
    for c,s,z,(kind,o) in rows:
        at=(at+ALIGN-1)//ALIGN*ALIGN
        header+=struct.pack('>IIIII',c,s,at,z,14);pieces.append((at,kind,o,z));at+=z
    return at,pieces,header

def pack(items):
    """items: (path, Apple's file, stub)."""
    entries=[];pieces=[];paths=bytearray();blob=bytearray();seen={}
    def put(b):
        if b not in seen:
            blob.extend(bytes(-len(blob)%16));seen[b]=len(blob);blob.extend(b)
        return seen[b]
    for path,own,stub in items:
        size,rows,header=view(own,stub);name=path.encode();first=len(pieces)
        pieces.append((0,put(header),len(header),1))
        for at,kind,o,z in rows:pieces.append((at,o,z,0) if kind=='file' else (at,put(stub),z,1))
        entries.append((fnv(name),len(own),size,len(paths),len(name),first,len(pieces)-first));paths+=name
    entries.sort()
    if len({e[0] for e in entries})!=len(entries):raise ValueError('two paths with one hash')
    base=40+len(entries)*40+len(pieces)*32;start=(base+len(paths)+15)//16*16
    out=struct.pack('<8sIIQQQ',b'BLTRPK01',len(entries),len(pieces),base,start,start+len(blob))
    out+=b''.join(struct.pack('<QQQIIII',*e) for e in entries)+b''.join(struct.pack('<QQQII',a,f,z,k,0) for a,f,z,k in pieces)
    return out+paths+bytes(start-base-len(paths))+blob
