import struct,unittest
from interrupt_layout import targets

class InterruptLayout(unittest.TestCase):
    def test_invalid_targets_and_descriptors(self):
        base=0xffffff8000100000
        text=base+0x3000
        layout=dict(HIB_ADDR=base,TEXT_ADDR=text,TEXT_SIZE=0x1000)
        image=bytearray(0x4000)
        for i in range(256):
            struct.pack_into('<QHBBI',image,16*i,text+8*i,8,0,142,0)
        struct.pack_into('<Q',image,4104,text+2048)
        struct.pack_into('<Q',image,4120,text+2056)
        def check(data):
            return targets(data,layout,base,base+4096)
        self.assertEqual(check(image)['vectors'],256)
        for offset,value in ((0,base),(0,text+8),(8,0),(16*255,text+4096),
                             (4104,text-1),(4120,text+4096)):
            bad=image.copy()
            struct.pack_into('<Q',bad,offset,value)
            with self.assertRaises(ValueError):check(bad)
        with self.assertRaises(ValueError):check(image[:4100])
