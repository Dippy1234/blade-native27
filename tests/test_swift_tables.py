"""hao/tables: the lists of Swift values stored differently by Intel and ARM code hold rows for the macOS we build for."""
import re,sys,unittest
from pathlib import Path
R=Path(__file__).resolve().parent.parent;sys.path.insert(0,str(R/'tools'))
import swift_tables as T
NEW='ea282c3b6ef035c2924db2b5aefc07e3'                                   # AppStoreKit of 27.3.1
class Tables(unittest.TestCase):
    def test_sorted(self):
        for n in ('mpenum_gen.inc','archdiff_gen.inc','frozenstruct_gen.inc'):
            k=[(m[1],int(m[2],16)) for m in re.finditer(r'^    \{"([0-9a-f]{32})", (0x[0-9a-f]+)',(R/'hao/tables'/n).read_text(),re.M)]
            self.assertEqual(k,sorted(set(k)),n);self.assertGreater(len(k),80)
        self.assertGreater(sum(r[0]==NEW for r in T.old_rows(R/'hao/tables')),15)
    def test_store_titles(self):
        """No titles is 2 in Intel code and 1 in ARM code: the App Store retained the 2 and died. Each function's values must carry its own number."""
        t=(R/'hao/tables/swiftcall_gen.inc').read_text();f=re.findall(r'^    \{"(\S+)", "(\w+)", \w+, \w+, (\d+), (\d+)\}',t,re.M);v=[int(x) for x in re.findall(r'^    \{(\d+), "',t,re.M)]
        self.assertEqual(sum(x[1]==NEW for x in f),2)
        for i,(_,_,first,n) in enumerate(f):self.assertEqual(v[int(first):int(first)+int(n)],[i]*int(n))
    def test_layout(self):
        p=(0,b'\x07'+bytes(6)+b'\xff');a=(0,b'\x07'+bytes(6)+b'\xf0')         # an object pointer's free bits: Intel, ARM
        self.assertEqual(T.row(2,0,p,a)[:7],(2,0,0x7fe,3,0x7e,0,0));self.assertEqual(T.row(9,2,p,a)[:5],(9,2,0x7f6,3,0x76));self.assertEqual(T.row(59,15,p,a)[:5],(59,15,1988,0,68))
        self.assertEqual(T.row(2,1,(0,b'\xfe'),(0,b'\xfe'))[3],7)
if __name__=='__main__':unittest.main()
