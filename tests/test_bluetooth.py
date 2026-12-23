import re,struct,subprocess,sys,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
TEXT=Path('rootprobe/darwin27/bluetooth.inc').read_text()

def table(name):
    body=TEXT.split(f'blade_bt_change {name}[] = {{',1)[1].split('\n};',1)[0]
    rows=re.findall(r'\{(0x[0-9a-f]+), (\d+), \{([^}]*)\}, \{([^}]*)\}, "([^"]+)"\}',body)
    return [(int(a,16),int(n),bytes(int(x,16) for x in w.split(',')),bytes(int(x,16) for x in q.split(',')),what) for a,n,w,q,what in rows]

class Bluetooth(unittest.TestCase):
    def test_table(self):
        for name,count in (('blade_bt_changes',4),('blade_bt_changes_26c91',19)):
            rows=table(name)
            self.assertEqual(len(rows),count)
            for at,n,was,now,what in rows:
                self.assertEqual((len(was),len(now)),(n,n),what)
                self.assertNotEqual(was,now,what)
                self.assertEqual(at>>12,(at+n-1)>>12,what)      # a change lies in one page
    def test_real_program(self):
        """Every change finds its bytes in this Mac's own bluetoothd, and the hash is that program's."""
        path=Path('/usr/sbin/bluetoothd')
        if not path.exists():self.skipTest('no bluetoothd')
        data=path.read_bytes()
        rows=[struct.unpack_from('>5I',data,8+20*i) for i in range(struct.unpack_from('>I',data,4)[0])]
        offset=next(r[2] for r in rows if r[0]==0x1000007)
        about=subprocess.run(['codesign','-dvvv','--arch','x86_64',str(path)],capture_output=True,text=True).stderr
        ours=''.join(re.findall(r'0x([0-9a-f]{2})',TEXT.split('blade_bt_cdhash_26c91[CS_CDHASH_LEN] = {',1)[1].split('};',1)[0]))
        if 'CDHash='+ours not in about:self.skipTest('another macOS build')
        for at,n,was,now,what in table('blade_bt_changes_26c91'):
            self.assertIn(data[offset+at:offset+at+n],(was,now),what)        # now: read under our kernel, which has changed it already

if __name__=='__main__':unittest.main()
