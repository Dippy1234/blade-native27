"""USB hubs: Apple's driver is in the Surface's kernel, with its Intel part and its rules for all hub speeds."""
import unittest
from pathlib import Path
from collection_probe import ROOT
from drivers import DESKTOP_PROVIDERS,scan
from root_mount import SURFACE_HUBS
import plistlib
class Hubs(unittest.TestCase):
    @unittest.skipUnless(ROOT.exists(),"no copy of Apple's drivers")
    def test_there(self):
        graph=scan(ROOT,extra=(*DESKTOP_PROVIDERS,*SURFACE_HUBS))
        for name in ('com.apple.driver.usb.AppleUSBHub','com.apple.driver.AppleUSBHostMergeProperties'):self.assertEqual(graph[name]['state'],'Intel slice')
        for name in graph['com.apple.driver.usb.AppleUSBHub']['dependencies']:self.assertIn(graph[name]['state'],('Intel slice','plist only','kernel interface required'))
        rules=plistlib.loads((ROOT/graph['com.apple.driver.usb.AppleUSBHub']['path']).read_bytes())['IOKitPersonalities'].values()
        self.assertLessEqual({'AppleUSB20Hub','AppleUSB30Hub'},{r['IOClass'] for r in rules if r.get('bDeviceClass')==9})
    def test_used(self):
        self.assertIn('*SURFACE_HUBS',Path('tools/root_mount.py').read_text())
if __name__=='__main__':unittest.main()
