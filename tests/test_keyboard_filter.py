import os,re,subprocess,tempfile,unittest
from pathlib import Path
from unittest import mock
import translator_files as T
R=Path(__file__).resolve().parent.parent;O=R/'build/keyboard';CC=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang++'
IN=re.search(r'blade_tr_keys_in\[\] = "([^"]+)"',(R/'rootprobe/translator.c').read_text())[1]
class Keyboard(unittest.TestCase):
    @unittest.skipUnless((O/'filter.o').exists() and CC.exists(),'needs tools/keyboard_filter.sh')
    def test_keys(self):
        """Holding delete repeats and stops, Caps Lock and its light go on and off; made-up keys and a stand-in keyboard."""
        with tempfile.TemporaryDirectory() as d:
            subprocess.run([CC,'-O1','-fobjc-arc','-fblocks','-w','-std=gnu++20','-I',O/'include','-include',R/'keyboard/private.h',R/'tests/keyboard_filter.mm',O/'filter.o',O/'utility.o',O/'state.o',
                *'-framework IOKit -framework Foundation -framework CoreFoundation -lobjc -o'.split(),f'{d}/check'],check=True,capture_output=True)
            out=subprocess.run([f'{d}/check'],capture_output=True,text=True,timeout=30);self.assertEqual(out.returncode,0,out.stdout);self.assertIn('PASSED',out.stdout)
    @unittest.skipUnless((O/'IOHIDKeyboardFilter').exists(),'needs tools/keyboard_filter.sh')
    def test_the_kernel_looks_where_the_pack_has_it(self):
        with tempfile.TemporaryDirectory() as d,mock.patch.dict(os.environ,{'BLADE_KEYS':str(O/'IOHIDKeyboardFilter')}):
            t=Path(d);(t/'out/usr/lib').mkdir(parents=True);(t/'e').mkdir();(t/'e/manifest.json').write_text('{"files":[]}')
            self.assertEqual([m for f,m,_ in T.collect(t/'out',t/'e',t)[0] if f==IN+'IOHIDKeyboardFilter'],[0o755])
            (t/'bad').write_bytes(b'not it')
            with mock.patch.dict(os.environ,{'BLADE_KEYS':str(t/'bad')}),self.assertRaises(ValueError):T.collect(t/'out',t/'e',t)
    @unittest.skipUnless((O/'scroll.o').exists() and CC.exists(),'needs tools/keyboard_filter.sh')
    def test_scrolling(self):
        with tempfile.TemporaryDirectory() as d:
            subprocess.run([CC,'-O1','-fobjc-arc','-fblocks','-w','-std=gnu++20','-I',O/'include','-include',R/'keyboard/private.h',R/'tests/scroll_filter.mm',O/'scroll.o',*(O/f'curve{x}.o' for x in('','Algorithm','Table')),
                *'-framework IOKit -framework Foundation -framework CoreFoundation -lobjc -o'.split(),f'{d}/check'],check=True,capture_output=True)
            out=subprocess.run([f'{d}/check',str(O/'IOHIDPointerScrollFilter')],capture_output=True,text=True,timeout=30);print(out.stdout) if os.environ.get('SHOW') else None;self.assertEqual(out.returncode,0,out.stdout+out.stderr);self.assertIn('PASSED',out.stdout)
    @unittest.skipUnless((O/'IOHIDPointerScrollFilter').exists(),'needs tools/keyboard_filter.sh')
    def test_the_scroll_filter_is_where_macos_and_the_kernel_look(self):
        s=(R/'rootprobe/translator.c').read_text();where=re.search(r'blade_tr_scroll_in\[\] = "([^"]+)"',s)[1]
        self.assertIn('{ blade_tr_scroll_in, "IOHIDPointerScrollFilter"',s);longest=re.search(r'blade_tr_d2d_in\[\] = "([^"]+)"',s)[1]
        self.assertLess(len(where+'IOHIDPointerScrollFilter')+2,len(longest)+1+32)
        if Path('/System/Library/HIDPlugins').exists():self.assertTrue(Path('/'+where+'IOHIDPointerScrollFilter').exists())
        with tempfile.TemporaryDirectory() as d,mock.patch.dict(os.environ,{'BLADE_SCROLL':str(O/'IOHIDPointerScrollFilter')}):
            t=Path(d);(t/'out/usr/lib').mkdir(parents=True);(t/'e').mkdir();(t/'e/manifest.json').write_text('{"files":[]}')
            self.assertEqual([m for f,m,_ in T.collect(t/'out',t/'e',t)[0] if f==where+'IOHIDPointerScrollFilter'],[0o755])
    @unittest.skipUnless(Path('/System/Library/HIDPlugins').exists(),'not macOS')
    def test_the_folder_is_in_this_macos(self):self.assertTrue(Path('/'+IN+'IOHIDKeyboardFilter').exists())
