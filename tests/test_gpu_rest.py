"""The graphics part's sleep: the order of waking and sleeping on a pretend chip, and that the worker is the only one that lets it sleep."""
import subprocess,tempfile,unittest
from pathlib import Path
CLANG=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang++'
class Rest(unittest.TestCase):
    @unittest.skipUnless(CLANG.exists(),'no compiler for macOS programs')
    def test_chip(self):
        with tempfile.TemporaryDirectory() as d:
            subprocess.run([CLANG,'-std=c++17','-O1','-Wall','-Werror','-Irootprobe','tests/gpu/rest_check.cpp','-o',d+'/a'],check=True)
            r=subprocess.run([d+'/a'],capture_output=True,text=True)
        self.assertEqual((r.stdout,r.returncode),('right\n',0))
    def test_every_hold_is_let_go(self):
        s=Path('rootprobe/blade_gpu.inc').read_text()
        self.assertEqual(s.count('blade_gpu_hold();'),s.count('blade_gpu_let_go();')+1)      # the worker takes it in two places and lets go in one
        self.assertIn('bool holding = true;',s);self.assertIn('static uint32_t blade_rest_holds = 1;',Path('rootprobe/gpu_rest.inc').read_text())
if __name__=='__main__':unittest.main()
