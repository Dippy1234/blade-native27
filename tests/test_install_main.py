"""tools/install_main.sh on pretend partitions: installs, undoes, refuses a bad stick before writing, and restores after a failed copy."""
import hashlib,json,os,subprocess,tempfile,unittest
from pathlib import Path
class InstallMain(unittest.TestCase):
    def setUp(self):
        self.t=tempfile.TemporaryDirectory();self.addCleanup(self.t.cleanup);t=self.d=Path(self.t.name)
        new=t/'build/trial-26C91';menu=t/'build/usb-menu';self.main=t/'main/EFI/BLADE27';self.stick=t/'stick/EFI/BLADE27'
        for p in (new,menu,self.main,self.stick,t/'main/EFI/BOOT',t/'stick/EFI/BOOT'):p.mkdir(parents=True)
        sha=lambda b:hashlib.sha256(b).hexdigest()
        (new/'MAC.EFI').write_bytes(b'new loader');(new/'FLAT.BIN').write_bytes(b'new kernel'*999)
        (new/'trial.json').write_text(json.dumps(dict(efi=sha(b'new loader'),flat=sha(b'new kernel'*999))))
        rows=''
        for f in ('BOOTX64.EFI','MAC.EFI','FLAT.BIN','MODEL.EFI','TEST.BIN'):
            (self.stick.parent/'BOOT'/f if f=='BOOTX64.EFI' else self.stick/f).write_bytes(f.encode());rows+=f'{sha(f.encode())}  {f}\n'
        (menu/'SUMS').write_text(rows);(self.main/'MAC.EFI').write_bytes(b'old loader');(self.main/'FLAT.BIN').write_bytes(b'old kernel');(self.main.parent/'BOOT/BOOTX64.EFI').write_bytes(b'picker')
    def run_it(self,*a,**e):
        r=subprocess.run(['bash','tools/install_main.sh',*a],env={**os.environ,'BLADE_TEST':str(self.d),'BLADE_TEST_MARK':'kernel',**e},capture_output=True,text=True);return r.returncode,r.stdout+r.stderr
    def files(self):return (self.main/'MAC.EFI').read_bytes(),(self.main/'FLAT.BIN').read_bytes(),(self.main.parent/'BOOT/BOOTX64.EFI').read_bytes()
    OLD=(b'old loader',b'old kernel',b'picker');NEW=(b'new loader',b'new kernel'*999,b'picker')
    def test_install_again_undo(self):
        for _ in range(2):code,out=self.run_it();self.assertEqual(code,0,out);self.assertEqual(self.files(),self.NEW)
        self.assertEqual(len(list((self.d/'build').glob('main-backup-*'))),1)
        code,out=self.run_it('--undo');self.assertEqual(code,0,out);self.assertEqual(self.files(),self.OLD)
    def test_the_preparing_job_is_renewed(self):
        self.assertEqual(self.run_it()[0],0);j=self.d/'translate_ahead.sh';self.assertFalse(j.exists())     # not installed: stays away
        j.write_text('old');code,out=self.run_it();self.assertEqual(code,0,out);self.assertEqual(j.read_text(),Path('tools/translate_ahead.sh').read_text());self.assertTrue(os.access(j,os.X_OK))
    def test_programs_prepared_ahead(self):                     # whole sets with a right name only; one that is there stays
        s=self.d/'build/ready-set';good,half,odd='aot.'+'a1'*8,'aot.'+'b2'*8,'aot.x'
        for n in (good,half,odd):(s/n).mkdir(parents=True);(s/n/'1.aot').write_text('code')
        for n in (good,odd):(s/n/'.whole').touch()
        code,out=self.run_it();self.assertEqual(code,0,out);h=self.d/'hao';self.assertFalse(h.exists())
        h.mkdir();code,out=self.run_it();self.assertEqual(code,0,out);self.assertIn('prepared ahead',out);self.assertEqual(os.listdir(h),[good]);self.assertEqual((h/good/'1.aot').read_text(),'code')
        (h/good/'1.aot').write_text('kept');self.assertNotIn('prepared ahead',self.run_it()[1]);self.assertEqual((h/good/'1.aot').read_text(),'kept')
    def test_the_arch_command(self):                           # put in place, renewed, never over somebody else's
        b=self.d/'build/new-arch';b.write_bytes(b'one blade-arch');f=self.d/'local/bin/arch';self.assertEqual(self.run_it()[0],0);self.assertFalse(f.exists())
        (self.d/'local').mkdir();self.run_it();self.assertEqual(f.read_bytes(),b'one blade-arch');self.assertEqual(f.stat().st_mode&0o777,0o755)
        b.write_bytes(b'two blade-arch');self.run_it();self.assertEqual(f.read_bytes(),b'two blade-arch')
        f.write_bytes(b'another');self.assertEqual(self.run_it()[0],0);self.assertEqual(f.read_bytes(),b'another')
    def test_the_dotnet_part_comes_along(self):
        n=self.d/'build/dotnet';n.mkdir();(n/'crossgen2').write_text('x');(n/'crossgen2').chmod(0o755);d=self.d/'dotnet'
        self.assertEqual(self.run_it()[0],0);self.assertFalse(d.exists())                                      # without the job: stays away
        (self.d/'translate_ahead.sh').write_text('old')
        for want in 'x','newer':(n/'crossgen2').write_text(want);code,out=self.run_it();self.assertEqual(code,0,out);self.assertEqual((d/'crossgen2').read_text(),want);self.assertTrue(os.access(d/'crossgen2',os.X_OK))
    def test_bad_stick(self):
        (self.stick/'TEST.BIN').write_bytes(b'x');code,out=self.run_it();self.assertNotEqual(code,0);self.assertIn('TEST.BIN on the stick',out);self.assertEqual(self.files(),self.OLD)
    def test_bad_new_file(self):
        (self.d/'build/trial-26C91/FLAT.BIN').write_bytes(b'x');self.assertNotEqual(self.run_it()[0],0);self.assertEqual(self.files(),self.OLD)
    def test_failed_copy(self):
        code,out=self.run_it(BLADE_TEST_FAIL='1');self.assertNotEqual(code,0);self.assertIn('old kernel is back',out);self.assertEqual(self.files(),self.OLD)
    def test_undo_takes_the_newest_that_fits(self):              # 2026-12-22: the highest name was 27.2.1's, after that system was deleted
        for name,flat,when in (('main-backup-20261222-183103',b'removed system',100),('main-backup-20261222-113810',b'kernel A',200),('main-backup-20261222-114905',b'kernel B',300),('main-backup-20261222-110000',b'removed too',400)):
            b=self.d/'build'/name;b.mkdir();(b/'MAC.EFI').write_bytes(b'm');(b/'FLAT.BIN').write_bytes(flat);(b/'COMPLETE').write_bytes(b'')
            (b/'SUMS').write_text(''.join(f'{hashlib.sha256(x).hexdigest()}  {n}\n' for n,x in (('MAC.EFI',b'm'),('FLAT.BIN',flat))));os.utime(b/'COMPLETE',(when,when))
        code,out=self.run_it('--undo');self.assertEqual(code,0,out);self.assertEqual(self.files()[1],b'kernel B')
    def test_a_kernel_that_crashes_is_not_kept(self):           # 2026-12-22: --undo would have brought the crash back
        import hashlib,json
        bad=self.d/'build/faulty/x';bad.mkdir(parents=True)
        (bad/'trial.json').write_text(json.dumps({'flat':hashlib.sha256((self.main/'FLAT.BIN').read_bytes()).hexdigest()}))
        code=self.run_it()
        self.assertEqual(code[0],0,code);self.assertEqual(list((self.d/'build').glob('main-backup-*')),[])
        self.assertNotEqual(self.files()[:2],self.OLD[:2])
    def test_no_backup(self):self.assertNotEqual(self.run_it('--undo')[0],0);self.assertEqual(self.files(),self.OLD)
    def test_power_cut_between_the_files(self):                 # 2026-12-23, found by the audit: neither install nor --undo accepted a missing file
        for gone in (('MAC.EFI',),('MAC.EFI','FLAT.BIN')):
            self.assertEqual(self.run_it()[0],0)
            for f in gone:(self.main/f).unlink()
            code,out=self.run_it('--undo');self.assertEqual(code,0,out);self.assertEqual(self.files(),self.OLD)
            for f in gone:(self.main/f).unlink()
            code,out=self.run_it();self.assertEqual(code,0,out);self.assertEqual(self.files(),self.NEW)
            self.run_it('--undo')
    def test_undo_without_the_new_kernels_files(self):          # a failed build may have left none
        import shutil
        self.assertEqual(self.run_it()[0],0);shutil.rmtree(self.d/'build/trial-26C91')
        code,out=self.run_it('--undo');self.assertEqual(code,0,out);self.assertEqual(self.files(),self.OLD)
        self.assertNotEqual(self.run_it()[0],0);self.assertEqual(self.files(),self.OLD)
    def test_menu_too(self):                                    # 2026-12-23: a kernel can bring its own start-up menu
        j=self.d/'build/trial-26C91/trial.json';d=json.loads(j.read_text());d['menu']=hashlib.sha256(b'new menu').hexdigest();j.write_text(json.dumps(d))
        self.assertNotEqual(self.run_it()[0],0);self.assertEqual(self.files(),self.OLD)                                    # named, but not there
        (j.parent/'BOOTX64.EFI').write_bytes(b'new menu')
        for _ in range(2):code,out=self.run_it();self.assertEqual(code,0,out);self.assertEqual(self.files(),(*self.NEW[:2],b'new menu'))
        self.assertEqual([x.name for x in (self.main.parent/'BOOT').iterdir()],['BOOTX64.EFI'])
        code,out=self.run_it('--undo');self.assertEqual(code,0,out);self.assertEqual(self.files(),self.OLD)
    def test_checksums_file(self):                              # 2026-12-23: the library cache's checksums go on Preboot with the kernel
        j=self.d/'build/trial-26C91/trial.json';d=json.loads(j.read_text());d['cs4k']=hashlib.sha256(b'sums').hexdigest();j.write_text(json.dumps(d))
        self.assertNotEqual(self.run_it()[0],0);self.assertEqual(self.files(),self.OLD)                                    # named, but not there
        (j.parent/'blade-cs4k').write_bytes(b'sums');code,out=self.run_it();self.assertEqual(code,0,out);self.assertIn('NOTE',out);self.assertEqual(self.files(),self.NEW)    # no such volume: the kernel still goes on
        (self.d/'preboot').mkdir();code,out=self.run_it();self.assertEqual(code,0,out)                                     # the kernel is there already, the file is not
        self.assertEqual([x.name for x in (self.d/'preboot').iterdir()],['blade-cs4k']);self.assertEqual((self.d/'preboot/blade-cs4k').read_bytes(),b'sums')
class DisplayFirmware(unittest.TestCase):
    setUp=InstallMain.setUp;run_it=InstallMain.run_it
    def test_firmware_for_the_dark_screen(self):
        real=Path(__file__).resolve().parent.parent/'build/display-firmware/tgl_dmc_ver2_12.bin'
        if not real.exists():self.skipTest('no firmware file')
        d=self.d/'build/display-firmware';d.mkdir();(self.d/'preboot').mkdir(exist_ok=True);(d/real.name).write_bytes(b'damaged')
        code,out=self.run_it();self.assertEqual(code,0,out);self.assertIn('NOTE: the display firmware',out);self.assertFalse((self.d/'preboot/blade-display-firmware').exists())
if __name__=='__main__':unittest.main()
