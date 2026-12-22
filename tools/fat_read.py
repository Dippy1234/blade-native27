"""Copies the Kexts and ACPI folders out of a FAT32 partition by reading it directly, for when macOS cannot mount it.
usage: fat_read.py DEVICE-OR-IMAGE FOLDER. The source is opened for reading only. A config*.plist is never read."""
import os,struct,sys
from pathlib import Path

class Fat:
    def __init__(self,path):
        self.fd=os.open(path,os.O_RDONLY)
        b=self.at(0,512)
        self.sector,self.per,reserved,fats=struct.unpack_from('<HBHB',b,11)
        size=struct.unpack_from('<I',b,36)[0];self.root=struct.unpack_from('<I',b,44)[0]
        if b[510:512]!=b'\x55\xaa' or self.sector not in (512,1024,2048,4096) or not self.per or not size:raise SystemExit('STOPPED: this is not a FAT32 drive')
        self.cluster=self.sector*self.per;self.data=(reserved+fats*size)*self.sector
        self.table=self.at(reserved*self.sector,size*self.sector)
    def at(self,offset,count):                      # a raw disk wants whole blocks
        a=offset&~4095;end=(offset+count+4095)&~4095;out=bytearray()
        while a+len(out)<end:
            part=os.pread(self.fd,min(1<<20,end-a-len(out)),a+len(out))
            if not part:break
            out+=part
        return bytes(out[offset-a:offset-a+count])
    def read(self,first,size=None):
        out=bytearray();c=first;seen=0
        while 2<=c<0x0ffffff7 and (size is None or len(out)<size):
            out+=self.at(self.data+(c-2)*self.cluster,self.cluster)
            c=struct.unpack_from('<I',self.table,4*c)[0]&0x0fffffff;seen+=1
            if seen>len(self.table)//4:raise SystemExit('STOPPED: the drive has a damaged file list')
        if size is not None and len(out)<size:raise SystemExit('STOPPED: a file on the drive is damaged')
        return bytes(out if size is None else out[:size])
    def list(self,first):
        long={}
        d=self.read(first)
        for o in range(0,len(d),32):
            e=d[o:o+32]
            if e[0]==0:break
            if e[0]==0xe5:long={};continue
            if e[11]==0x0f:long[e[0]&0x1f]=e[1:11]+e[14:26]+e[28:32];continue
            if e[11]&8:long={};continue
            if long:name=b''.join(long[k] for k in sorted(long)).decode('utf-16le','replace').split('\0')[0]
            else:
                base,ext=e[:8].decode('cp437').rstrip(),e[8:11].decode('cp437').rstrip()
                if e[12]&8:base=base.lower()
                if e[12]&16:ext=ext.lower()
                name=base+('.'+ext if ext else '')
            long={}
            if name in ('.','..') or '/' in name:continue
            yield name,bool(e[11]&16),struct.unpack_from('<H',e,20)[0]<<16|struct.unpack_from('<H',e,26)[0],struct.unpack_from('<I',e,28)[0]

def private(name):return name.lower().startswith('config') and name.lower().endswith('.plist')
def copy(fat,first,to):
    n=0;to.mkdir(parents=True,exist_ok=True)
    for name,folder,start,size in fat.list(first):
        if folder:n+=copy(fat,start,to/name)
        elif not private(name):(to/name).write_bytes(fat.read(start,size) if size else b'');n+=1
    return n
def find(fat,first,path,to,depth=0):
    n=0
    for name,folder,start,_ in list(fat.list(first)):
        if not folder:continue
        if name.lower() in ('kexts','acpi'):
            k=copy(fat,start,to/path/name);print(f'copied {path/name} ({k} files)');n+=1
        elif depth<4:n+=find(fat,start,path/name,to,depth+1)
    return n
if __name__=='__main__':
    fat=Fat(sys.argv[1])
    if not find(fat,fat.root,Path(),Path(sys.argv[2])):
        print('On it:',', '.join(n for n,*_ in fat.list(fat.root)));raise SystemExit('STOPPED: no Kexts folder was found on it')
