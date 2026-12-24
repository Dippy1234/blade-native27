import sys,unittest
from pathlib import Path
sys.path.insert(0,'tools')
import touch_kext

class Ids(unittest.TestCase):
    def test_every_id_macos_can_give_has_a_touch_screen(self):
        """The second is what CGDisplayCreateUUIDFromDisplayID said on the Surface with two outside slots (24 Dec)."""
        first='FFFFFFFF-FFFF-FFFF-FFFF-FFFFFFFFFFFF';ids=touch_kext.display_ids(first)
        self.assertEqual(ids[:2],[first,'8D79CBC9-A4EC-DDE1-12FC-91BA625B13C2']);self.assertEqual(len(set(ids)),3)
        drivers=[v for v in touch_kext.info(first)['IOKitPersonalities'].values() if 'displayUUID' in v]
        self.assertEqual([d['displayUUID'] for d in drivers],ids)
        code=Path('touch/kext/BladeTouch.cpp').read_text()
        for d in drivers:self.assertIn('"'+d['IOPropertyMatch']['Product']+'"',code)
        self.assertIn('TWINS = 2',code)

if __name__=='__main__':unittest.main()
