"""The trial with the screen chip's own firmware (rootprobe/screen_deep.inc, gpu/dmc.h)."""
import subprocess,tempfile,unittest
from pathlib import Path
class ScreenDeep(unittest.TestCase):
    def test_on_a_pretend_chip(self):
        with tempfile.TemporaryDirectory(dir='build') as d:
            r=subprocess.run(['mac-clang++','-std=c++20','-O1','-Wall','-Wextra','-Werror','-fsanitize=undefined,bounds','-fsanitize-trap=all','-D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_EXTENSIVE','tests/screen_deep.cpp','-o',d+'/t'],capture_output=True,text=True)
            self.assertEqual(r.returncode,0,r.stderr[-2500:])
            real=Path('build/display-firmware/tgl_dmc_ver2_12.bin')
            r=subprocess.run([d+'/t']+([str(real)] if real.exists() else []),capture_output=True,text=True,timeout=60);self.assertEqual((r.returncode,r.stdout),(0,'right\n'))
    def test_really_off_and_on_again(self):
        with tempfile.TemporaryDirectory(dir='build') as d:
            r=subprocess.run(['mac-clang++','-std=c++20','-O1','-Wall','-Wextra','-Werror','-Wno-unused-variable','-Wno-misleading-indentation','-fsanitize=undefined,bounds','-fsanitize-trap=all','tests/screen_off.cpp','-o',d+'/t'],capture_output=True,text=True)
            self.assertEqual(r.returncode,0,r.stderr[-2500:])
            r=subprocess.run([d+'/t'],capture_output=True,text=True,timeout=60);self.assertEqual((r.returncode,r.stdout),(0,'right\n'))
    def test_ends_before_anything_else(self):
        b=Path('rootprobe/backlight.inc').read_text();b=b[b.index('blade_screen_power(bool on)\n{'):];on=b[b.index('	} else {\n		if (blade_screen_deep_stop'):]
        self.assertLess(on.index('blade_screen_deep_stop();'),on.index('blade_dpcd_read_locked'))
    def test_not_in_the_kernel(self):
        for p in ('rootprobe/screen_deep.inc','rootprobe/gpu/dmc.h','rootprobe/idle_sysctl.c'):self.assertNotIn('#embed',Path(p).read_text())
if __name__=='__main__':unittest.main()
