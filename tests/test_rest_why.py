"""What keeps the chip awake (rootprobe/rest_why.h, only read) and fewer pictures while the screen is dark (metal/kext/dark_pace.h)."""
import re,subprocess,tempfile,unittest
from pathlib import Path
class RestWhy(unittest.TestCase):
    def test_reading_and_pace(self):
        with tempfile.TemporaryDirectory(dir='build') as d:
            r=subprocess.run(['mac-clang','-Wall','-Wextra','-Werror','-Wno-unused-parameter','-fsanitize=undefined','-fsanitize-trap=all','-O1','tests/rest_why.c','-o',d+'/t'],capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stderr)
            r=subprocess.run([d+'/t'],capture_output=True,text=True);self.assertEqual((r.returncode,r.stdout),(0,'right\n'))
    def test_only_read(self):
        s=Path('rootprobe/idle_sysctl.c').read_text();s=s[s.index('#include "rest_why.h"'):s.index('blade_rest_why, CTLTYPE')]
        self.assertFalse(re.search(r'\*\(volatile uint32_t \*\)[^;]*\)\s*=[^=]',s));self.assertNotIn('wrmsr',s);self.assertNotIn('0xe8000',s)      # the NVIDIA chip's port: 0:29:0
    def test_both_sides_know_the_same_calls(self):
        names=lambda s:re.findall(r'\(\*(\w+)\)',s)
        a=Path('rootprobe/flip.inc').read_text();b=Path('tools/metal_bundle.py').read_text()
        a=a[a.index('struct blade_flip_calls {'):a.index('};',a.index('struct blade_flip_calls {'))];i=b.index('static struct { uint8_t *(*next)(void)')
        self.assertEqual(names(a),names(b[i:b.index('} bladeFlip;',i)]))
if __name__=='__main__':unittest.main()
