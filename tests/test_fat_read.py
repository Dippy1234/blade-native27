"""tools/fat_read.py on a FAT32 image made here: long names, scattered files, deleted entries, and config.plist left alone."""
import random,struct,subprocess,sys,tempfile,unittest
from pathlib import Path
SECTOR,PER,RESERVED,FAT=512,8,32,64
class Image:
    def __init__(self):
        self.table={0:0x0ffffff8,1:0x0fffffff};self.data={};self.free=list(range(3,8000));random.Random(1).shuffle(self.free);self.n=0
    def store(self,b,first=None):
        size=SECTOR*PER;parts=[b[i:i+size].ljust(size,b'\0') for i in range(0,len(b),size)] or [bytes(size)]
        chain=[first or self.free.pop()]+[self.free.pop() for _ in parts[1:]]
        for c,p,nxt in zip(chain,parts,chain[1:]+[0x0fffffff]):self.data[c]=p;self.table[c]=nxt
        return chain[0]
    def entry(self,name,attr,start,size):
        self.n+=1;short=f'F{self.n:07d}BIN'.encode();u=(name+'\0').encode('utf-16le');u+=b'\xff'*(-len(u)%26);k=len(u)//26;out=b''
        for i in range(k,0,-1):
            p=u[26*(i-1):26*i];out+=bytes([i|(0x40 if i==k else 0)])+p[:10]+b'\x0f\0\0'+p[10:22]+b'\0\0'+p[22:]
        return out+short+bytes([attr])+bytes(8)+struct.pack('<HHHHI',start>>16,0,0,start&0xffff,size)
    def folder(self,tree,first=None):
        d=b'\xe5'+b'X'*31
        for name,v in tree.items():
            d+=self.entry(name,16,self.folder(v),0) if isinstance(v,dict) else self.entry(name,32,self.store(v) if v else 0,len(v))
        return self.store(d+bytes(32),first)
    def bytes(self,tree):
        self.folder(tree,2);boot=bytearray(512);struct.pack_into('<HBHB',boot,11,SECTOR,PER,RESERVED,2);struct.pack_into('<I',boot,36,FAT);struct.pack_into('<I',boot,44,2);boot[510:]=b'\x55\xaa'
        t=bytearray(FAT*SECTOR)
        for c,v in self.table.items():struct.pack_into('<I',t,4*c,v)
        out=bytearray(bytes(boot).ljust(RESERVED*SECTOR,b'\0')+t+t)+bytearray(8000*SECTOR*PER)
        for c,p in self.data.items():o=(RESERVED+2*FAT)*SECTOR+(c-2)*SECTOR*PER;out[o:o+len(p)]=p
        return bytes(out)
class Fat(unittest.TestCase):
    def test_copy(self):
        big=random.Random(2).randbytes(3_000_001);many={f'file with a long name {i}.txt':bytes([i])*i for i in range(200)}
        tree={'EFI':{'BOOT':{'BOOTx64.efi':b'b'},'OC':{'config.plist':b'SECRET','Kexts':{'AppleALC.kext':{'Contents':{'Info.plist':b'i'*5000,'MacOS':{'AppleALC':big}}},'config-old.plist':b'SECRET','Many':many},'ACPI':{'SSDT-HDEF.aml':b'aml'}}}}
        with tempfile.TemporaryDirectory() as t:
            t=Path(t);(t/'img').write_bytes(Image().bytes(tree))
            r=subprocess.run([sys.executable,'-I','tools/fat_read.py',t/'img',t/'out'],capture_output=True,text=True)
            self.assertEqual(r.returncode,0,r.stderr);oc=t/'out/EFI/OC'
            self.assertEqual((oc/'Kexts/AppleALC.kext/Contents/MacOS/AppleALC').read_bytes(),big)
            for n,b in many.items():self.assertEqual((oc/'Kexts/Many'/n).read_bytes(),b)
            self.assertEqual(sum(p.is_file() for p in (t/'out').rglob('*')),203)
            self.assertFalse([p for p in (t/'out').rglob('*') if p.is_file() and b'SECRET' in p.read_bytes()])
            (t/'bad').write_bytes(bytes(8192))
            self.assertNotEqual(subprocess.run([sys.executable,'-I','tools/fat_read.py',t/'bad',t/'o2'],capture_output=True).returncode,0)
if __name__=='__main__':unittest.main()
