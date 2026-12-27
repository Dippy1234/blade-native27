"""The kernel's pack must hold our faster graphics translator: the old one came back by itself on 27 Dec 2026."""
import hashlib,unittest
from pathlib import Path
import metal_bundle
@unittest.skipUnless(Path(metal_bundle.OURS[0]).exists(),'needs the built translator')
class Pack(unittest.TestCase):
    def test_ours_is_packed(self):
        data=metal_bundle.library('libxnu_m2v.dylib')
        self.assertIn(b'render_encoder_later',data)
        ready=Path('build/new-m2v/sha256')
        if ready.exists():self.assertEqual(hashlib.sha256(data).hexdigest(),ready.read_text().strip())
if __name__=='__main__':unittest.main()
