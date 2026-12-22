import subprocess,tempfile,unittest
from pathlib import Path
CC=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'
CC=CC if CC.exists() else 'clang'

class RecoverySandbox(unittest.TestCase):
    """Apple's 26 Recovery profiles (198 operations) grown for the 25G342 Sandbox kext (200), every alignment."""
    def test_grow(self):
        with tempfile.TemporaryDirectory() as folder:
            program=Path(folder)/'grow'
            subprocess.run([CC,'-std=gnu17','-Wall','-Wextra','-Werror','-Wno-unused-function',
                            '-fsanitize=address,undefined','-Irootprobe','-o',program,'tests/sandbox_grow.c'],check=True)
            result=subprocess.run([program],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)
            self.assertIn('sandbox grow OK',result.stdout)

class DeadFilters(unittest.TestCase):
    """27.3.1's rules for an operation the kext lacks, with two linked conditions (Safari's network process)."""
    def test_dead(self):
        with tempfile.TemporaryDirectory() as folder:
            program=Path(folder)/'dead'
            subprocess.run([CC,'-std=gnu17','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-const-variable',
                            '-fsanitize=address,undefined','-Irootprobe','-o',program,'tests/sandbox_dead.c'],check=True)
            result=subprocess.run([program],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr);self.assertIn('sandbox dead OK',result.stdout)

if __name__=='__main__':unittest.main()
