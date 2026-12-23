import struct,subprocess,tempfile,unittest
from pathlib import Path
import panel_profile as p
CLANG=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'

def edid(points,gamma=2.2):
    e=bytearray(128);e[:8]=bytes((0,255,255,255,255,255,255,0));e[23]=round(gamma*100-100)
    v=[round(x*1024) for q in points for x in q]
    for i,x in enumerate(v):e[27+i]=x>>2
    low=0
    for x in v:low=low<<2|x&3
    e[25],e[26]=low>>8,low&255
    return bytes(e)
SRGB=((.64,.33),(.30,.60),(.15,.06),(.3127,.3290))

class Profile(unittest.TestCase):
    def test_srgb_gives_srgbs_numbers(self):
        points,gamma=p.colours(edid(SRGB))
        for a,b in zip(points,SRGB):
            for x,y in zip(a,b):self.assertAlmostEqual(x,y,delta=.0006)
        self.assertAlmostEqual(gamma,2.2)
        got,_=p.matrices(points)
        for r,want in zip(got,((.4361,.3851,.1431),(.2225,.7169,.0606),(.0139,.0971,.7141))):
            for x,y in zip(r,want):self.assertAlmostEqual(x,y,delta=.003)
        for r,w in zip(got,p.D50):self.assertAlmostEqual(sum(r),w,places=5)

    def test_nonsense_refused(self):
        for bad in (bytes(128),edid(((0,0),)*4),edid(((.3,.3),(.31,.3),(.3,.31),(.31,.33)))):
            with self.assertRaises(SystemExit):p.profile(bad)

    @unittest.skipUnless(CLANG.exists(),'needs macOS')
    def test_macos_takes_it(self):
        with tempfile.TemporaryDirectory() as t:
            f=Path(t)/'a.icc';f.write_bytes(p.profile(edid(SRGB)))
            self.assertEqual(struct.unpack('>I',f.read_bytes()[:4])[0],f.stat().st_size)
            subprocess.run([CLANG,'-fobjc-arc','-Wall','-Wextra','-Werror','tests/profile_view.m','-framework','AppKit','-o',t+'/view'],check=True)
            said=subprocess.run([t+'/view',f],capture_output=True,text=True).stdout.strip().split('|')
            self.assertEqual(said[:3],['Surface Laptop Studio','1','clean'])
            red,green,blue=map(float,said[3].split())
            self.assertAlmostEqual(green,.5,delta=.03);self.assertLess(red+blue,.06)

if __name__=='__main__':unittest.main()
