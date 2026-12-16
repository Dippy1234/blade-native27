import struct,unittest
from desktop import audit,PROGRAMS
from lzvn import decode,fork

class Desktop(unittest.TestCase):
    def test_staged_runtime(self):
        report=audit()
        self.assertFalse(report['executed'] or report['abi_verified'])
        self.assertTrue(report['hao_entry_exported'])
        self.assertEqual(report['timeline_sha256'],'5a2257afb50790aeed3b302059e5158f7c03a7b47274baa9c9ed46804f58ae27')
        self.assertEqual(set(report['programs']),set(PROGRAMS))
        for name,row in report['programs'].items():
            with self.subTest(name=name):
                self.assertEqual(row['imports'],['_hao_self_main'])
                self.assertFalse(row['unresolved_strong'])
        self.assertEqual(report['programs']['Finder']['images'],1234)

    def test_lzvn(self):
        end=b'\x06'+bytes(7)
        self.assertEqual(decode(b'\x06abc',3),b'abc')
        self.assertEqual(decode(b'\xe2ab\x00\x02\xf2'+end,7),b'abababa')
        self.assertEqual(decode(b'\xe1z\xa0\x04\x00'+end,4),b'zzzz')
        for raw in (b'',b'\xe1',b'\xf4'+end,b'\xe2ab'+end,b'\xd0'+end,
                    b'\xe1a\x00\x02'+end,b'\xe1a\x00\x01'+end[:-1]):
            with self.assertRaises(ValueError):decode(raw,4)

    def test_resource_offsets(self):
        def read(start,end):
            return b''.join(fork(struct.pack('<II',start,end)+b'\x06abc',3))
        self.assertEqual(read(8,12),b'abc')
        for pair in [(4,12),(8,11),(8,13),(12,12)]:
            with self.assertRaises(ValueError):read(*pair)
