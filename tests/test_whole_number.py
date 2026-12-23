"""Decimal numbers from programs reach the kernel as whole ones, without the processor's decimal unit."""
import subprocess,tempfile,unittest
from pathlib import Path
CLANG=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'
class Whole(unittest.TestCase):
    @unittest.skipUnless(CLANG.exists(),'no compiler for macOS programs')
    def test_values(self):
        with tempfile.TemporaryDirectory() as d:
            subprocess.run([CLANG,'-Wall','-Werror','-Irootprobe','tests/whole_number.c','-o',d+'/a'],check=True)
            self.assertEqual(subprocess.run([d+'/a'],capture_output=True,text=True).stdout,'right\n')
    def test_no_decimal_is_handed_over(self):
        s=Path('tools/root_mount.py').read_text();self.assertEqual(s.count('blade_whole_number(value.value), 64)'),2)
if __name__=='__main__':unittest.main()
