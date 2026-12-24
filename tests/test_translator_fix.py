"""The correction in hao's library: an ARM program hands 8 to 48 values to an Intel library through the library before and after it."""
import shutil,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
RUN=ROOT/'build/ready-26C91/run'
TOOLS=Path.home()/'.local/blade-toolchain/bin'
SDK=Path.home()/'w/dvm/toolchains/sdks/MacOSX26.1.sdk'
COUNTS=(8,14,24,25,48)

def library(n):
    head=f'__attribute__((swiftcall)) long w{n}({",".join(f"long a{i}" for i in range(n))},__attribute__((swift_context)) long *self)'
    tests=''.join(f' if(a{i}!=1000+{i}&&first<0)first={i};' for i in range(n))
    return f'{head} __asm__("_$s4wide{n}");\n{head}{{long first=-1;{tests} return *self!=77?-2:first;}}\n'

def program():
    text='#include <stdio.h>\n__attribute__((noinline)) void dirty(int d){volatile long x[200];for(int i=0;i<200;i++)x[i]=0x5555;if(d)dirty(d-1);}\n'
    for n in COUNTS:
        text+=f'__attribute__((swiftcall)) long w{n}({",".join(["long"]*n)},__attribute__((swift_context)) long*) __asm__("_$s4wide{n}");\n'
        text+=f'__attribute__((noinline)) long c{n}(volatile long*v,long*s){{return w{n}({",".join(f"v[{i}]" for i in range(n))},s);}}\n'
    return text+'int main(){long v[80],s=77;for(int i=0;i<80;i++)v[i]=1000+i;'+''.join(f'dirty(3);printf("{n}:%ld ",c{n}(v,&s));' for n in COUNTS)+'}\n'

@unittest.skipUnless((RUN/'hao').exists() and SDK.exists(),"no hao or no macOS SDK")
class TranslatorFix(unittest.TestCase):
    def test_refuses_another_library(self):
        import translator_fix
        data=bytearray((RUN/'libhao.dylib').read_bytes());data[-1]^=1
        with self.assertRaises(ValueError):translator_fix.patch(bytes(data))

    def test_many_values(self):
        import translator_fix
        before=(RUN/'libhao.dylib').read_bytes();after=translator_fix.patch(before)
        self.assertEqual(len(before),len(after))
        with tempfile.TemporaryDirectory() as folder:
            at=Path(folder).resolve();intel=at/'libwide.dylib'
            (at/'lib.c').write_text(''.join(map(library,COUNTS))+'int last(void){return 0;}\n')     # the end of the very last function is not known to hao
            (at/'main.c').write_text(program())
            def cc(arch,*more):subprocess.run([TOOLS/'clang','-target',f'{arch}-apple-macos26.0','-isysroot',SDK,f'-B{TOOLS}','-Wl,-adhoc_codesign','-O2','-w',*more],check=True)
            (at/'arm').mkdir()
            for arch,out in (('x86_64',intel),('arm64',at/'arm/libwide.dylib')):cc(arch,'-dynamiclib','-install_name',intel,at/'lib.c','-o',out)
            cc('arm64',at/'main.c',at/'arm/libwide.dylib','-o',at/'wide')
            said=[]
            for name,data in (('before',before),('after',after)):
                shutil.copytree(RUN,at/name);p=at/name/'libhao.dylib';p.unlink();p.write_bytes(data);p.chmod(0o755)
                said.append(subprocess.run([at/name/'hao',at/'wide'],capture_output=True,text=True,timeout=40).stdout.split())
        self.assertEqual(said[1],[f'{n}:-1' for n in COUNTS])
        self.assertEqual(said[0][:3],[f'{n}:-1' for n in COUNTS[:3]])
        self.assertNotEqual(said[0][3:],said[1][3:],'the fault is gone without the correction')

    def test_a_library_opened_later(self):                      # what RhCore does with libnethost
        import translator_fix
        with tempfile.TemporaryDirectory() as folder:
            at=Path(folder).resolve()
            (at/'late.c').write_text('long late(long a,double b,long c){return a*100+(long)(b*10)+c;}\n')
            (at/'main.c').write_text(f'''#include <dlfcn.h>
#include <stdio.h>
#include <pthread.h>
long late(long,double,long);long never(void);
static void *many(void *p){{long n=0;for(int i=0;i<200;i++)n+=late(1,2.5,i)==125+i;return (void*)n;}}
int main(int n,char **v){{if(n<2&&!dlopen("{at}/late.dylib",RTLD_NOW|RTLD_GLOBAL))return 3;
printf("%ld\\n",late(7,1.5,3));pthread_t t[4];long all=0;for(int i=0;i<4;i++)pthread_create(t+i,0,many,0);for(int i=0;i<4;i++){{void*r;pthread_join(t[i],&r);all+=(long)r;}}
printf("%ld\\n",all);fflush(stdout);return (int)never();}}''')
            def cc(*more):subprocess.run([TOOLS/'clang','-target','arm64-apple-macos26.0','-isysroot',SDK,f'-B{TOOLS}','-Wl,-adhoc_codesign','-O2','-w',*more],check=True)
            cc('-dynamiclib','-install_name',at/'late.dylib',at/'late.c','-o',at/'late.dylib');cc('-Wl,-undefined,dynamic_lookup',at/'main.c','-o',at/'main')
            shutil.copytree(RUN,at/'after');p=at/'after/libhao.dylib';data=translator_fix.patch((RUN/'libhao.dylib').read_bytes());p.unlink();p.write_bytes(data);p.chmod(0o755)
            r=subprocess.run([at/'after/hao',at/'main'],capture_output=True,text=True,timeout=40)
            self.assertEqual(r.stdout,'718\n800\n',r.stderr);self.assertIn('call to unresolved import _never',r.stderr);self.assertNotEqual(r.returncode,0)
            r=subprocess.run([at/'after/hao',at/'main','not opened'],capture_output=True,text=True,timeout=40)
            self.assertEqual(r.stdout,'');self.assertIn('call to unresolved import _late',r.stderr)

if __name__=='__main__':unittest.main()
