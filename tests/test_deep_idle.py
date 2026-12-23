"""Deeper rest: the level for a pause, and that the kernel's own file is changed in the one place."""
import subprocess,tempfile,unittest
from pathlib import Path
CLANG=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'
class Rest(unittest.TestCase):
    @unittest.skipUnless(CLANG.exists(),'no compiler for macOS programs')
    def test_levels(self):
        with tempfile.TemporaryDirectory() as d:
            subprocess.run([CLANG,'-Wall','-Werror','-Irootprobe','tests/deep_idle.c','-o',d+'/a'],check=True)
            said=subprocess.run([d+'/a'],capture_output=True,text=True,check=True).stdout.splitlines()
        self.assertEqual(said[:5],['0000000000','0011111111','0011222222','0011223333','0011223344'])
        self.assertEqual(said[5:7],['0000000000']*2)          # a number out of range: the plain halt
        self.assertEqual(said[7].split(),['0','1','20','40','60'])
    def test_off_at_the_start_and_private(self):
        text=Path('rootprobe/idle_sysctl.c').read_text()
        self.assertNotIn('wrmsr',text);self.assertIn('kauth_cred_issuser',text)
        self.assertIn('unsigned int blade_idle_level;',Path('rootprobe/deep_idle.inc').read_text())
if __name__=='__main__':unittest.main()
