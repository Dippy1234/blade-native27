import unittest,subprocess
from pathlib import Path
import install_survey as app

class Staging(unittest.TestCase):
    def test_return_only(self):
        subprocess.run(['clang','-O2','-Wall','-Werror','-Isrc/xnu/pexpert','-fshort-wchar',
                        'tests/staging.c','-o','build/mock-stage'],check=True)
        subprocess.run(['build/mock-stage'],check=True,timeout=5)

    def test_loader(self):
        subprocess.run(['python3','tools/staging.py'],check=True)
        data=Path('build/staging/STAGE.EFI').read_bytes()
        self.assertEqual(app.digest(data),app.STAGING)
        self.assertIn('XNU staged'.encode('utf-16le'),data)

    def test_staging_desktop(self):
        from unittest.mock import patch
        from tempfile import TemporaryDirectory
        import json
        with TemporaryDirectory() as folder:
            p=Path(folder)
            root=p/'mount'
            dest=root/'EFI/BOOT/BOOTX64.EFI'
            dest.parent.mkdir(parents=True)
            original=app.SOURCE.read_bytes()
            dest.write_bytes(original)
            link=p/'micron'
            armed=app.PROJECT/'build/staging/STAGE.EFI'
            mounted=root
            def command(*args):
                nonlocal mounted
                self.assertEqual(args,('/usr/bin/udisksctl','unmount','-b',str(link)))
                mounted=None
            with patch.multiple(app,PROJECT=p,STAGE_SOURCE=armed,identify=lambda:(link,mounted),
                                fingerprint=lambda x:(link,1,'2'),command=command):
                decisions=iter([True,False])
                app.install_staging(link,root,lambda *args:next(decisions))
                self.assertEqual(dest.read_bytes(),original)
                app.install_staging(link,root,lambda *args:True)
                self.assertIsNone(mounted)
                self.assertEqual(app.digest(dest.read_bytes()),app.STAGING)
                receipt,=p.rglob('verified.json')
                self.assertEqual(json.loads(receipt.read_text())['previous'],app.EXPECTED)
                self.assertEqual((receipt.parent/'EFI/BOOT/BOOTX64.EFI').read_bytes(),original)
                app.deploy(root,p/'backup',original,lambda:None)
                self.assertEqual(dest.read_bytes(),original)
