"""The video engine's commands and the driver's rules for it (rootprobe/gpu), run on this computer without the chip."""
import subprocess,tempfile,unittest
from pathlib import Path
CC=[str(Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'),'-x','c++','-std=c++20','-Wall','-Wextra','-Wno-unused-function','-Wno-missing-field-initializers']
class Video(unittest.TestCase):
    def build(self,source):
        t=tempfile.TemporaryDirectory();self.addCleanup(t.cleanup);out=Path(t.name)/'check'
        r=subprocess.run(CC+['-o',out,source,'-lc++'],capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stderr[-3000:])
        r=subprocess.run([out],capture_output=True,text=True,timeout=30);self.assertEqual(r.returncode,0,r.stdout[-2000:]+r.stderr[-2000:]);return r.stdout
    def test_commands(self):self.assertIn('engine check passed',self.build('tests/gpu/engine_check.cpp'))
    def test_queues(self):self.assertIn('video rules passed',self.build('tests/gpu/video_rules.cpp'))
if __name__=='__main__':unittest.main()
