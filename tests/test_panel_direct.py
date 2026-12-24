import subprocess,tempfile,unittest
from pathlib import Path
CC=next((c for c in [str(Path.home()/'xnu86-kit/gpu-build/bin/mac-clang++'),str(Path.home()/'xnu86-kit/gpu-build/bin/mac-clang')] if Path(c).exists()),'clang++')
class PanelDirect(unittest.TestCase):
    def test_pictures_without_a_copy(self):
        with tempfile.TemporaryDirectory(dir='build') as t:
            a=str((Path(t)/'a').resolve())
            subprocess.run([CC,'-xc++','-std=c++20','-lc++','-Wall','-Wextra','-Wno-unused-function','-Werror','-O1','tests/panel_direct.cpp','-o',a],check=True)
            r=subprocess.run([a],capture_output=True,text=True);self.assertEqual((r.returncode,r.stdout),(0,'right\n'))
if __name__=='__main__':unittest.main()
