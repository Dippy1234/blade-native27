"""The library cache's page checksums: tools/cs4k.py makes them only from what fits the signature, and the kernel's reader refuses any change."""
import hashlib,os,random,struct,subprocess,sys,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'tools'))
import cs4k
def cache(path,size,seed):
    data=bytearray(random.Random(seed).randbytes(size));data[:16]=b'dyld_v1  x86_64\0';struct.pack_into('<QQ',data,0x28,size,0)
    def cd():
        slots=b''.join(hashlib.sha256(data[a:a+16384]).digest() for a in range(0,size,16384));n=len(slots)//32
        head=struct.pack('>IIIIIIIII4BI',0xfade0c02,88+len(slots),0x20400,2,88,0,0,n,size,32,2,0,14,0)
        return head.ljust(88,b'\0')+slots
    sig=lambda:struct.pack('>IIIII',0xfade0cc0,20+len(cd()),1,0,20)+cd()
    struct.pack_into('<QQ',data,0x28,size,len(sig()));s=sig();path.write_bytes(data+s)
    return hashlib.sha256(s[20:]).hexdigest()[:40],hashlib.sha256(b''.join(hashlib.sha256(data[a:a+4096]).digest() for a in range(0,size,4096))).hexdigest()
class PageChecksums(unittest.TestCase):
    def setUp(self):
        t=tempfile.TemporaryDirectory();self.addCleanup(t.cleanup);self.d=Path(t.name);self.exe=self.d/'t'
        subprocess.run([os.environ.get('MAC_CLANG','mac-clang'),'-O1','-fsanitize=address,undefined','-Wno-everything',str(ROOT/'tests/cs4k.c'),'-o',str(self.exe)],check=True)
        self.sizes=(16384*9+5000,16384*4);self.files=[self.d/'a',self.d/'b'];self.want=[cache(f,s,i) for i,(f,s) in enumerate(zip(self.files,self.sizes))]
    def ask(self,arg,cd,limit,file=None):
        r=subprocess.run([self.exe,file or self.d/'out',arg,cd,str(limit)],capture_output=True,text=True,timeout=30);self.assertEqual(r.returncode,0,r.stdout+r.stderr);return r.stdout.strip()
    def test_all(self):
        out=self.d/'out';arg=cs4k.make(self.files,out,2)
        for (cd,sums),size in zip(self.want,self.sizes):self.assertEqual(self.ask(arg,cd,size),sums)
        cd,sums=self.want[0];size=self.sizes[0];good=out.read_bytes()
        self.assertEqual(self.ask(arg,cd,size-4096),'no');self.assertEqual(self.ask(arg,'00'*20,size),'no')
        for bad in ('',arg[:-1],arg+'0','0'*64,arg.upper()):self.assertEqual(self.ask(bad,cd,size),'no')
        self.assertEqual(self.ask(arg,cd,size,self.d/'missing'),'no')
        for at in (0,8,20,50,60,4095,4096,4096+32*30):               # one bit anywhere: head, list, checksums
            b=bytearray(good);b[at]^=1;out.write_bytes(b);self.assertEqual(self.ask(arg,cd,size),'no',at)
        out.write_bytes(good[:4096+100]);self.assertEqual(self.ask(arg,cd,size),'no')
    def test_a_changed_cache_is_refused(self):
        b=bytearray(self.files[0].read_bytes());b[16384*5+77]^=1;self.files[0].write_bytes(b)
        with self.assertRaises((SystemExit,Exception)):cs4k.make(self.files,self.d/'out',2)
        self.assertFalse((self.d/'out').exists())
if __name__=='__main__':unittest.main()
