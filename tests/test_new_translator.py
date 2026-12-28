"""Our own build of the translator (hao/generated_code.py): small ARM programs run by build/new-translator, started the normal way."""
import os,plistlib,subprocess,sys,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];NEW=Path(os.environ.get('BLADE_TRANSLATOR',ROOT/'build/new-translator')).resolve()
sys.path.insert(0,str(ROOT/'tests'))
from test_translator_fix import COUNTS,SDK,TOOLS,library,program
ENV={**os.environ,'DYLD_LIBRARY_PATH':str(NEW)}
def cc(arch,*more):subprocess.run([TOOLS/'clang','-target',f'{arch}-apple-macos26.0','-isysroot',SDK,f'-B{TOOLS}','-Wl,-adhoc_codesign','-O2','-w',*more],check=True)
def run(*a):return subprocess.run(a,capture_output=True,text=True,timeout=45,env=ENV)

@unittest.skipUnless((NEW/'libhao.dylib').exists() and SDK.exists() and Path('/usr/libexec/hao').exists(),'no new translator, no SDK or no ARM kernel')
class NewTranslator(unittest.TestCase):
    def setUp(self):
        t=tempfile.TemporaryDirectory();self.addCleanup(t.cleanup);self.at=Path(t.name).resolve()
    def test_many_values(self):
        at=self.at;intel=at/'libwide.dylib';(at/'lib.c').write_text(''.join(map(library,COUNTS))+'int last(void){return 0;}\n');(at/'main.c').write_text(program());(at/'arm').mkdir()
        for arch,out in (('x86_64',intel),('arm64',at/'arm/libwide.dylib')):cc(arch,'-dynamiclib','-install_name',intel,at/'lib.c','-o',out)
        cc('arm64',at/'main.c',at/'arm/libwide.dylib','-o',at/'wide')
        r=run(at/'wide');self.assertEqual(r.stdout.split(),[f'{n}:-1' for n in COUNTS],r.stderr)
    def test_code_made_while_running_and_copies(self):
        """Hardened, as Antigravity's helper: four threads rewrite code while the program copies itself (EXC_GUARD before)."""
        p=self.at/'copies';cc('arm64',ROOT/'tests/fork_code.c','-o',p)
        k='com.apple.security.cs.';(self.at/'e.plist').write_bytes(plistlib.dumps({k+x:True for x in ('allow-jit','allow-unsigned-executable-memory','disable-library-validation','allow-dyld-environment-variables')}))
        subprocess.run(['/usr/bin/codesign','-s','-','-f','-o','runtime','--entitlements',self.at/'e.plist',p],check=True,capture_output=True)
        r=run(p);self.assertEqual(r.stdout,'400 copies, 0 ended wrongly (last status 0); 0 wrong answers\n',r.stderr)
    def test_copies_of_a_large_program(self):                   # over 64 MB of translated code: a second piece, which every copy must have too
        at=self.at;(at/'g.c').write_text(r'''#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>
__asm__(".text\n.p2align 2\n_many:\n.rept 900000\ntbz w0,#0,.+4\n.endr\nadd w0,w0,#1\nret\n.p2align 4\n_late:\n.rept 500\ntbz w1,#0,.+4\nadd w0,w0,w1\n.endr\nret\n");
int many(int),late(int,int);
int main(void){int r=many(1),bad=0;for(int i=0;i<20;i++){pid_t c=fork();if(!c)_exit(late(0,1)==500&&many(3)==4?7:1);int s=0;waitpid(c,&s,0);if(i==0&&s!=7<<8)printf("status %#x ",s);bad+=s!=7<<8;if(late(i,1)!=500+i)bad+=100;}printf("%d %d\n",r,bad);}'''.replace('many(3)==4','late(1,1)==501'))
        cc('arm64',at/'g.c','-o',at/'g');r=run(at/'g');self.assertEqual(r.stdout,'2 0\n',r.stderr)
    def test_a_name_in_a_linked_library(self):                  # Rhino: dlsym on RhCommon finds what RhCore, linked by it, has
        at=self.at;(at/'in.c').write_text('int inner(void){return 41;}');(at/'out.c').write_text('int inner(void);int outer(void){return inner()+1;}')
        (at/'m.c').write_text(f'#include <dlfcn.h>\n#include <stdio.h>\nint main(void){{void*h=dlopen("{at}/out.dylib",RTLD_NOW|RTLD_LOCAL);if(!h)return 3;int(*a)(void)=dlsym(h,"inner"),(*b)(void)=dlsym(h,"outer");printf("%d %d %d\\n",a?a():-1,b?b():-1,dlsym(h,"no_such")==0);}}')
        cc('arm64','-dynamiclib','-install_name',at/'in.dylib',at/'in.c','-o',at/'in.dylib');cc('arm64','-dynamiclib','-install_name',at/'out.dylib',at/'out.c',at/'in.dylib','-o',at/'out.dylib')
        cc('arm64',at/'m.c','-o',at/'m');r=run(at/'m');self.assertEqual(r.stdout,'41 42 1\n',r.stderr)
    def test_types_in_several_files(self):                      # Affinity: dynamic_cast, catch and == between a program's own C++ libraries
        at=self.at;f=['-std=c++20','-lc++',ROOT/'tests/arm_types.cpp']
        for k in '12':cc('arm64',f'-DLIB={k}','-dynamiclib','-install_name',at/f'lib{k}.dylib',*f,'-o',at/f'lib{k}.dylib')
        cc('arm64',*f,at/'lib1.dylib',at/'lib2.dylib','-o',at/'types');r=run(at/'types');self.assertEqual((r.returncode,r.stdout.split('\n')[-2:]),(0,['all right','']),r.stdout+r.stderr[:600])
    def same(self,name,*libs):                                  # one source for Intel and ARM: the same answers
        q=[];fw=[x for f in('Foundation','AppKit','CoreText','CoreGraphics','CoreMedia','SceneKit','GLKit','Vision','Accelerate','OpenGL','VideoToolbox','CoreVideo','CoreMIDI') for x in('-framework',f)]
        for a in('x86_64','arm64'):
            p=self.at/f'{name}-{a}';cc(a,'-fobjc-arc','-fblocks',*fw,*libs,ROOT/f'tests/{name}.m','-o',p);q.append(run(p))
        self.assertEqual((q[0].returncode,q[0].stdout[-4:]),(0,'end\n'));self.assertEqual(q[1].stdout.split('\n'),q[0].stdout.split('\n'),q[1].stderr[:900])
    def test_public_functions_apple_does_not_use(self):self.same('arm_shapes')        # structures by value, packed stack arguments: games, video, PDF
    def test_callbacks_with_structures(self):self.same('arm_callbacks','-lz','-lcurl')  # video decoding, media queues, MIDI; changing arguments
    def test_what_programs_are_told(self):                      # arm64 for every program from elsewhere, the truth for Apple's own (kernelmanagerd ends in a panic otherwise); abilities calculated twice
        p=self.at/'abilities';cc('arm64','-march=armv8.5-a+fp16+fp16fml+sha3','-ffp-contract=off','-O1',ROOT/'tests/arm_abilities.c','-o',p)
        r=run(p);self.assertIn('told: arm64 arm64 100000c 1 1 100000c translated 0\nall right',r.stdout,r.stderr[:300])
        subprocess.run(['/usr/bin/codesign','-f','-s','-','-i','com.apple.blade-test',str(p)],check=True,capture_output=True)
        self.assertIn('told: x86_64 x86_64 7 0 -1 7 translated 0',run(p).stdout)
    def test_result_address(self):
        r=subprocess.run([sys.executable,'tests/x8_rule.py'],capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stdout+r.stderr[-500:])

    def test_code_written_while_running(self):                  # browsers, Java, .NET, emulators: all ways to write code, and to catch and repair one's own faults
        p=self.at/'jit';cc('arm64',ROOT/'tests/arm_jit.c','-o',p);r=run(p);self.assertIn('all right',r.stdout,r.stdout[-300:]+r.stderr[:300])
    def test_own_memory_functions(self):                        # games and browsers bring their own operator new; the ARM C++ library has to use it
        q=[]
        for a in('x86_64','arm64'):
            p=self.at/f'new-{a}';cc(a,'-std=c++17',ROOT/'tests/arm_new.cpp','-lc++','-o',p);q.append(run(p))
        self.assertEqual((q[0].returncode,q[0].stdout[-4:]),(0,'end\n'));self.assertEqual(q[1].stdout,q[0].stdout,q[1].stderr[:600])
    def test_marked_addresses(self):                            # the top byte of a data address does not count on ARM
        p=self.at/'tagged';cc('arm64',ROOT/'tests/arm_tagged.c','-o',p);r=run(p);self.assertIn('all right',r.stdout,r.stderr[:600])
    def test_a_program_fresh_from_the_linker(self):             # its signature does not count yet: must be translated all the same, not interpreted
        (self.at/'q.c').write_text('#include <stdio.h>\n#include <stdint.h>\n#include <unistd.h>\nint csops(int,unsigned,void*,size_t);int main(void){uint32_t f=1;csops(getpid(),0,&f,4);printf("%d\\n",f&1);}')
        p=self.at/'q';subprocess.run([TOOLS/'clang','-target','arm64-apple-macos26.0','-isysroot',SDK,f'-B{TOOLS}','-w',self.at/'q.c','-o',p],check=True);r=run(p)
        if r.stdout=='1\n':self.skipTest('the kernel holds this fresh file for valid: nothing to see')
        self.assertEqual((r.stdout,r.stderr),('0\n',''))
    def test_disk_service_uses_the_kernels_drivers(self):       # FAT and exFAT: two feature flags of macOS read as off, every other one as it is
        at=self.at;(at/'f.c').write_text('''#include <stdbool.h>
#include <stdio.h>
extern bool _os_feature_enabled_impl(const char *, const char *);
int main(void){const char *f[][2]={{"DiskArbitration","FSKitModulesProbe"},{"FSKit","msdosUseFSKitModule"},{"FSKit","useInlineData"},{"DiskArbitration","enableFSKitModules"},{"FSKit","FSKitModulesProbe"},{"SwiftUI","none"}};
for(int i=0;i<6;i++)printf("%d",_os_feature_enabled_impl(f[i][0],f[i][1]));puts("");}''')
        said={}
        for arch in('arm64','x86_64'):cc(arch,at/'f.c','-Wl,-undefined,dynamic_lookup','-o',at/arch);said[arch]=run(at/arch).stdout.strip()
        self.assertEqual(said['arm64'],'00'+said['x86_64'][2:],said)
    def test_own_signature_is_seen(self):                       # Rhino asks for it at its start
        at=self.at;(at/'s.c').write_text('''#include <Security/Security.h>
#include <stdio.h>
int main(void){SecCodeRef c=0;CFDictionaryRef d=0;char n[99]="";SecCodeCopySelf(0,&c);int v=SecCodeCheckValidity(c,0,0);SecCodeCopySigningInformation(c,0,&d);
CFStringGetCString(CFDictionaryGetValue(d,kSecCodeInfoIdentifier),n,99,kCFStringEncodingUTF8);printf("%d %s\\n",v,n);}''')
        cc('arm64',at/'s.c','-framework','Security','-framework','CoreFoundation','-o',at/'s');subprocess.run(['/usr/bin/codesign','-s','-','-f','-i','local.blade.selftest',at/'s'],check=True,capture_output=True)
        r=run(at/'s');self.assertEqual(r.stdout,'0 local.blade.selftest\n',r.stderr)
    def test_a_name_that_ends_in_an_empty_branch(self):         # GOG Galaxy: _BIO_new beside _BIO_new_file, as an older linker lists them
        at=self.at;lib=at/'e.dylib';(at/'e.c').write_text('int foo(void){return 7;}int foo_file(void){return 8;}int bar(void){return 9;}')
        (at/'m.c').write_text('#include <stdio.h>\n#include <dlfcn.h>\nint foo(void),foo_file(void),bar(void);int main(void){printf("%d %d %d %d\\n",foo(),foo_file(),bar(),dlsym(RTLD_DEFAULT,"foo_")==0);}')
        cc('arm64','-dynamiclib','-install_name',lib,at/'e.c','-o',lib);cc('arm64',at/'m.c',lib,'-o',at/'m')
        d=bytearray(lib.read_bytes());p=32;where=None
        for _ in range(int.from_bytes(d[16:20],'little')):
            c,s=(int.from_bytes(d[p+i:p+i+4],'little') for i in (0,4))
            if c==0x80000033:where=[int.from_bytes(d[p+i:p+i+4],'little') for i in (8,12)]
            if c==0x80000022:where=[int.from_bytes(d[p+i:p+i+4],'little') for i in (40,44)]
            p+=s
        off,size=where;old=bytes(d[off:off+size])
        def number(q):
            r=s=0
            while 1:
                b=old[q];q+=1;r|=(b&127)<<s;s+=7
                if b<128:return r,q
        names={}
        def walk(q,name):
            n,q=number(q)
            if n:names[name]=old[q:q+n]
            q+=n;k=old[q];q+=1
            for _ in range(k):
                e=old.index(0,q);c,after=number(e+1);walk(c,name+old[q:e]);q=after
        walk(0,b'');self.assertEqual(set(names),{b'_foo',b'_foo_file',b'_bar'})
        leaf=lambda n:bytes([len(names[n])])+names[n]+b'\0'
        def node(edges,first):                                   # one node without a name of its own; its branches' places follow it
            at_=first;places=[]
            for _,body in edges:places.append(at_);at_+=len(body)
            return bytes([0,len(edges)])+b''.join(e+b'\0'+bytes([x]) for (e,_),x in zip(edges,places)),b''.join(b for _,b in edges)
        head=2+len(b'_foo\0')+1+len(b'_bar\0')+1;inner=[(b'_file',leaf(b'_foo_file')),(b'',leaf(b'_foo'))];length=2+7+2
        a,b=node(inner,head+length);self.assertEqual(len(a),length)
        new=bytes([0,2])+b'_foo\0'+bytes([head])+b'_bar\0'+bytes([head+len(a)+len(b)])+a+b+leaf(b'_bar')
        self.assertLessEqual(len(new),size);d[off:off+size]=new+bytes(size-len(new));lib.write_bytes(d)
        subprocess.run(['/usr/bin/codesign','-s','-','-f',lib],check=True,capture_output=True)
        r=run(at/'m');self.assertEqual(r.stdout,'7 8 9 1\n',r.stderr)
    def test_features_but_not_the_architecture(self):           # Qt asks for neon and crc32; macOS's helpers must still see an Intel machine
        at=self.at;(at/'f.c').write_text('#include <stdio.h>\n#include <sys/sysctl.h>\nint main(void){const char*n[]={"hw.optional.neon","hw.optional.armv8_crc32","hw.optional.arm64"};for(int i=0;i<3;i++){int v=-1;size_t l=sizeof v;sysctlbyname(n[i],&v,&l,0,0);printf("%d ",v);}}')
        cc('arm64',at/'f.c','-o',at/'f');self.assertEqual(run(at/'f').stdout,'1 1 1 ')       # from elsewhere: arm64 as well
        subprocess.run(['/usr/bin/codesign','-f','-s','-','-i','com.apple.helper',str(at/'f')],check=True,capture_output=True);r=run(at/'f');self.assertEqual(r.stdout,'1 1 -1 ',r.stderr)
if __name__=='__main__':unittest.main()
