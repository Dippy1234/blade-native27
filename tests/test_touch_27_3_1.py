"""Touch on 27.3.1: the screen's ID per macOS build, and the panel check in SurfaceTHC."""
import os,plistlib,tempfile,unittest
from pathlib import Path
from unittest import mock
import surface_kexts as K,touch_kext as T

class Touch(unittest.TestCase):
    def ident(self,build):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'v.plist';p.write_bytes(plistlib.dumps({'ProductBuildVersion':build}))
            u=Path(d)/'id';u.write_text('01234567-89ab-cdef-0123-456789abcdef\n')
            with mock.patch.dict(os.environ,BLADE_OS_PLIST=str(p)),mock.patch.object(T,'UUID',u):return T.display_id()
    def test_new_macos(self):self.assertEqual(self.ident('26C91'),'F'*8+'-FFFF-FFFF-FFFF-'+'F'*12)
    def test_old_macos(self):self.assertEqual(self.ident('26B131'),'01234567-89AB-CDEF-0123-456789ABCDEF')
    @unittest.skipUnless((K.FOLDER/K.THC).exists(),'the driver is not in git')
    def test_panel_check(self):
        with tempfile.TemporaryDirectory() as d,mock.patch.object(K,'PATCHED',Path(d)):
            new=(K.every_finger()/'Contents/MacOS/SurfaceTHC').read_bytes()
        old=(K.FOLDER/K.THC/'Contents/MacOS/SurfaceTHC').read_bytes()
        changed=[i for i,(a,b) in enumerate(zip(old,new)) if a!=b]
        self.assertEqual(len(old),len(new))
        self.assertTrue(set(changed)<={0x23b7,0x27cf,*range(0x156b,0x1572)},[hex(i) for i in changed])
        self.assertEqual(new[0x156b:0x1574].hex(),'807dc8e80f1f007506')
if __name__=='__main__':unittest.main()
