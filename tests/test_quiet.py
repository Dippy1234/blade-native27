"""The loader's quiet start (efi/quiet.h): Apple's logo from this Mac, no text unless the start-up menu asks for it."""
import subprocess,sys,tempfile,unittest
from pathlib import Path
sys.path.insert(0,'tools')
import logo_art
@unittest.skipUnless(Path('/usr/standalone/i386/EfiLoginUI/appleLogo.efires').exists(),'needs macOS')
class Quiet(unittest.TestCase):
    def test_logo_and_text(self):
        with tempfile.TemporaryDirectory() as t:
            self.assertEqual(logo_art.build(t),(168,206))
            subprocess.run([Path.home()/'xnu86-kit/gpu-build/bin/mac-clang','-O1','-fshort-wchar','-fsanitize=undefined','-fsanitize-trap=undefined','-fno-sanitize=function',
                '-w',f'-I{t}','-o',f'{t}/quiet','tests/quiet.c'],check=True)
            self.assertEqual(subprocess.run([f'{t}/quiet',*sys.argv[2:3]],capture_output=True,text=True).stdout,'ok\n')
if __name__=='__main__':unittest.main()
