import hashlib,struct,sys,unittest
sys.path.insert(0,'tools')
import translator_files as T
def arm(kinds):
    cds=[struct.pack('>II',0xfade0c02,60)+bytes(29)+bytes([k])+bytes([n])*22 for n,k in enumerate(kinds)]
    at=12+8*len(cds);index=b'';body=b''
    for n,c in enumerate(cds):index+=struct.pack('>II',0 if n==0 else 0xfff+n,at+len(body));body+=c
    sign=struct.pack('>III',0xfade0cc0,at+len(body),len(cds))+index+body
    return struct.pack('<8I',0xfeedfacf,0x0100000c,0x80000002,2,1,16,0,0)+struct.pack('<4I',0x1d,16,48,len(sign))+sign,cds
class Own(unittest.TestCase):
    def test_thin_and_universal(self):
        a,cds=arm([2]);want=hashlib.sha256(cds[0]).digest()[:20]
        self.assertEqual(T.arm_facts(a),(0,want,2))
        fat=struct.pack('>II',0xcafebabe,2)+struct.pack('>5I',0x0100000c,0x80000002,0x4000,len(a),14)+struct.pack('>5I',0x0100000c,0x8000000c,0x8000,len(a),14)
        self.assertEqual(T.arm_facts(fat.ljust(0x4000,b'\0')+a),(0x4000,want,2))
    def test_strongest_hash_wins(self):
        a,cds=arm([1,2]);self.assertEqual(T.arm_facts(a)[1:],(hashlib.sha256(cds[1]).digest()[:20],2))
        a,cds=arm([2,1]);self.assertEqual(T.arm_facts(a)[1:],(hashlib.sha256(cds[0]).digest()[:20],2))
    def test_refused(self):
        for bad in (b'\0'*64,arm([9])[0],arm([])[0]):
            with self.assertRaises(ValueError):T.arm_facts(bad)
    def test_entry_size(self):self.assertEqual(T.ENTRY.size,96)
if __name__=='__main__':unittest.main()
