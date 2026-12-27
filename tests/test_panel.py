import shutil,subprocess,sys,tempfile,unittest
from pathlib import Path
import about_picture,light_kext,metal_bundle
CLANG=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'

class Panel(unittest.TestCase):
    def test_description(self):
        cc=CLANG if CLANG.exists() else shutil.which('clang++')
        with tempfile.TemporaryDirectory() as t:
            for extra in ([],['-fsanitize=address,undefined','-fno-sanitize-recover=all']):
                made=subprocess.run([cc,'-O1','-std=c++17','-xc++','-Wall','-Wextra','-Werror',*extra,'tests/panel_view.cpp','-o',t+'/a'],capture_output=True,text=True)
                if extra and made.returncode:continue       # no sanitizer library on this machine
                self.assertEqual(made.returncode,0,made.stderr)
                ran=subprocess.run([t+'/a'],capture_output=True,text=True)
                self.assertEqual((ran.returncode,ran.stdout),(0,'OK\n'),ran.stderr[-1500:])

    def test_not_the_displays_identity(self):
        # A real IODisplayEDID would change the display's UUID, which touch and the saved sizes go by.
        text=Path('rootprobe/display.inc').read_text()+Path('rootprobe/panel.inc').read_text()
        self.assertNotIn('setProperty("IODisplayEDID',text)
        self.assertLess(text.index('edid_nameless(e)'),text.index('return e;'))
        self.assertLess(text.index('nub->attach(platform)'),text.index('nub->attach(chip)'))

    def test_light_service(self):
        self.assertIn('com.apple.iokit.IOHIDFamily',light_kext.info()['OSBundleLibraries'])

    @unittest.skipUnless((metal_bundle.KEXTS/'XnuDisplay/XnuDisplay.cpp').exists(),'needs the original drivers')
    def test_sizes_and_brightness(self):
        text=metal_bundle.changed(metal_bundle.KEXTS/'XnuDisplay/XnuDisplay.cpp',metal_bundle.for_surface(metal_bundle.PANEL))
        self.assertIn('kLarger[] = {{4, 3}, {6, 5}, {3, 2}, {8, 5}};',text)       # 1600x1067 first: its number is remembered
        w=2400*4//3&~15;self.assertEqual((w,(w*1600//2400+1)&~1),(3200,2134))      # shown as 1600x1067
        self.assertIn('OSSymbol::withCString("usable-linear-brightness")',text)
        self.assertIn('name == fBrightness ? fLinear : fBrightness, fValue',text)

if __name__=='__main__':unittest.main()
