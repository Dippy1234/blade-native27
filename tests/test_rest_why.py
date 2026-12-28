"""What keeps the chip awake (rootprobe/rest_why.h, only read) and fewer pictures while the screen is dark (metal/kext/dark_pace.h)."""
import re,subprocess,tempfile,unittest
from pathlib import Path
class RestWhy(unittest.TestCase):
    def test_reading_and_pace(self):
        with tempfile.TemporaryDirectory(dir='build') as d:
            r=subprocess.run(['mac-clang','-Wall','-Wextra','-Werror','-Wno-unused-parameter','-fsanitize=undefined','-fsanitize-trap=all','-O1','tests/rest_why.c','-o',d+'/t'],capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stderr)
            r=subprocess.run([d+'/t'],capture_output=True,text=True);self.assertEqual((r.returncode,r.stdout),(0,'right\n'))
    def test_ports_rest_and_come_back(self):
        with tempfile.TemporaryDirectory(dir='build') as d:
            r=subprocess.run(['mac-clang','-Wall','-Wextra','-Werror','-fsanitize=undefined','-fsanitize-trap=all','-O1','tests/rest_ports.c','-o',d+'/t'],capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stderr)
            r=subprocess.run([d+'/t'],capture_output=True,text=True);self.assertEqual((r.returncode,r.stdout),(0,'right\n'))
        s=Path('rootprobe/idle_sysctl.c').read_text();self.assertIn('return rest_ask(1 << 21 | 1 << 1 | TRY_WIFI);',s)     # only by hand until it is proven
    def test_only_read(self):
        s=Path('rootprobe/idle_sysctl.c').read_text();s=s[s.index('#include "rest_why.h"'):s.index('blade_rest_why, CTLTYPE')]
        self.assertFalse(re.search(r'\*\(volatile uint32_t \*\)[^;]*\)\s*=[^=]',s));self.assertNotIn('wrmsr',s);self.assertNotIn('0xe8000',s)      # the NVIDIA chip's port: 0:29:0
    def test_both_sides_know_the_same_calls(self):
        names=lambda s:re.findall(r'\(\*(\w+)\)',s)
        a=Path('rootprobe/flip.inc').read_text();b=Path('tools/metal_bundle.py').read_text()
        a=a[a.index('struct blade_flip_calls {'):a.index('};',a.index('struct blade_flip_calls {'))];i=b.index('static struct { uint8_t *(*next)(void)')
        self.assertEqual(names(a),names(b[i:b.index('} bladeFlip;',i)]))
    def test_the_list_has_room_for_all_calls(self):               # one too few: the kernel stopped at every start (28 Dec 2026)
        g=Path('rootprobe/blade_gpu.inc').read_text();a=Path('rootprobe/flip.inc').read_text();a=a[a.index('struct blade_flip_calls {'):];a=a[:a.index('};')]
        self.assertEqual(int(re.search(r'BLADE_FLIP_CALLS = (\d+)',g)[1]),len(re.findall(r'\(\*\w+\)',a)));self.assertIn('void *flip[BLADE_FLIP_CALLS]',g)
        self.assertIn('sizeof(blade_flip_calls) == BLADE_FLIP_CALLS',Path('rootprobe/flip.inc').read_text())
    def test_a_trial_ends_with_the_light(self):
        s=Path('rootprobe/idle_sysctl.c').read_text();b=Path('rootprobe/backlight.inc').read_text()
        t=s[s.index('rest_ask(uint32_t want)'):];self.assertLess(t.index('lck_mtx_lock(rest_lock)'),t.index('!blade_screen_is_dark()'))
        self.assertLess(b.index('__atomic_store_n(&blade_bl_dark, false'),b.index('		blade_rest_lit();'))
if __name__=='__main__':unittest.main()
