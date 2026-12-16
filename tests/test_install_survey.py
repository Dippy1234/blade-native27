import json, hashlib
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from install_survey import SOURCE,ESP,deploy,validate

class SurveyInstall(unittest.TestCase):
    def test_identity(self):
        d=dict(name='sdx',type='disk',tran='usb',size=512110190592,model='400_MTFDKBK5',ro=False)
        p=dict(type='part',pkname='sdx',ro=False,size=1073741824,label='BLADEEFI',fstype='vfat',parttype=ESP)
        validate(d,p)
        for change in [dict(tran='nvme'),dict(size=64160400896),dict(ro=True),dict(model='other')]:
            with self.assertRaises(RuntimeError):validate(d|change,p)
        for change in [dict(label='OTHER'),dict(fstype='ext4'),dict(pkname='nvme0n1'),dict(parttype='')]:
            with self.assertRaises(RuntimeError):validate(d,p|change)

    def test_copy(self):
        with TemporaryDirectory() as td:
            root=Path(td)/'mount'
            backup=Path(td)/'backups'
            target=root/'EFI/BOOT/BOOTX64.EFI'
            target.parent.mkdir(parents=True)
            target.write_bytes(b'original')
            sibling=root/'EFI/keep'
            sibling.write_bytes(b'keep')
            blob=SOURCE.read_bytes()
            deploy(root,backup,blob,lambda:None)
            self.assertEqual(target.read_bytes(),blob)
            old,=backup.glob('*/EFI/BOOT/BOOTX64.EFI')
            receipt,=backup.glob('*/verified.json')
            record=json.loads(receipt.read_text())
            self.assertEqual(record['sha256'],hashlib.sha256(blob).hexdigest())
            self.assertEqual(record['previous'],hashlib.sha256(b'original').hexdigest())
            self.assertEqual(old.read_bytes(),b'original')
            self.assertEqual(sibling.read_bytes(),b'keep')
            self.assertIn('already',deploy(root,backup,blob,lambda:None))
            with self.assertRaises(RuntimeError):deploy(root,backup,b'wrong',lambda:None)

    def test_changed_mount(self):
        with TemporaryDirectory() as td:
            root=Path(td)/'mount'
            old=root/'EFI/BOOT/BOOTX64.EFI'
            old.parent.mkdir(parents=True)
            old.write_bytes(b'old')
            calls=iter([True,False])
            def check():
                if not next(calls):raise RuntimeError('changed')
            with self.assertRaises(RuntimeError):deploy(root,Path(td)/'backups',SOURCE.read_bytes(),check)
            self.assertEqual(old.read_bytes(),b'old')
            self.assertEqual(list(old.parent.iterdir()),[old])
