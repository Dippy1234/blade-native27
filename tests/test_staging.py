import unittest,subprocess
from pathlib import Path
import install_survey as app

class Staging(unittest.TestCase):
    def test_pci_inventory(self):
        subprocess.run(['clang','-O2','-Wall','-Wextra','-Werror','tests/pci.c','-o','build/mock-pci'],check=True)
        subprocess.run(['build/mock-pci'],check=True,timeout=5)
        subprocess.run(['clang','-O2','-Wall','-Wextra','-Werror',
                        'tests/usb_handoff.c','-o','build/test-usb-handoff'],check=True)
        subprocess.run(['build/test-usb-handoff'],check=True,timeout=5)

    def test_return_only(self):
        subprocess.run(['clang','-O2','-Wall','-Werror','-Isrc/xnu/pexpert','-fshort-wchar',
                        'tests/staging.c','-o','build/mock-stage'],check=True)
        subprocess.run(['build/mock-stage'],check=True,timeout=5)

    def test_loader(self):
        subprocess.run(['python3','tools/staging.py'],check=True)
        data=Path('build/staging/STAGE.EFI').read_bytes()
        self.assertEqual(app.digest(data),app.STAGING)
        check=Path('build/mapping-test/CHECK.EFI').read_bytes()
        self.assertEqual(app.digest(check),app.MAPPING)
        pci=Path('build/pci-test/PCI.EFI').read_bytes()
        self.assertEqual(app.digest(pci),app.PCI)
        self.assertIn('PCI snapshot'.encode('utf-16le'),pci)
        self.assertIn('stack identity mapped'.encode('utf-16le'),check)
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
                mounted=root
                with patch.object(app,'MAP_SOURCE',armed.parents[1]/'mapping-test/CHECK.EFI'):
                    app.install_staging(link,root,lambda *args:True,mapping=True)
                    self.assertEqual(app.digest(dest.read_bytes()),app.MAPPING)
                    self.assertIsNone(mounted)
                    mounted=root
                    with patch.object(app,'PCI_SOURCE',armed.parents[1]/'pci-test/PCI.EFI'):
                        app.install_staging(link,root,lambda *args:True,pci=True)
                        self.assertEqual(app.digest(dest.read_bytes()),app.PCI)
                        self.assertIsNone(mounted)
                        mounted=root
                        app.install_staging(link,root,lambda *args:True,mapping=True)
                        self.assertEqual(app.digest(dest.read_bytes()),app.MAPPING)
                        mounted=root
                    app.install_staging(link,root,lambda *args:True)
                    self.assertEqual(app.digest(dest.read_bytes()),app.STAGING)
                app.deploy(root,p/'backup',original,lambda:None)
                self.assertEqual(dest.read_bytes(),original)

    def test_reviewed_blade_staging(self):
        """Match the reviewed photo and receipt to both embedded kernel copies."""
        import json
        photo=Path('private/physical/staging-20261216.jpg')
        backup=Path('private/efi-backups/BLADEEFI-1ggw0_8y')
        receipt=backup/'verified.json'
        if not photo.exists() or not receipt.exists():
            self.skipTest('Private physical staging evidence unavailable')
        self.assertEqual(app.digest(photo.read_bytes()),
                         '1e3add60aedbc64578ccb4af11b1038bad1c4b7e4147fc6794b9170a8c63e5f5')
        record=json.loads(receipt.read_text())
        installed=app.STAGE_SOURCE.read_bytes()
        self.assertEqual((record['sha256'],record['size']),(app.digest(installed),len(installed)))
        self.assertEqual(record['sha256'],'4fbef0472cabcb29729c79631e3bc0e50e5f63f5187b3967fb3ba5f178d737b3')
        self.assertEqual(app.digest((backup/'EFI/BOOT/BOOTX64.EFI').read_bytes()),record['previous'])
        out=Path('build/vstart')
        payload=(out/'payload.bin').read_bytes()
        self.assertEqual(len(payload),24518656)
        self.assertEqual(json.loads((out/'kernel.json').read_text())['layout']['entry'],0x1b6000)
        self.assertEqual(installed.count(payload),1)
        self.assertEqual((out/'ENTRY.EFI').read_bytes().count(payload),1)

    def test_reviewed_blade_mapping(self):
        import json,struct
        photo=Path('private/physical/mapping-20261216.jpg')
        backup=Path('private/efi-backups/BLADEEFI-52shil6q')
        if not photo.exists() or not (backup/'verified.json').exists():
            self.skipTest('Private Blade mapping evidence unavailable')
        self.assertEqual(app.digest(photo.read_bytes()),
                         '9bcbf3405b79a11bb7570eb8d4d15bebcdd47e2bb131f9bb06727e7b4c64d4d9')
        record=json.loads((backup/'verified.json').read_text())
        data=app.MAP_SOURCE.read_bytes()
        self.assertEqual((record['sha256'],record['size']),(app.digest(data),len(data)))
        self.assertEqual(record['sha256'],'5378b55d4d9a03f746cc2e73c2b175f80894da04b5c9c88ba0e1215abde8b7f2')
        self.assertEqual(app.digest((backup/'EFI/BOOT/BOOTX64.EFI').read_bytes()),app.STAGING)
        opt=struct.unpack_from('<I',data,60)[0]+24
        rva=struct.unpack_from('<I',data,opt+16)[0]
        base=struct.unpack_from('<Q',data,opt+24)[0]
        self.assertEqual(base+rva,0x10001000)
        payload=Path('build/vstart/payload.bin').read_bytes()
        self.assertEqual(0x100000+len(payload)+8192,0x1864000)
        self.assertEqual(data.count(payload),1)

    def test_reviewed_blade_pci(self):
        import json
        photo=Path('private/physical/pci-20261217.jpg')
        backup=Path('private/efi-backups/BLADEEFI-ydoa2sr5')
        if not photo.exists() or not (backup/'verified.json').exists():
            self.skipTest('Private Blade PCI evidence unavailable')
        self.assertEqual(app.digest(photo.read_bytes()),
                         'd58dce34f1c688ebc07ab3b93234ca119029bac75b37e874823c3f1c594f2426')
        record=json.loads((backup/'verified.json').read_text())
        data=app.PCI_SOURCE.read_bytes()
        self.assertEqual((record['sha256'],record['size']),(app.digest(data),len(data)))
        self.assertEqual(record['sha256'],app.PCI)
        self.assertEqual(app.digest((backup/'EFI/BOOT/BOOTX64.EFI').read_bytes()),app.MAPPING)
        self.assertIn('No handoff'.encode('utf-16le'),data)
