"""tools/save_efi.sh with pretend folders: everything is copied, the clean folder has three files, a missing file stops it."""
import os,subprocess,tempfile,unittest,zipfile
from pathlib import Path
class Save(unittest.TestCase):
    def run_it(self,d):return subprocess.run(['bash','tools/save_efi.sh'],env=dict(os.environ,BLADE_TEST=str(d)),capture_output=True,text=True)
    def make(self,d):
        for f in ('BOOT/BOOTX64.EFI','BLADE27/MAC.EFI','BLADE27/FLAT.BIN','Other/own file.bin'):
            p=d/'main/EFI'/f;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(f.encode()*99)
        (d/'home').mkdir();(d/'data').mkdir()
    def test_whole(self):
        with tempfile.TemporaryDirectory() as t:
            d=Path(t);self.make(d);r=self.run_it(d);self.assertEqual(r.returncode,0,r.stdout+r.stderr)
            full,clean=(next((d/'home/Surface-EFI').glob(n)) for n in('Full-copy-*','Surface-EFI-*'))
            files=lambda p:sorted(str(f.relative_to(p)) for f in p.rglob('*') if f.is_file())
            self.assertEqual(files(full),files(d/'main'));self.assertEqual(len(files(clean/'EFI')),3)
            self.assertEqual((full/'EFI/Other/own file.bin').read_bytes(),(d/'main/EFI/Other/own file.bin').read_bytes())
            self.assertEqual(len([n for n in zipfile.ZipFile(next((d/'data').glob('*.zip'))).namelist() if n.endswith(('.EFI','.BIN','.bin'))]),7)
            self.assertFalse(list((d/'home/Surface-EFI').glob('.new*')))
    def test_missing(self):
        with tempfile.TemporaryDirectory() as t:
            d=Path(t);self.make(d);(d/'main/EFI/BLADE27/MAC.EFI').unlink();r=self.run_it(d)
            self.assertNotEqual(r.returncode,0);self.assertIn('STOPPED',r.stdout);self.assertFalse(list((d/'home').iterdir()))
if __name__=='__main__':unittest.main()
