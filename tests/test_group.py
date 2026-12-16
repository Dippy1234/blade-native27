"""Exercise the offline group parser against a private copy. No mounts."""
import json,struct,unittest
from pathlib import Path
from system_image import START,system,regular
from apfs_files import Volume

class Group(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        items=sorted(Path('build').glob('system-26B131-group-*/system.json'),key=lambda p:p.stat().st_mtime)
        if not items:raise unittest.SkipTest('No grouped offline fixture')
        cls.meta=json.loads(items[-1].read_text())
        cls.image=items[-1].parent/'disk.img'

    def test_path_limits(self):
        with regular(self.image) as f:
            v=Volume(f,START*512,self.meta['size'],self.meta['volume_block'])
            with self.assertRaises(ValueError):v.read('sbin/launchd',4096)
            with self.assertRaises(ValueError):v.lookup('sbin/../etc')
            with self.assertRaises(ValueError):v.block(self.meta['size']//4096)
            with self.assertRaises(FileNotFoundError):v.lookup('sbin/no-such-blade-probe')

    def test_reject_different_group_even_if_checksummed(self):
        start=START*512
        pos=start+self.meta['members']['Data']['block']*4096
        with regular(self.image) as f:
            class Altered:
                fileno=f.fileno
                seek=f.seek
                def read(self,n):
                    here=f.tell()
                    b=bytearray(f.read(n))
                    if here==pos:
                        b[1008]^=1
                        a=c=0
                        for w in struct.unpack_from('<1022I',b,8):a+=w;c+=a
                        m=0xffffffff
                        lo=m-(a+c)%m
                        struct.pack_into('<II',b,0,lo,m-(a+lo)%m)
                    return bytes(b)
            with self.assertRaises(ValueError):system(Altered(),start,self.meta['size'])
