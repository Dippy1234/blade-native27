import json,subprocess,sys,unittest
from collection_probe import OUT,KERNEL,ROOT,inspect,scan,verify,checked_layout

class Collection(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        subprocess.run([sys.executable,'tools/collection_probe.py'],check=True)
        cls.meta=checked_layout()
        cls.raw=(OUT/'zero-slide.bin').read_bytes()
        cls.entry=inspect(str(KERNEL))['rip']
        cls.graph=scan(ROOT)
    def test_handoff(self):
        subprocess.run([sys.executable,'tools/handoff.py','--collection'],check=True)
        self.assertEqual(self.meta['images'],41)
        self.assertFalse(self.meta['transfer'])
        from transition import check
        self.assertFalse(check()["executed"])
    def test_efi_snapshot(self):
        subprocess.run(["bash","efi/preflight.sh","--collection"],check=True)
        subprocess.run(["clang","-Isrc/xnu/pexpert","-include","build/preflight-collection/range.h","-O2","-Wall","-Werror",
                        "-fshort-wchar","tests/collection_efi.c","-o","build/mock-collection"],check=True)
        subprocess.run(["build/mock-collection",OUT/"zero-slide.bin"],check=True)
    def test_wrong_slide(self):
        with self.assertRaises(ValueError):
            verify(self.raw,dict(self.meta,slide=4096),self.graph,self.entry)
    def test_truncation(self):
        with self.assertRaises(ValueError):
            verify(self.raw[:-1],self.meta,self.graph,self.entry)
    def test_corrupt_header_entry_or_identifier(self):
        for pos in [self.meta["header"],self.meta["boot_cr3"]-0x100000+8192,self.entry-self.meta['base'],
                    self.raw.index(bytes.fromhex(self.meta['uuid']),self.meta['header'])]:
            with self.subTest(pos=pos),self.assertRaises(ValueError):
                verify(self.raw[:pos]+bytes([self.raw[pos]^1])+self.raw[pos+1:],
                       self.meta,self.graph,self.entry)
