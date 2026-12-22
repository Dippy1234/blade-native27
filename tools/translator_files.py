#!/usr/bin/env python3
"""The translator's files for rootprobe/translator_files.h: hao's own files and one Intel slice for each ARM-only program.
python3 tools/translator_files.py OUT EMBED PACK     (hao's output folder, the folder of slices with manifest.json, the pack to write)"""
import hashlib,json,os,struct,subprocess,sys,zlib
from pathlib import Path
FILE,FOLDER,STUB=1,2,3;PAGE=4096;SLICE=1<<30
HEAD=struct.Struct('<8sIIQQQ');ENTRY=struct.Struct('<QQQQIIIIIIII')

def fnv(stub,b):
    h=0xcbf29ce484222325^int(stub)
    for c in b:h=((h^c)*0x100000001b3)&(1<<64)-1
    return h

def slice_facts(b):
    """(processor, its subtype, where the signature is, its size) of a thin Intel program."""
    magic,cpu,sub,kind,n,size=struct.unpack_from('<6I',b)
    if (magic,cpu,kind)!=(0xfeedfacf,0x01000007,2):raise ValueError('not an Intel program')
    at=32
    for _ in range(n):
        cmd,length=struct.unpack_from('<II',b,at)
        if cmd==0x1d:
            o,z=struct.unpack_from('<II',b,at+8)
            if o+z>len(b):raise ValueError('the signature is outside the file')
            return cpu,sub,o,z
        if length<8:raise ValueError('bad load command')
        at+=length
    raise ValueError('not signed')

def pack(files,stubs):
    """files: (path, mode, bytes, or None for a folder); stubs: (program's path, size of Apple's file, slice)."""
    rows=[];paths=bytearray();data=bytearray();seen={}
    def put(b):
        key=hashlib.sha256(b).digest()
        if key not in seen:data.extend(bytes(-len(data)%16));seen[key]=len(data);data.extend(b)
        return seen[key]
    def add(kind,path,mode,b,own=0,facts=(0,0,0,0)):
        name=path.encode();cpu,sub,sign,size=facts
        rows.append((fnv(kind==STUB,name),put(b),len(b),own,len(paths),len(name),kind,mode,sign,size,cpu,sub));paths.extend(name)
    for path,mode,b in files:add(FOLDER if b is None else FILE,path,mode,b or b'')
    for path,own,b in stubs:
        facts=slice_facts(b);head=struct.pack('>7I',0xcafebabe,1,facts[0],facts[1],SLICE,len(b),14)
        add(STUB,path,0o755,head+bytes(PAGE-len(head))+b,own,facts)
    rows.sort()
    if len({r[0] for r in rows})!=len(rows):raise ValueError('two paths with one hash')
    base=HEAD.size+len(rows)*ENTRY.size;start=(base+len(paths)+15)//16*16
    return HEAD.pack(b'BLTRFS01',len(rows),0,base,start,start+len(data))+b''.join(ENTRY.pack(*r) for r in rows)+paths+bytes(start-base-len(paths))+data

def collect(out,embed,sizes=None):
    """sizes: {path: size of Apple's file}; without it, the size recorded with the slices' manifest must be there."""
    files=[];folders=set()
    for p in sorted(out.rglob('*')):
        rel=p.relative_to(out).as_posix()
        if not p.is_file() or not rel.startswith(('usr/lib/','usr/libexec/')):continue
        files.append((rel,0o755 if p.suffix in ('.dylib','.thunks') or rel in ('usr/lib/dyld','usr/libexec/hao') else 0o644,p.read_bytes()))
        parent=rel.rsplit('/',1)[0]
        while parent.startswith('usr/lib/hao'):folders.add(parent);parent=parent.rsplit('/',1)[0]
    files+=[(f,0o755,None) for f in sorted(folders)]
    stubs=[]
    for x in json.loads((embed/'manifest.json').read_text())['files']:
        b=(embed/x['stub']).read_bytes()
        if hashlib.sha256(b).hexdigest()!=x['stub_sha256']:raise ValueError('damaged slice for '+x['path'])
        stubs.append((x['path'],(sizes or {}).get(x['path'],0),b))
    return files,stubs

def build(folder):
    """The object with the packed files for the kernel. Empty unless BLADE_TRANSLATOR=OUT:EMBED names hao's two folders."""
    where=os.environ.get('BLADE_TRANSLATOR');b=packed=b''
    if where:
        out,embed=map(Path,where.split(':'));b=pack(*collect(out,embed));packed=zlib.compress(b,9)
        if zlib.decompress(packed)!=b:raise ValueError('packing failed')
    blob=folder/'translator.z';blob.write_bytes(packed)
    names=''.join(f'\t.private_extern _blade_translator_{n}\n\t.globl _blade_translator_{n}\n\t.p2align 4\n_blade_translator_{n}:\n\t{v}\n'
                  for n,v in (('packed',f'.long {len(packed)}'),('size',f'.long {len(b)}'),('pack',f'.incbin "{blob.resolve()}"\n\t.long 0')))
    (folder/'translator_pack.S').write_text('\t.section __TEXT,__const\n'+names+'\t.subsections_via_symbols\n')
    obj=folder/'translator_pack.o'
    subprocess.run(['clang','-target','x86_64-apple-macosx26.0','-c',folder/'translator_pack.S','-o',obj],check=True)
    print(f'translator: {len(packed)/1e6:.1f} MB for {len(b)/1e6:.1f} MB of files' if b else 'translator: not in this kernel')
    return obj

if __name__=='__main__':
    files,stubs=collect(Path(sys.argv[1]),Path(sys.argv[2]))
    b=pack(files,stubs);Path(sys.argv[3]).write_bytes(b)
    print(f'{len(files)} files and folders, {len(stubs)} programs, {len(b)/1e6:.1f} MB, {len(zlib.compress(b,9))/1e6:.1f} MB compressed')
