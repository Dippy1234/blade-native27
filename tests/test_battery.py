"""BladeBattery: what the controller's numbers become for macOS (battery/kext/battery_math.h), and that the driver only asks."""
import re,subprocess,tempfile,unittest
from pathlib import Path
import battery_kext

CLANG=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'
NO=0xffffffff
KEYS='ok external charging full percent voltage remaining capacity design cycles amperage minutes'.split()
#        unit design full  mV    cycles state rate  left  mV   charger smoothed rate
EMPTYING=(0,58000,50000,7580,120,1,15000,25000,7500,0,15000)
CASES={'emptying':EMPTYING,'charging':(0,58000,50000,7580,120,2,30000,25000,7900,1,30000),
    'full':(0,58000,50000,7580,120,0,0,50000,8600,1,0),'over full':(0,58000,50000,7580,120,0,0,50700,8600,1,0),
    'no rate':(0,58000,50000,7580,NO,1,NO,25000,7500,0,0),'mAh':(1,7600,6600,7580,120,1,2000,3300,7500,0,2000),
    'plugged but emptying':(0,58000,50000,7580,120,1,5000,25000,7500,1,5000),
    'no full capacity':(0,58000,0,7580,120,1,15000,25000,7500,0,15000),'no voltage':(0,58000,50000,7580,120,1,15000,25000,0,0,15000),
    'unknown left':(0,58000,50000,7580,120,1,15000,NO,7500,0,15000),'both ways':(0,58000,50000,7580,120,3,15000,25000,7500,0,15000)}

@unittest.skipUnless(CLANG.exists(),'no compiler for macOS programs')
class View(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with tempfile.TemporaryDirectory() as d:
            subprocess.run([CLANG,'-x','c++','-std=c++17','-Wall','-Werror','tests/battery_view.cpp','-o',d+'/view'],check=True)
            lines=subprocess.run([d+'/view'],input='\n'.join(' '.join(map(str,c)) for c in CASES.values()),
                capture_output=True,text=True,check=True).stdout.splitlines()
        cls.smooth=lines.pop()
        cls.got={k:dict(zip(KEYS,map(int,l.split()))) for k,l in zip(CASES,lines)}
    def has(self,case,**want):
        self.assertEqual({k:self.got[case][k] for k in want},want)
    def test_emptying(self):
        self.has('emptying',ok=1,external=0,charging=0,full=0,percent=50,voltage=7500,remaining=3298,capacity=6596,design=7651,
            cycles=120,amperage=-2000,minutes=100)
    def test_charging(self):self.has('charging',ok=1,external=1,charging=1,percent=50,amperage=3797,minutes=50)
    def test_full(self):
        self.has('full',ok=1,external=1,charging=0,full=1,percent=100,amperage=0,minutes=65535)
        self.has('over full',ok=1,percent=100)
    def test_unknown_rate_and_cycles(self):self.has('no rate',ok=1,amperage=0,minutes=65535,cycles=0)
    def test_milliamps(self):self.has('mAh',ok=1,percent=50,remaining=3300,capacity=6600,amperage=-2000,minutes=99)
    def test_plugged_but_emptying(self):self.has('plugged but emptying',external=1,charging=0,full=0,minutes=65535)
    def test_nonsense_is_refused(self):
        for case in('no full capacity','no voltage','unknown left','both ways'):
            with self.subTest(case):self.has(case,ok=0)
    def test_smoothing(self):self.assertEqual(self.smooth,'1000 1250 2000 0')

class Driver(unittest.TestCase):
    source=Path('battery/kext/BladeBattery.cpp').read_text()
    def test_only_reads(self):
        """Commands 1, 2, 3 and 13 are questions; 4 sets an alarm level, others change charging. Nothing is ever sent along."""
        self.assertEqual(re.findall(r'\bk(Status|Details|Now|Charger) = (0x\w+)',self.source),
            [('Status','0x01'),('Details','0x02'),('Now','0x03'),('Charger','0x0d')])
        self.assertEqual(len(re.findall(r'->getResponse\(',self.source)),1)
        self.assertIn('getResponse(kGroup, 1, 1, command, nullptr, 0,',self.source)
        self.assertLessEqual(set(re.findall(r'\bask\((k\w+)',self.source)),{'kStatus','kDetails','kNow','kCharger'})
        self.assertNotIn('sendCommand',self.source)
    def test_apples_lists_are_made(self):
        """IOKit calls init(dictionary); IOPMPowerSource makes its lists in init(void) only. Missing it was a panic at start-up."""
        self.assertRegex(self.source,r'BladeBattery::init\(OSDictionary \*personality\)\n\{\n\treturn IOPMPowerSource::init\(\) && IOService::init\(personality\);')
    def test_sits_beside_the_keyboard(self):
        """Its own match category, so that it takes nothing from other drivers of the controller."""
        p=battery_kext.info()['IOKitPersonalities']['BladeBattery']
        self.assertEqual((p['IOProviderClass'],p['IOMatchCategory']),('SurfaceSerialHubDriver','BladeBattery'))
if __name__=='__main__':unittest.main()
