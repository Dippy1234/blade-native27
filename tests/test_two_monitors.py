"""Two outside monitors: the kernel's own lighting code against a pretend graphics chip (two_monitors.cpp)."""
import subprocess,tempfile,unittest
from pathlib import Path
CLANG=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'
@unittest.skipUnless(CLANG.exists(),'no compiler for macOS programs')
class Two(unittest.TestCase):
    def test_on_off_unplugged(self):
        with tempfile.TemporaryDirectory() as d:
            subprocess.run([CLANG,'-x','c++','-std=c++17','-O1','-w','-Ithunder/kext','-Irootprobe/gpu','tests/two_monitors.cpp','-lc++','-o',d+'/a'],check=True)
            done=subprocess.run([d+'/a'],capture_output=True,text=True,timeout=60);self.assertEqual((done.returncode,done.stdout),(0,'right\n'))
if __name__=='__main__':unittest.main()
