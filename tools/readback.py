"""Walk the fallback path from an existing regular GPT image, read only."""
from inspect_macho import require
from pe import verify
import struct,sys,stat,os,hashlib
from pathlib import Path
def check(path,binary=Path('build/EFI/BOOT/BOOTX64.EFI')):
    require(stat.S_ISREG(path.lstat().st_mode))
    with os.fdopen(os.open(path,os.O_RDONLY|os.O_NOFOLLOW|os.O_NONBLOCK),'rb') as f:
        length=os.fstat(f.fileno()).st_size
        def read(p,n):
            require(0<=p<=p+n<=length and n<=65536)
            f.seek(p)
            return f.read(n)
        require(read(512,8)==b'EFI PART')
        table=struct.unpack('<Q',read(584,8))[0]*512
        first,last=struct.unpack('<QQ',read(table+32,16))
        base=first*512
        bpb=read(base,512)
        require(bpb[510:]==b'\x55\xaa' and bpb[11:14]==b'\0\2\1')
        fat=base+512*struct.unpack_from('<H',bpb,14)[0]
        start=fat+512*bpb[16]*struct.unpack_from('<I',bpb,36)[0]
        def cluster(c):
            require(2<=c and start+(c-1)*512<=(last+1)*512)
            return read(start+(c-2)*512,512)
        c=struct.unpack_from('<I',bpb,44)[0]
        for name in (b'EFI        ',b'BOOT       ',b'BOOTX64 EFI'):
            directory=cluster(c)
            entry,=[directory[i:i+32] for i in range(0,512,32) if directory[i:i+11]==name]
            c,n=struct.unpack_from('<HI',entry,26)
        require(0<n<=1048576)
        data=bytearray()
        seen=set()
        while len(data)<n:
            require(c not in seen)
            seen.add(c)
            data.extend(cluster(c))
            require(fat+4*c+4<=start)
            c=struct.unpack('<I',read(fat+4*c,4))[0]&0xfffffff
        require(c>=0xffffff8)
        data=data[:n]
        verify(data)
        require(data==binary.read_bytes())
        print('EFI/BOOT/BOOTX64.EFI',hashlib.sha256(data).hexdigest())
if __name__=='__main__':check(*map(Path,sys.argv[1:]))
