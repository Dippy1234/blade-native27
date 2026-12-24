"""The start-up menu (efi/picker.c) with pretend firmware: every item starts its own loader, by keys and by touch."""
import subprocess,sys,tempfile,unittest
from pathlib import Path
sys.path.insert(0,'tools')
import picker_art
ALL='MAC.EFI,TEST.EFI,MODEL.EFI,NEW.EFI,RECOVERY.EFI'
class Picker(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory();t=Path(cls.tmp.name)
        picker_art.build(t);cls.tool=t/'harness';cls.shot=t/'shot.ppm'
        subprocess.run([Path.home()/'xnu86-kit/gpu-build/bin/mac-clang','-O1','-fshort-wchar','-fsanitize=undefined','-fno-sanitize-recover','-fno-sanitize=alignment,function',
            '-fsanitize-trap=undefined','-w',f'-I{t}','-o',cls.tool,'tests/picker_harness.c'],check=True)
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def run_it(self,where,files,keys):
        r=subprocess.run([self.tool,self.shot,where,files,keys],capture_output=True,text=True,timeout=30)
        self.assertEqual(r.returncode,0,r.stderr);return r.stdout.strip()
    def test_keys(self):
        for keys,what in (('','waits'),('e','start MAC.EFI'),('re','start TEST.EFI'),('rre','start MODEL.EFI'),('rrre','start NEW.EFI'),('rrrre','start RECOVERY.EFI'),
                          ('rrrrre','shut down'),('le','restart'),('rrrrrrre','start MAC.EFI')):
            self.assertEqual(self.run_it('usb',ALL,keys),what,keys)
    def test_taps(self):
        for x,what in ((480,'start MAC.EFI'),(840,'start TEST.EFI'),(1200,'start MODEL.EFI'),(1560,'start NEW.EFI'),(1920,'start RECOVERY.EFI'),(660,'waits')):
            self.assertEqual(self.run_it('usb',ALL,f'@{x},720'),what)
    def test_diagnose(self):                                    # the space bar, as in OpenCore; hidden otherwise
        for where,keys,what in (('inside','s','waits'),('inside','se','start MAC.EFI'),('inside','sre','start MAC.EFI -v'),('inside','ssssre','start MAC.EFI -v'),
                                ('inside','s.sre','shut down'),('usb','.sre','start MAC.EFI -v'),('usb','re','shut down')):
            self.assertEqual(self.run_it(where,'MAC.EFI',keys),what,(where,keys))
        self.assertEqual(self.run_it('usb','MAC.EFI,RECOVERY.EFI','.srre'),'start MAC.EFI -v')
    def test_as_before(self):
        self.assertEqual(self.run_it('inside','MAC.EFI',''),'start MAC.EFI')            # the laptop's own drive: at once
        self.assertEqual(self.run_it('usb','MAC.EFI,RECOVERY.EFI','re'),'start RECOVERY.EFI')
        self.assertEqual(self.run_it('usb','MAC.EFI,RECOVERY.EFI','@1020,720'),'start MAC.EFI')
        self.assertEqual(self.run_it('usb','MAC.EFI,NEW.EFI','re'),'start NEW.EFI')
if __name__=='__main__':unittest.main()
