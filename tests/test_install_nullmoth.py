"""tools/install_nullmoth.sh in a pretend system: install, update, undo, and power gone in the middle. Needs the packed bundle (tools/nullmoth_pack.sh)."""
import os,re,shutil,subprocess,tempfile,unittest
from pathlib import Path
R=Path(__file__).resolve().parents[1];OLD=R/'build/nullmoth-metal/BladeMetal.d2cc';NEW=R/'build/nullmoth-install'
@unittest.skipUnless(OLD.exists() and (NEW/'SUMS').exists(),'not packed here')
class Install(unittest.TestCase):
    def setUp(self):
        t=tempfile.TemporaryDirectory();self.addCleanup(t.cleanup);self.t=Path(t.name);self.g=self.t/'Library/GPUBundles';self.at=self.g/'BladeMetal.bundle/Contents/MacOS/BladeMetal'
        self.at.parent.mkdir(parents=True);(self.t/'Library/Application Support/BladeGPU').mkdir(parents=True);shutil.copy(OLD,self.at);self.nv=self.g/'NVMTL.bundle'
    def go(self,*a,ok=True,**e):
        r=subprocess.run(['bash','tools/install_nullmoth.sh',*a],cwd=R,env={**os.environ,'BLADE_TEST':str(self.t),**e},capture_output=True,text=True)
        self.assertEqual(r.returncode==0,ok,r.stdout+r.stderr);return r.stdout
    def installed(self):
        self.assertEqual(self.at.read_bytes(),(NEW/'BladeMetal').read_bytes());self.assertEqual(sorted(p.name for p in self.g.iterdir()),['BladeMetal.bundle','NVMTL.bundle'])
        self.assertEqual(subprocess.run(['diff','-r',NEW/'NVMTL.bundle',self.nv]).returncode,0)
    def before(self):self.assertEqual(self.at.read_bytes(),OLD.read_bytes());self.assertEqual([p.name for p in self.g.iterdir()],['BladeMetal.bundle'])
    def test_install_undo(self):
        self.go();self.installed();self.assertIn('already',self.go(ok=False));self.go('--undo');self.before();self.go('--undo',ok=False)
    def test_update(self):
        self.go();(self.nv/'Contents/MacOS/libnvmtl_translate.dylib').write_bytes(b'earlier');self.go();self.installed();self.go('--undo');self.before()
    def test_power_cut(self):
        for again in ((),('--undo',)):
            self.go(ok=False,BLADE_CUT='1');self.go(*again) if again==() else None
            if again==():self.installed();self.go('--undo');self.before()
        self.go();(self.nv/'Contents/MacOS/NVMTL').write_bytes(b'earlier');self.go(ok=False,BLADE_CUT='1');self.go('--undo');self.before()
if __name__=='__main__':unittest.main()
