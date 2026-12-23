import re,subprocess,sys,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
class TouchReport(unittest.TestCase):
    def test_fingers(self):
        with tempfile.TemporaryDirectory() as d:
            subprocess.run(['mac-clang++','-std=c++20','-Itouch/kext','-o',f'{d}/t','tests/touch_report.cpp'],cwd=ROOT,check=True)
            subprocess.run([f'{d}/t'],check=True)
    def test_descriptor(self):
        # Every contact says "touch valid" (0x47), or macOS calls it a hand and the Dock ignores it; 25 bytes in all.
        text=(ROOT/'touch/kext/touch_report.h').read_text()
        nums=lambda s:[int(x,16) for x in re.findall(r'0x([0-9a-f]{2})\b',s)]
        b=nums(text[text.index('#define TOUCH_FINGER'):text.index('const uint8_t kTouchDescriptor')])
        size=count=bits=0;use=[];i=0
        while i<len(b):
            n=[0,1,2,4][b[i]&3];v=int.from_bytes(bytes(b[i+1:i+1+n]),'little');t=b[i]&0xfc;i+=1+n
            if t==0x74:size=v
            elif t==0x94:count=v
            elif t==0x08:use.append(v)
            elif t==0x80:bits+=size*count
        self.assertEqual(bits,48)
        self.assertEqual(use,[0x22,0x42,0x32,0x47,0x51,0x30,0x31])
if __name__=='__main__':unittest.main()
