"""tools/arch: "arch -arm64 PROGRAM" on an Intel kernel that runs ARM programs. A program with both halves, one half, a script, and calls that belong to macOS's own arch."""
import os,subprocess,sys,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'tests'))
from test_translator_fix import SDK,TOOLS
@unittest.skipUnless(SDK.exists() and Path('/usr/libexec/hao').exists(),'no SDK or no ARM kernel')
class Arch(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.keep=tempfile.TemporaryDirectory();t=cls.t=Path(cls.keep.name).resolve();cc=lambda a,s,o,*m:subprocess.run([TOOLS/'clang','-target',f'{a}-apple-macos26.0','-isysroot',SDK,f'-B{TOOLS}','-Wl,-adhoc_codesign','-O1','-w',*m,s,'-o',o],check=True,capture_output=True)
        (t/'w.c').write_text('#include <stdio.h>\n#include <stdlib.h>\nint main(int c,char**v){printf("%s %d %s %s\\n",sizeof(long double)==8?"arm":"intel",c,c>1?v[1]:"-",getenv("FOO")?getenv("FOO"):"-");return 7;}')
        for a in('x86_64','arm64'):cc(a,t/'w.c',t/a)
        subprocess.run([TOOLS/'llvm-lipo','-create',t/'x86_64',t/'arm64','-output',t/'both'],check=True);(t/'s').write_text('#!/bin/sh\necho script $1 $FOO\n');(t/'s').chmod(0o755)
        cc('x86_64',ROOT/'tools/arch/arch.c',t/'arch')
    @classmethod
    def tearDownClass(cls):cls.keep.cleanup()
    def go(self,*a):r=subprocess.run([self.t/'arch',*a],cwd=self.t,capture_output=True,text=True,timeout=40,env={**os.environ,'PATH':f'{self.t}:/usr/bin:/bin'});return r.returncode,r.stdout.strip() or r.stderr.strip()
    def test_the_arm_half(self):
        for w in(['-arm64'],['-arm64e'],['-arch','arm64'],['-arm64','-x86_64']):self.assertEqual(self.go(*w,'./both','a b'),(7,'arm 2 a b -'),w)
        self.assertEqual(self.go('-arm64','both'),(7,'arm 1 - -'));self.assertEqual(self.go('-arm64','./arm64'),(7,'arm 1 - -'))
    def test_words_and_scripts(self):self.assertEqual(self.go('-e','FOO=x y','-arm64','./both'),(7,'arm 1 - x y'));self.assertEqual(self.go('-e','FOO=bar','-arm64','./s','hi'),(0,'script hi bar'))
    def test_apples_own_stay_intel(self):self.assertEqual(self.go('-arm64','uname','-m'),(0,'x86_64'))
    def test_errors(self):self.assertEqual(self.go('-arm64','./x86_64')[0],1);self.assertIn('Bad CPU',self.go('-arm64','./x86_64')[1]);self.assertIn('No such file',self.go('-arm64','nothere')[1])
    def test_everything_else_is_macoss(self):
        self.assertEqual(self.go()[1],subprocess.run(['/usr/bin/arch'],capture_output=True,text=True).stdout.strip())
        for w in(['-x86_64'],['-x86_64','-arm64'],['-arch','x86_64','-arch','arm64']):self.assertEqual(self.go(*w,'./both')[1],'intel 1 - -',w)
if __name__=='__main__':unittest.main()
