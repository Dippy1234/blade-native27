import unittest
from pathlib import Path
import gpu_payload as g
class ForSafari(unittest.TestCase):
    def test_the_one_place(self):
        old=g.MESA.read_bytes();new=g.for_safari(old);d=[i for i in range(len(old)) if old[i]!=new[i]] if old!=new else []
        self.assertEqual(len(old),len(new));self.assertLessEqual(len(d),10);self.assertEqual(new.count(b'/usr/lib\0\0'),1);self.assertNotIn(b'/dev/null\0',new)
        self.assertEqual(sum(old[i]==2 and new[i]==0 for i in d),1)
        with self.assertRaises(Exception):g.for_safari(new)                      # not twice
    def test_a_changed_file_stops_the_build(self):
        import shutil,sys,tempfile
        if sys.platform!='darwin':self.skipTest('needs codesign')
        with tempfile.TemporaryDirectory() as d:
            f=Path(d)/'x.dylib';shutil.copyfile('private/metal/libvulkan.1.dylib',f);g.signed(f)
            data=bytearray(f.read_bytes());data[0x3000]^=1;bad=Path(d)/'y.dylib';bad.write_bytes(data)
            with self.assertRaises(Exception):g.signed(bad)
if __name__=='__main__':unittest.main()
