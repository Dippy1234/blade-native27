import hashlib,sys,unittest
from pathlib import Path
sys.path.insert(0,'tools')
import metal_bundle as m

class SmallBlocks(unittest.TestCase):
    @unittest.skipUnless(Path('private/metal/libxnu_m2v.dylib').is_file(),'the library is not here')
    def test_only_the_block_size_and_its_hashes_change(self):
        old=(Path('private/metal')/'libxnu_m2v.dylib').read_bytes();new=m.library('libxnu_m2v.dylib')
        self.assertEqual(len(old),len(new))
        at,_=0,0
        o=32
        while int.from_bytes(new[o:o+4],'little')!=0x1d:o+=int.from_bytes(new[o+4:o+8],'little')
        sign=int.from_bytes(new[o+8:o+12],'little')
        code=[i for i in range(0x1811000,0x1812000) if old[i]!=new[i]]
        self.assertEqual(len(code),10)                             # 04000000 -> 00400000 in each
        self.assertEqual(old[:0x1811000],new[:0x1811000]);self.assertEqual(old[0x1812000:sign],new[0x1812000:sign])
        book=sign+int.from_bytes(new[sign+16:sign+20],'big');be=lambda i:int.from_bytes(new[book+i:book+i+4],'big')
        table,count,limit=book+be(16),be(28),be(32)
        for page in range(count):                                  # every page of the file matches its hash
            self.assertEqual(new[table+32*page:table+32*page+32],hashlib.sha256(new[page<<12:min((page+1)<<12,limit)]).digest(),page)

if __name__=='__main__':unittest.main()
