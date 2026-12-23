"""The chip's name: another one only when the owner has set it, never for WindowServer, and what the chip can do is not touched."""
import re,unittest
import metal_bundle as m
class Name(unittest.TestCase):
    def setUp(self):self.new=next(b for a,b,_ in m.PLUGIN if a.startswith('static NSString *xcmDev_name(id self, SEL) {'))
    def test_off_unless_set(self):self.assertIn('BladeChipName',self.new);self.assertIn('return shown;',self.new);self.assertIn('if (xcmIsWindowServer()) return;',self.new)
    def test_only_the_name(self):self.assertNotRegex(self.new,'supportsFamily:|registryID|MTLGPUFamily')
    def test_imageio(self):self.assertIn('"/ImageIO"',self.new);self.assertEqual(self.new.count('stringByReplacingOccurrencesOfString:@"Intel(R) "'),2)
if __name__=='__main__':unittest.main()
