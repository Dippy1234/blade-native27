"""BladeFan: the mode for a temperature (battery/kext/fan_policy.h), and that nothing else is sent to the controller."""
import re,subprocess,tempfile,unittest
from pathlib import Path
import battery_kext
CLANG=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'
class Fan(unittest.TestCase):
    source=Path('battery/kext/BladeFan.cpp').read_text()
    @unittest.skipUnless(CLANG.exists(),'no compiler for macOS programs')
    def test_modes(self):
        with tempfile.TemporaryDirectory() as d:
            subprocess.run([CLANG,'-x','c++','-std=c++17','-Wall','-Werror','tests/fan_policy.cpp','-o',d+'/fan'],check=True)
            degrees,modes,quiet=subprocess.run([d+'/fan'],capture_output=True,text=True,check=True).stdout.splitlines()
        self.assertEqual(degrees,'40 100 0 0')
        self.assertEqual(quiet,'0 1 1 0 0 0 1 0 0')
        self.assertEqual(modes,'1 1 1 3 4 4 4 3 1 1 3 3 4 4 3 4 3 4 3 4')
    def test_sends_only_the_mode(self):
        self.assertEqual(re.findall(r'->sendCommand\((.*)\);',self.source),['kHeat, 1, 0, kModeSet, send, sizeof(send)'])
        self.assertEqual(re.findall(r'->getResponse\((\w+, \d, \d, \w+(?: \? \w+ : \w+)?), nullptr, 0,',self.source),['kHeat, 1, 0, kModeGet','kSystem, 1, 0, on ? kDisplayOn : kDisplayOff','kFan, 1, 1, kFanSpeed'])
        self.assertIn('enum { kHeat = 0x03, kModeGet = 0x02, kModeSet = 0x03, kFan = 0x05, kFanSpeed = 0x01, kSystem = 0x01, kDisplayOff = 0x15, kDisplayOn = 0x16 };',self.source)
    def test_settings_are_not_permanent(self):
        """The kernel's SYSCTL_INT marks a setting permanent; sysctl_register_oid() from a driver then panics at start-up."""
        self.assertNotRegex(self.source,r'(?m)^\s*SYSCTL_(INT|OID|PROC|NODE)\(');self.assertNotIn('CTLFLAG_PERMANENT',self.source)
    def test_the_kernel_answers_a_driver(self):
        """sysctl_root() refuses a driver every setting without CTLFLAG_KERN."""
        x=Path('src/xnu/bsd/kern/kern_newsysctl.c').read_text();self.assertIn('if (from_kernel && !(oid->oid_kind & CTLFLAG_KERN)) {',x)
        own=''.join(p.read_text() for p in Path('rootprobe').glob('*.c'))
        for name in re.findall(r'sysctlbyname\("debug\.(\w+)"',self.source):
            self.assertRegex(own,r'SYSCTL_\w+\(_debug, OID_AUTO, '+name+r', [^,]*CTLFLAG_KERN\b')
        self.assertEqual(self.source.count('sysctlbyname("'),1)
    def test_beside_the_battery(self):
        p=battery_kext.info()['IOKitPersonalities']
        self.assertEqual([p[k]['IOMatchCategory'] for k in('BladeBattery','BladeFan')],['BladeBattery','BladeFan'])
if __name__=='__main__':unittest.main()
