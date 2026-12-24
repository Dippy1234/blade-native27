"""tools/backup_efi.sh on pretend partitions, and tools/install_main.sh after it."""
import hashlib,json,os,subprocess,tempfile,unittest
from pathlib import Path
UUID='00112233-4455-6677-8899-AABBCCDDEEFF';KERNEL=b'kernel '+bytes.fromhex(UUID.replace('-',''))
sha=lambda b:hashlib.sha256(b).hexdigest()
class Backup(unittest.TestCase):
    def setUp(self):
        t=tempfile.TemporaryDirectory();self.addCleanup(t.cleanup);d=self.d=Path(t.name)
        def w(p,b):(d/p).parent.mkdir(parents=True,exist_ok=True);(d/p).write_bytes(b)
        w('main/EFI/BLADE27/MAC.EFI',b'loader');w('main/EFI/BLADE27/FLAT.BIN',KERNEL);w('build/stick-safe/BOOTX64.EFI',b'menu')
        for n in ('MAC.EFI','FLAT.BIN','TEST.EFI','TEST.BIN','MODEL.EFI','NEW.EFI','NEW.BIN','RECOVERY.EFI','RECOVERY.BIN'):w('stick/EFI/BLADE27/'+n,b'old '+n.encode())
        w('stick/EFI/BOOT/BOOTX64.EFI',b'old menu');w('main/EFI/BOOT/BOOTX64.EFI',b'p')
        w('build/trial-26C91-x/trial.json',json.dumps(dict(kernel='k1',efi=sha(b'loader'),flat=sha(KERNEL))).encode())
        w('build/trial-26C91/MAC.EFI',b'l2');w('build/trial-26C91/FLAT.BIN',b'k2')
        w('build/trial-26C91/trial.json',json.dumps(dict(kernel='k2',efi=sha(b'l2'),flat=sha(b'k2'))).encode())
    def go(self,tool='backup_efi',uuid=UUID):
        r=subprocess.run(['bash',f'tools/{tool}.sh'],env={**os.environ,'BLADE_TEST':str(self.d),'BLADE_TEST_UUID':uuid},capture_output=True,text=True);return r.returncode,r.stdout+r.stderr
    def stick(self):return {p.name:p.read_bytes() for p in (self.d/'stick/EFI').rglob('*') if p.is_file()}
    def test_backup_then_install(self):
        for _ in range(2):code,out=self.go();self.assertEqual(code,0,out)
        s=self.stick();self.assertEqual(sorted(s),['BOOTX64.EFI','FLAT.BIN','MAC.EFI','NEW.BIN','NEW.EFI','RECOVERY.BIN','RECOVERY.EFI'])
        self.assertEqual((s['MAC.EFI'],s['FLAT.BIN'],s['BOOTX64.EFI'],s['NEW.BIN']),(b'loader',KERNEL,b'menu',b'old NEW.BIN'))
        self.assertTrue(list((self.d/'build').glob('stick-backup-*/EFI/BLADE27/TEST.BIN')))
        (self.d/'stick/EFI/BLADE27/FLAT.BIN').write_bytes(b'bad');self.assertNotEqual(self.go('install_main')[0],0)
        (self.d/'stick/EFI/BLADE27/FLAT.BIN').write_bytes(KERNEL)
        code,out=self.go('install_main');self.assertEqual(code,0,out);self.assertEqual((self.d/'main/EFI/BLADE27/FLAT.BIN').read_bytes(),b'k2')
        self.assertEqual(self.stick()['FLAT.BIN'],KERNEL)
    def test_unknown_kernel(self):
        (self.d/'main/EFI/BLADE27/FLAT.BIN').write_bytes(b'other');before=self.stick()
        self.assertNotEqual(self.go()[0],0);self.assertEqual(self.stick(),before)
    def test_a_kernel_that_has_not_started_yet(self):           # installed, not restarted: the stick must keep the one that is known to work
        before=self.stick();code,out=self.go(uuid='F'*8+UUID[8:]);self.assertNotEqual(code,0);self.assertIn('not the one running now',out);self.assertEqual(self.stick(),before)
        self.assertNotEqual(self.go(uuid='')[0],0);self.assertEqual(self.stick(),before)
if __name__=='__main__':unittest.main()
