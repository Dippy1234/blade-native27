"""The Surface's Mesa must know its own chip, the Blade's stays, and the signature must fit the changed library."""
import hashlib,struct,subprocess,sys,tempfile,unittest
from pathlib import Path
sys.path.insert(0,'tools')
import gpu_payload as G

def pages_wrong(b):
    at=32
    for _ in range(struct.unpack_from('<I',b,16)[0]):
        c,s=struct.unpack_from('<II',b,at)
        if c==0x1d:sig=struct.unpack_from('<I',b,at+8)[0]
        at+=s
    w=lambda o:struct.unpack_from('>I',b,o)[0]
    book=next(sig+w(sig+16+8*i) for i in range(w(sig+8)) if w(sig+w(sig+16+8*i))==0xfade0c02)
    hashes,slots,limit,shift=book+w(book+16),w(book+28),w(book+32),b[book+39]
    return [i for i in range(slots) if b[hashes+32*i:hashes+32*i+32]!=hashlib.sha256(b[i<<shift:min(limit,(i+1)<<shift)]).digest()]

class Chip(unittest.TestCase):
    def test_chip(self):
        raw=G.MESA.read_bytes()
        self.assertEqual(G.for_chip(raw,False),raw)
        new=G.for_chip(raw,True)
        self.assertEqual(sum(a!=b for a,b in zip(raw,new)),1)
        self.assertEqual(len(raw),len(new))
        with self.assertRaises(Exception):G.for_chip(new,True)
        with tempfile.TemporaryDirectory() as t:
            f=Path(t)/'m.dylib';f.write_bytes(new)
            subprocess.run(['llvm-strip','-x',f],check=True);G.clear_missing(f)
            done=f.read_bytes()
        self.assertEqual(done.count(bytes.fromhex('c7405e8680499a')),1)
        self.assertEqual(pages_wrong(done),[])

if __name__=='__main__':unittest.main()
