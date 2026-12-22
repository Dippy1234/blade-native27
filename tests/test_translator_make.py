"""The Intel slice made for an ARM program nobody has seen (rootprobe/translator_make.h), and the page that lets apps be opened (opener.h)."""
import os,re,struct,subprocess,tempfile,unittest
from pathlib import Path
CC=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang';OPENER='rootprobe/darwin27/opener.h'
SOURCE='#include <stdio.h>\nint main(int c,char**v){double s=0;for(int i=1;i<100000;i++)s+=1.0/i/i;printf("%d %.4f %d\\n",c,s,__aarch64__);return 7;}\n'
@unittest.skipUnless(CC.exists(),'no compiler for macOS programs')
class Make(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.t=tempfile.TemporaryDirectory();d=cls.d=Path(cls.t.name);cls.maker=d/'maker'
        subprocess.run([CC,'-std=gnu17','-O1','-fsanitize=address,undefined','-fno-sanitize-recover=undefined','-Wall','-Wextra','tests/translator_make.c','-o',cls.maker],check=True)
        sdk=re.search(r'-isysroot "([^"]+)"',CC.read_text())[1];(d/'own.c').write_text(SOURCE)
        subprocess.run([Path.home()/'.local/blade-toolchain/bin/clang','-target','arm64-apple-macos14','-isysroot',sdk,'-fuse-ld=lld','-O1',d/'own.c','-o',d/'own.arm'],check=True,capture_output=True)
        subprocess.run([cls.maker,d/'own.arm',d/'slice'],check=True,capture_output=True)
    @classmethod
    def tearDownClass(cls):cls.t.cleanup()
    def test_signature_is_accepted(self):
        r=subprocess.run(['codesign','-v','--strict',self.d/'slice'],capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stderr)
    @unittest.skipUnless(Path('/usr/libexec/hao').exists(),'no translator in this macOS')
    def test_it_runs(self):
        arm,made=(self.d/'own.arm').read_bytes(),(self.d/'slice').read_bytes();second=0x4000+(len(arm)+0x3fff&~0x3fff)
        head=struct.pack('>12I',0xcafebabe,2,0x0100000c,0,0x4000,len(arm),14,0x01000007,3,second,len(made),14)
        f=self.d/'both';f.write_bytes((head.ljust(0x4000,b'\0')+arm).ljust(second,b'\0')+made);f.chmod(0o755)
        r=subprocess.run([f,'a','b'],capture_output=True,text=True,timeout=60);self.assertEqual((r.returncode,r.stdout),(7,'3 1.6449 1\n'),r.stderr)
    def test_damaged_programs(self):
        r=subprocess.run([self.maker,'--damage',self.d/'own.arm'],capture_output=True,text=True,timeout=60);self.assertEqual(r.returncode,0,r.stderr[-900:])
    def test_unsigned_is_refused(self):
        b=bytearray((self.d/'own.arm').read_bytes());at=32
        while struct.unpack_from('<I',b,at)[0]!=0x1d:at+=struct.unpack_from('<I',b,at+4)[0]
        struct.pack_into('<I',b,at,0x7f);(self.d/'bare').write_bytes(b)
        self.assertEqual(subprocess.run([self.maker,self.d/'bare'],capture_output=True,text=True).stdout.strip(),'refused 4')
    def test_opener_page(self):
        (self.d/'o.c').write_text(f'''#include "{Path(OPENER).resolve()}"
int main(void){{static unsigned char p[4096],q[4096];for(int i=0;i<4096;i++)p[i]=(unsigned char)(i*7);
for(int k=0;k<56;k++)p[4040+k]=blade_opener_was[k%28]==0xaa?(unsigned char)(k*3):blade_opener_was[k%28];memcpy(q,p,4096);
if(blade_opener_page(p,4096)!=4040||memcmp(p+4040,blade_opener_now,6)||memcmp(p+4068,blade_opener_now,6))return 1;
memcpy(p+4040,q+4040,6);memcpy(p+4068,q+4068,6);if(memcmp(p,q,4096))return 2;p[4090]^=1;return blade_opener_page(p,4096)==-1?0:3;}}''')
        subprocess.run([CC,'-O1','-fsanitize=address',self.d/'o.c','-o',self.d/'o'],check=True);self.assertEqual(subprocess.run([self.d/'o']).returncode,0)
    def test_search_page(self):
        """The changed check, run as code: every ARM kind is runnable, the Intel answers stay (their calls and data are not reached here)."""
        (self.d/'s.c').write_text(f'''#include "{Path(OPENER).resolve()}"
#include <sys/mman.h>
int main(void){{static const unsigned char head[27]={{0x55,0x48,0x89,0xe5,0x53,0x50,0x89,0xf3,0x81,0xff,0x0c,0,0,1,0x74,0x58,0x83,0xff,0xff,0x0f,0x94,0xc0,0xe9,0x96}};
unsigned char*p=mmap(0,8192,PROT_READ|PROT_WRITE,MAP_ANON|MAP_PRIVATE,-1,0);if(blade_search_page(p,4096)!=-1)return 1;
unsigned char*f=p+4096-184;memcpy(f,head,27);for(int k=0;k<80;k++)f[0x68+k]=blade_search_was[k]==0xaa?(unsigned char)(k*3):blade_search_was[k];
if(blade_search_page(p,4096)!=4096-184+0x68||blade_search_page(p,4096)!=-1)return 2;
if(mprotect(p,8192,PROT_READ|PROT_EXEC))return 3;_Bool(*run)(int,int)=(void*)f;
if(!run(0x100000c,0)||!run(0x100000c,2)||!run(0x100000c,(int)0x80000002)||run(0x1000007,3)||!run(-1,-1))return 4;return 0;}}''')
        subprocess.run([CC,'-O1',self.d/'s.c','-o',self.d/'s'],check=True);self.assertEqual(subprocess.run([self.d/'s']).returncode,0)
    def test_absent_names(self):
        (self.d/'n.c').write_text(f'''#include "{Path(OPENER).resolve()}"
#include <stdio.h>
int main(void){{static unsigned char p[4096],q[4096];for(int w=0;w<2;w++){{const char*s=blade_absent_names[w].was;unsigned n=strlen(s)+1;if(strlen(blade_absent_names[w].now)+1!=n)return 1;
memset(p,'c',4096);p[4096-n-1]=0;memcpy(p+4096-n,s,n);memcpy(q,p,4096);if(blade_absent_page(p,4096,!w)!=-1||memcmp(p,q,4096))return 2;
if(blade_absent_page(p,4096,w)!=(int)(4096-n)||strcmp((char*)p+4096-n,blade_absent_names[w].now)||memcmp(p,q,4096-n)||blade_absent_page(p,4096,w)!=-1)return 3;
memcpy(p,q,4096);p[4096-n-1]='x';if(blade_absent_page(p,4096,w)!=-1)return 4;}}return 0;}}''')
        subprocess.run([CC,'-O1','-fsanitize=address',self.d/'n.c','-o',self.d/'n'],check=True);self.assertEqual(subprocess.run([self.d/'n']).returncode,0)
if __name__=='__main__':unittest.main()
