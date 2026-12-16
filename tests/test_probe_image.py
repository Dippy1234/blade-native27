import struct,tempfile,unittest
from pathlib import Path
from image import make_esp
from probe_image import inputs
from readback import check

class ProbeImage(unittest.TestCase):
    def test_separate_fallback_and_high_clusters(self):
        loader,probes=inputs()
        self.assertEqual(len(probes),8)
        self.assertNotIn(b'BOOTX64 EFI',probes)
        with tempfile.TemporaryDirectory(dir='build') as directory:
            root=Path(directory)
            esp=root/'esp.img'
            disk=root/'fixture.img'
            pad=root/'first.efi'
            pad.write_bytes(loader.read_bytes())
            with pad.open('ab') as f:f.truncate(33<<20)
            with esp.open('xb') as f:f.truncate(64<<20)
            # The second file starts above the 16-bit cluster limit.
            second=b'SECOND  EFI'
            data=make_esp(esp,loader.read_bytes(),None,{b'FIRST   EFI':pad,second:loader})
            with disk.open('xb') as f:
                f.seek(512)
                f.write(b'EFI PART')
                f.seek(584)
                f.write(struct.pack('<Q',2))
                f.seek(1024+32)
                f.write(struct.pack('<QQ',2048,2048+len(data)//512-1))
                f.seek(1<<20)
                f.write(data)
            check(disk,loader,probes={second:loader})
            where=data.index(second)
            self.assertGreater(struct.unpack_from('<H',data,where+20)[0],0)
            with disk.open('r+b') as f:
                f.seek((1<<20)+where+20)
                f.write(bytes(2))
            with self.assertRaises(ValueError):check(disk,loader,probes={second:loader})
