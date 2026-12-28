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
    def test_reader_fits_the_kernel_and_sees_a_black_screen(self):    # it was 48 words behind on 28 Dec 2026, and nobody watched the screen
        import re,struct,sys
        n=int(re.search(r'DEEP_WORDS = (\d+)',Path('rootprobe/screen_deep.inc').read_text())[1]);self.assertEqual(set(re.findall(r'(?:now|out)\[(\d\d)\]',Path('rootprobe/idle_sysctl.c').read_text())),{str(n)})
        with tempfile.TemporaryDirectory(dir='build') as d:
            for flags,black in ((0x100,False),(0x700,True)):
                Path(d,'w').write_bytes(struct.pack(f'<{n}I',flags,*[0]*(n-1)));r=subprocess.run([sys.executable,'-I','tools/deep_words.py',d+'/w'],capture_output=True,text=True)
                self.assertEqual((r.returncode,'DID NOT COME BACK' in r.stdout),(0,black),r.stderr)
    def test_one_firmware_everywhere(self):
        import hashlib,re
        s='3c013ef0ad96ba73aee8e5bd04a8e27cc9b1c6e9183b1a83ce124485f325afca'
        for p in ('rootprobe/cs4k.h','tools/install_main.sh','tools/sleep_why.sh'):self.assertIn(s,Path(p).read_text())
        f=Path('build/display-firmware/tgl_dmc_ver2_12.bin')
        if f.exists():self.assertEqual((hashlib.sha256(f.read_bytes()).hexdigest(),f.stat().st_size),(s,int(re.search(r'DARK_FILE = (\d+)',Path('rootprobe/screen_dark.inc').read_text())[1])))
        self.assertEqual(re.search(r'BLADE_DISPLAY_FILE "/System/Volumes/Preboot/([^"]+)"',Path('rootprobe/cs4k.h').read_text())[1],'blade-display-firmware')
    def test_ends_before_anything_else(self):
        b=Path('rootprobe/backlight.inc').read_text();b=b[b.index('blade_screen_power(bool on)\n{'):];on=b[b.index('	} else {\n		if (blade_screen_deep_stop'):]
        self.assertLess(on.index('blade_screen_deep_stop();'),on.index('blade_dpcd_read_locked'))
    def test_not_in_the_kernel(self):
        for p in ('rootprobe/screen_deep.inc','rootprobe/gpu/dmc.h','rootprobe/idle_sysctl.c'):self.assertNotIn('#embed',Path(p).read_text())
if __name__=='__main__':unittest.main()
