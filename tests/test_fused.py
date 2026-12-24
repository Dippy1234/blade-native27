"""hao/fused.inc and the short way for small library calls (hao/generated_code.py): the new translator gives the interpreter's results, bit for bit and flag for flag, on hao's own awkward operands."""
import os,subprocess,sys,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];NEW=ROOT/'build/new-translator';T=ROOT/'build/hao-jit/runtime/tests'
sys.path.insert(0,str(ROOT/'tests'))
from test_translator_fix import SDK,TOOLS
def start(p,*a,**e):return subprocess.Popen([p,*a],stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,env={**os.environ,'DYLD_LIBRARY_PATH':str(NEW),**e})
@unittest.skipUnless((NEW/'libhao.dylib').exists() and SDK.exists() and T.exists() and Path('/usr/libexec/hao').exists(),'no new translator, no SDK or no ARM kernel')
class Fused(unittest.TestCase):
    def setUp(self):
        t=tempfile.TemporaryDirectory();self.addCleanup(t.cleanup);self.at=Path(t.name).resolve()
    def program(self,source,*more):
        p=self.at/Path(source).stem
        subprocess.run([TOOLS/'clang','-target','arm64-apple-macos26.0','-isysroot',SDK,f'-B{TOOLS}','-Wl,-adhoc_codesign','-O1','-fno-builtin','-w',f'-I{T}/oracle',f'-I{T}/guest',source,*more,'-o',p],check=True)
        subprocess.run(['/usr/bin/codesign','-f','-s','-',p],check=True,capture_output=True);return p
    def test_same_as_the_interpreter(self):
        for s,n in ((T/'guest/fma32.c',226),(T/'guest/fma64.c',190),(ROOT/'tests/fused_steps.c',130),(ROOT/'tests/arm_steps.c',212)):
            with self.subTest(s.name):
                p=self.program(s);a,b=start(p),start(p,HAO_INTERP='1');x,y=a.communicate(timeout=60),b.communicate(timeout=60)
                self.assertEqual((a.returncode,b.returncode),(0,0),x[1]+y[1]);self.assertEqual(len(x[0].splitlines()),n);self.assertEqual(x[0],y[0])
    def test_small_functions(self):
        """The same answers as an Intel program gets from the same functions; from four threads, with a signal handler on top."""
        s=ROOT/'tests/small_calls.c';arm=self.program(s);intel=self.at/'intel'
        subprocess.run([TOOLS/'clang','-target','x86_64-apple-macos26.0','-isysroot',SDK,f'-B{TOOLS}','-Wl,-adhoc_codesign','-O1','-fno-builtin','-w',s,'-o',intel],check=True)
        a=start(arm);x=a.communicate(timeout=60);b=subprocess.run([intel],capture_output=True,text=True,timeout=60)
        self.assertEqual((a.returncode,b.returncode),(0,0),x[1]+b.stderr);self.assertEqual(len(x[0].splitlines()),78);self.assertEqual(x[0],b.stdout)
    def test_messages(self):
        """Messages between ARM code and Apple's libraries: blocks, exceptions, forwarding, changed methods, threads; the same as an Intel build."""
        s=ROOT/'tests/messages.m';arm=self.program(s,'-fno-objc-arc','-framework','Foundation');intel=self.at/'intel'
        subprocess.run([TOOLS/'clang','-target','x86_64-apple-macos26.0','-isysroot',SDK,f'-B{TOOLS}','-Wl,-adhoc_codesign','-O1','-w','-fno-objc-arc',s,'-framework','Foundation','-o',intel],check=True)
        a=start(arm);x=a.communicate(timeout=60);b=subprocess.run([intel],capture_output=True,text=True,timeout=60)
        self.assertEqual((a.returncode,b.returncode),(0,0),x[1]+b.stderr);self.assertIn('threads 90401948',b.stdout);self.assertEqual(x[0],b.stdout)
if __name__=='__main__':unittest.main()
