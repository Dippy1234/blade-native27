import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch
import install_survey as app
import reserve_test


class Reserve(unittest.TestCase):
    def test_build(self):
        end,efi=reserve_test.build()
        self.assertEqual(end,0x4756000)
        data=efi.read_bytes()
        self.assertEqual(app.digest(data),app.RESERVE)
        self.assertEqual(app.RESERVE_SOURCE.read_bytes() if app.RESERVE_SOURCE.exists() else data,data)
        self.assertIn('Collection memory test'.encode('utf-16le'),data)
        self.assertIn('no kernel execution'.encode('utf-16le'),data)

    def test_chain(self):
        built=app.PROJECT/'build'
        with TemporaryDirectory() as folder:
            p=Path(folder)
            root=p/'mount'
            dest=root/'EFI/BOOT/BOOTX64.EFI'
            dest.parent.mkdir(parents=True)
            pci=(built/'pci-test/PCI.EFI').read_bytes()
            dest.write_bytes(pci)
            link=p/'micron'
            mounted=root
            def command(*args):
                nonlocal mounted
                self.assertEqual(args,('/usr/bin/udisksctl','unmount','-b',str(link)))
                mounted=None
            with patch.multiple(app,PROJECT=p,RESERVE_SOURCE=built/'reserve-test/RESERVE.EFI',
                                PCI_SOURCE=built/'pci-test/PCI.EFI',
                                MAP_SOURCE=built/'mapping-test/CHECK.EFI',
                                identify=lambda:(link,mounted),fingerprint=lambda x:(link,1,'2'),
                                command=command):
                decisions=iter([True,False])
                app.install_staging(link,root,lambda *a:next(decisions),reserve=True)
                self.assertEqual(dest.read_bytes(),pci)
                app.install_staging(link,root,lambda *a:True,reserve=True)
                self.assertIsNone(mounted)
                self.assertEqual(app.digest(dest.read_bytes()),app.RESERVE)
                mounted=root
                app.install_staging(link,root,lambda *a:True,pci=True)
                self.assertEqual(dest.read_bytes(),pci)
                mounted=root
                app.install_staging(link,root,lambda *a:True,mapping=True)
                self.assertEqual(app.digest(dest.read_bytes()),app.MAPPING)
                mounted=root
                with self.assertRaises(RuntimeError):
                    app.install_staging(link,root,lambda *a:True,reserve=True)
                self.assertEqual(app.digest(dest.read_bytes()),app.MAPPING)


if __name__=='__main__':
    unittest.main()
