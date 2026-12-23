import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch
import install_survey as app
import isolate_test


class Isolate(unittest.TestCase):
    def test_build(self):
        efi=isolate_test.build()
        data=efi.read_bytes()
        self.assertEqual(app.digest(data),app.ISOLATE)
        self.assertIn('Isolation rehearsal'.encode('utf-16le'),data)
        self.assertIn('Arch NVMe 2:0.0'.encode('utf-16le'),data)

    def test_policy(self):
        isolate_test.policy()

    def test_nvidia(self):
        """The Surface's list, with the NVIDIA chip on, off and stubborn."""
        import subprocess
        with TemporaryDirectory() as folder:
            here=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'      # on the laptop the plain clang has no headers
            subprocess.run([here if here.exists() else 'clang','-O2','-DBLADE_SURFACE','-Wall','-Wextra','-Werror','-Wno-unused-function','-fshort-wchar','tests/isolate_nvidia.c','-o',folder+'/a'],check=True)
            self.assertEqual(subprocess.run([folder+'/a'],capture_output=True,text=True,timeout=5).stdout,'right\n')

    def test_entry(self):
        data=isolate_test.build_entry().read_bytes()
        self.assertIn('The Arch NVMe will be detached first.'.encode('utf-16le'),data)

    def test_ovmf(self):
        folder,summary,report=isolate_test.ovmf()
        self.assertEqual(summary['result'],'PASS - isolation applied, verified and fully restored')
        self.assertTrue(summary['nvme_untouched'])
        self.assertIn('NVMe firmware driver detached',report)
        self.assertIn('NVMe driver back',report)
        self.assertIn('command registers changed 0',report)

    def test_chain(self):
        built=app.PROJECT/'build'
        with TemporaryDirectory() as folder:
            p=Path(folder)
            root=p/'mount'
            dest=root/'EFI/BOOT/BOOTX64.EFI'
            dest.parent.mkdir(parents=True)
            reserve=(built/'reserve-test/RESERVE.EFI').read_bytes()
            dest.write_bytes(reserve)
            link=p/'micron'
            mounted=root
            def command(*args):
                nonlocal mounted
                self.assertEqual(args,('/usr/bin/udisksctl','unmount','-b',str(link)))
                mounted=None
            with patch.multiple(app,PROJECT=p,ISOLATE_SOURCE=built/'isolate-test/ISOLATE.EFI',
                                RESERVE_SOURCE=built/'reserve-test/RESERVE.EFI',
                                PCI_SOURCE=built/'pci-test/PCI.EFI',
                                identify=lambda:(link,mounted),fingerprint=lambda x:(link,1,'2'),
                                command=command):
                app.install_staging(link,root,lambda *a:True,isolate=True)
                self.assertIsNone(mounted)
                self.assertEqual(app.digest(dest.read_bytes()),app.ISOLATE)
                mounted=root
                app.install_staging(link,root,lambda *a:True,reserve=True)
                self.assertEqual(dest.read_bytes(),reserve)
                mounted=root
                app.install_staging(link,root,lambda *a:True,pci=True)
                self.assertEqual(app.digest(dest.read_bytes()),app.PCI)
                mounted=root
                with self.assertRaises(RuntimeError):
                    app.install_staging(link,root,lambda *a:True,isolate=True)
                self.assertEqual(app.digest(dest.read_bytes()),app.PCI)


if __name__=='__main__':
    unittest.main()
