import subprocess,tempfile,unittest
from pathlib import Path

class DarkScreen(unittest.TestCase):
    def test_lit_as_before_dark_reads_nothing(self):
        with tempfile.TemporaryDirectory(dir='build') as d:
            r=subprocess.run(['mac-clang++','-std=c++20','-Wall','-Wno-unused-function','-Wno-unused-variable','-Wno-unused-private-field','tests/dark_screen.cpp','-o',f'{d}/t'],capture_output=True,text=True)
            self.assertEqual(r.returncode,0,r.stderr[-1500:])
            r=subprocess.run([f'{d}/t'],capture_output=True,text=True,timeout=20);self.assertEqual((r.returncode,r.stdout.strip()),(0,'right'))
    def test_on_at_the_start(self):
        self.assertIn("' blade-screen-rest=3'",Path('tools/trial_stage.py').read_text())
        s=Path('rootprobe/display.inc').read_text();self.assertLess(s.index('blade_backlight_start('),s.index('blade_screen_rest_start()'))
