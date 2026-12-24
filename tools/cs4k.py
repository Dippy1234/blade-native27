"""The 4 KiB page checksums of the Intel library cache, made once (build/cs4k/blade-cs4k).

Apple signs the cache in 16 KiB blocks; the Intel kernel checks 4 KiB pages. patches/0004 therefore read all 6.9 GB at every start: 12 seconds.
Here every block is first compared with its signed checksum, and the file's own cdhash is checked, then its four page checksums are written down.
The start-up arguments carry the checksum of the file's first page (blade-cs4k=), and that page the checksum of each part: rootprobe/cs4k.h
takes a part only if all of it fits, for exactly that cdhash. Another macOS has other cdhashes: then the kernel works them out as before.
"""
import ctypes,hashlib,os,struct,sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
OUT=Path('build/cs4k/blade-cs4k');MAGIC=b'BLCS4K01'
ENTRY=struct.Struct('<20sIQQQ32s16x');CHUNK=1<<22
def require(ok,why):
    if not ok:raise SystemExit('STOPPED: '+why)
def directory(path):
    """The code directory of a cache file: (cdhash, end of the signed part, the blocks' checksums)."""
    with open(path,'rb') as f:
        head=f.read(4096);require(head[:7]==b'dyld_v1','not a library cache: '+str(path))
        at,size=struct.unpack_from('<QQ',head,0x28);f.seek(at);sig=f.read(size)
    magic,_,n=struct.unpack_from('>III',sig,0);require(magic==0xfade0cc0,'no signature')
    found=[]
    for i in range(n):
        kind,off=struct.unpack_from('>II',sig,12+8*i)
        if struct.unpack_from('>I',sig,off)[0]==0xfade0c02:found.append((kind,off))
    require(len(found)==1 and found[0][0]==0,'more than one code directory')
    cd=sig[found[0][1]:];length=struct.unpack_from('>I',cd,4)[0];cd=cd[:length]
    version,_,hashes=struct.unpack_from('>III',cd,8);slots,limit=struct.unpack_from('>II',cd,28);hsize,htype,_,shift=struct.unpack_from('4B',cd,36)
    require((hsize,htype,shift)==(32,2,14) and slots==(limit+16383)>>14 and limit==at,'another kind of signature')
    if version>=0x20100:require(struct.unpack_from('>I',cd,44)[0]==0,'scattered')
    if version>=0x20300:require(struct.unpack_from('>Q',cd,56)[0] in (0,limit),'another length')
    return hashlib.sha256(cd).digest()[:20],limit,cd[hashes:hashes+32*slots]
def part(job):
    path,start,end,signed,_=job;out=bytearray();h=hashlib.sha256
    with open(path,'rb') as f:
        f.seek(start)
        while start<end:
            data=memoryview(f.read(min(CHUNK,end-start)));require(len(data)==min(CHUNK,end-start),'short read')
            for a in range(0,len(data),16384):
                block=data[a:a+16384];k=(start+a)>>14
                require(h(block).digest()==signed[32*k-job[4]:32*k-job[4]+32],f'{path}: block {k} does not fit Apple\'s signature')
                for b in range(0,len(block),4096):out+=h(block[b:b+4096]).digest()
            start+=len(data)
    return bytes(out)
def caches(dyld):
    return sorted(p for p in Path(dyld).glob('dyld_shared_cache_x86_64*') if p.suffix not in ('.map','.atlas','.symbols') and p.stat().st_size>1<<20)
def make(files,out=OUT,workers=6):
    entries=b'';body=[];at=4096
    with ProcessPoolExecutor(workers) as pool:
        for path in files:
            cdhash,limit,signed=directory(path);step=64<<20
            jobs=[(str(path),s,min(s+step,limit),signed[32*(s>>14):32*((min(s+step,limit)+16383)>>14)],32*(s>>14)) for s in range(0,limit,step)]
            data=b''.join(pool.map(part,jobs));require(len(data)==32*((limit+4095)>>12),'length')
            entries+=ENTRY.pack(cdhash,32,limit,at,len(data),hashlib.sha256(data).digest());body.append(data);pad=-len(data)%4096;body.append(bytes(pad));at+=len(data)+pad
            print(path.name,cdhash.hex(),limit>>20,'MB: every block fits',flush=True)
    head=MAGIC+struct.pack('<II',len(files),0)+entries;require(len(head)<=4096,'too many files');head=head.ljust(4096,b'\0')
    out=Path(out);out.parent.mkdir(parents=True,exist_ok=True);new=out.with_suffix('.new');new.write_bytes(head+b''.join(body));new.replace(out)
    out.with_suffix('.sha256').write_text(hashlib.sha256(head).hexdigest()+'\n');return hashlib.sha256(head).hexdigest()
if __name__=='__main__':
    base=Path(sys.argv[1] if len(sys.argv)>1 else '/System/Volumes/Preboot/Cryptexes-26C91/Rosetta/System')
    print(make(caches(base/'Library/dyld')+caches(base/'DriverKit/System/Library/dyld')),OUT.stat().st_size>>20,'MB')
