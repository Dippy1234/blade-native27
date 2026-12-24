import hashlib,plistlib,re,struct,subprocess,tempfile,unittest,zlib
from pathlib import Path
import set_account as account
import micron_install as micron
import micron_stage as stage
import read_log as log

class Account(unittest.TestCase):
    """Made-up names and passwords only."""
    def test_file(self):
        blob=account.build('Test Person','tester','Example123')
        self.assertEqual(len(blob),account.BYTES)
        self.assertNotIn(b'Example123',blob)
        with tempfile.TemporaryDirectory() as folder:
            program,path=Path(folder)/'check',Path(folder)/'file'
            subprocess.run(['clang','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-o',program,
                            'tests/account_check.c'],check=True)
            def read(data):
                path.write_bytes(data)
                return subprocess.run([program,path],capture_output=True,text=True)
            rows=[l.split() for l in read(blob).stdout.splitlines()]
            self.assertEqual([tuple(r) for r in rows],[(p,str(u),str(g),f'{m:o}',str(len(d or b'')),str(int(d is None)))
                             for p,d,u,g,m in account.items('Test Person','tester','Example123')])
            self.assertEqual(rows[-1][0],account.RECORDS+'/users/tester.plist')
            for old,new in ((b'/System/Volumes/Data/Users/tester\0',b'/System/Volumes/Date/Users/tester\0'),
                            (b'Data/Users/tester/Desktop\0',b'Data/Users/../ter/Desktop\0')):
                self.assertIn(old,blob)
                self.assertEqual(read(blob.replace(old,new)).returncode,1)
            self.assertEqual(read(blob[:20]+struct.pack('<H',5000)+blob[22:]).returncode,1)

    def test_password(self):
        record=plistlib.loads(list(account.items('Test Person','tester','Example123'))[-1][1])
        shadow=plistlib.loads(record['ShadowHashData'][0])['SALTED-SHA512-PBKDF2']
        self.assertEqual(shadow['entropy'],hashlib.pbkdf2_hmac('sha512',b'Example123',shadow['salt'],shadow['iterations'],128))
        other=plistlib.loads(list(account.items('Test Person','tester','Example123'))[-1][1])
        self.assertNotEqual(record['ShadowHashData'],other['ShadowHashData'])

    def test_refused(self):
        for values in (('','tester','Example123','Example123'),('T','Tester','Example123','Example123'),
                       ('T','root','Example123','Example123'),('T','tester','abc','abc'),('T','tester','with space','with space'),
                       ('T','tester','Example123','Example124'),('T','a/../b','Example123','Example123')):
            self.assertTrue(account.problem(*values),values)
        self.assertIsNone(account.problem('T','tester','Example123','Example123'))

    def test_save(self):
        with tempfile.TemporaryDirectory() as folder:
            root=Path(folder);blob=account.build('Test Person','tester','Example123')
            account.save(root,blob,lambda:None)
            self.assertEqual([p.name for p in root.iterdir()],[account.NAME])

    def test_same_place_in_loader_and_kernel(self):
        kernel=(stage.PAIRED/'collection/zero-slide.bin').read_bytes()
        self.assertIn(b'BLADEAC1',kernel)
        self.assertIn(b'sqlindex-wal',kernel)
        self.assertIn(('\\'+account.NAME).encode('utf-16le'),(stage.OUT/'APFS-ENTRY.EFI').read_bytes())
        loader=Path('efi/collection_entry.h').read_text()
        # args 4 KiB, tree 4 KiB, both behind 8 KiB of scratch; then the map's buffer
        self.assertEqual(loader.count('BLADE_SIZE+16384+BLADE_MAP_CAP-BLADE_ACCOUNT_BYTES'),2)
        self.assertIn('*map=tree+4096',Path('efi/rehearsal.h').read_text())
        self.assertIn('args->MemoryMap + 256 * 1024 - sizeof(file)',Path('rootprobe/darwin27/account.inc').read_text())

class BootLog(unittest.TestCase):
    def test_names_are_hidden(self):
        self.assertEqual(log.hide('/Users/tester Test PERSON contester tester.',['tester','Test Person']),
                         '/Users/OWNER OWNER contester OWNER.')

    def test_reader_on_the_source_image(self):
        image=next(Path('build').glob('system-26B131-group-*/disk.img'),None)
        if image is None:self.skipTest('no system image')
        with image.open('rb') as f:
            self.assertEqual(log.extract(f,micron.IMAGE_ROOT_START*512,micron.ROOT_BYTES),(0,None))

    def test_reader_never_opens_for_writing(self):
        text=Path('tools/read_log.py').read_text()
        self.assertEqual(text.count('open_partition('),1)
        self.assertIn("Path('/dev',part['name']),'r',",text)

    def test_kernel_has_the_volume_group(self):
        kernel=(stage.PAIRED/'collection/zero-slide.bin').read_bytes()
        self.assertIn(b'AF7BBCF8-2C39-4146-8929-F638B3A4D9A5\0',kernel)
        self.assertIn(('/System/Volumes/Data/'+log.LOG).encode()+b'\0',kernel)

class PowerOff(unittest.TestCase):
    def test_log_closes_before_the_data_volume(self):
        build=re.search(r"^PAIRED=Path\('([^']+)'\)",Path('tools/micron_stage.py').read_text(),re.M)[1]
        source=Path(build,'kern_shutdown.c').read_text()
        order=[source.index(x) for x in ('blade_down_begin(howto);','proc_shutdown(TRUE);','proc_shutdown(FALSE);','blade_down_unmount();',
                                         'vfs_unmountall(FALSE);','blade_down_off();\n','host_reboot(host_priv_self(), hostboot_option);')]
        self.assertEqual(order,sorted(order))
        dsdt=Path('private/acpi/DSDT').read_bytes();at=dsdt.index(b'_S5_')
        self.assertEqual(dsdt[at+4:at+9],bytes((0x12,7,4,0x0a,7)))   # the 7 in power_off.inc

class Graphics(unittest.TestCase):
    def test_context_image_and_ring(self):
        with tempfile.TemporaryDirectory() as folder:
            program=Path(folder)/'check'
            subprocess.run(['clang','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-o',program,
                            'tests/gpu_context_check.c'],check=True)
            subprocess.run([program],check=True)

    def test_no_display_register_is_written(self):
        source=Path('rootprobe/gpu_test.inc').read_text()
        written=set(re.findall(r'gpu\.write\((0x[0-9a-f]+|base \+ 0x[0-9a-f]+)',source))|set(re.findall(r'blade_gpu_wake\(gpu, (0x[0-9a-f]+)',source))
        self.assertEqual(written,{'0x101008','0xcec4','0xa008','0xa278','0xa188',*('base + '+x for x in ('0x98','0x29c','0x9c','0x80','0x510','0x514','0x518','0x51c','0x550'))})

    def test_driver_core_under_real_mesa(self):
        with tempfile.TemporaryDirectory(dir='build') as folder:
            done=subprocess.run(['tests/gpu/run.sh',folder],capture_output=True,text=True)
            self.assertEqual(done.returncode,0,done.stdout+done.stderr)

    def test_service_writes_no_display_register(self):
        source=Path('rootprobe/blade_gpu.inc').read_text()+Path('rootprobe/gpu/engine.h').read_text()
        written=re.findall(r'(?:g|blade_gpu_chip)\.write\(([^,]+),',source)
        self.assertGreater(len(written),15)
        table=source[source.index('gpu_settings[] = {'):source.index('// Cache settings by number')]
        fixed=[int(x,16) for x in re.findall(r'\{(0x[0-9a-f]+), ',table)]+[int(x,16) for x in written if re.fullmatch('0x[0-9a-f]+',x)]
        self.assertGreater(len(fixed),30)
        for at in fixed:self.assertTrue(at<0x40000 or at in (0x101008,),hex(at))
        for at in written:
            self.assertTrue(re.fullmatch(r'0x[0-9a-f]+|(GPU_BASE|base) \+ 0x[0-9a-f]{2,3}|s\.at|0x4000 \+ i \* 4|0xb020 \+ i \* 4|at|GPU_VIDEO_BASE \+ 0x80|GPU_VIDEO_BASE \+ 0x4d0 \+ i \* 4',at),at)
        # The video engine has its own block, 0x1c0000 to 0x1c3fff: `base` and `at` can be nothing else than that or the render engine.
        number=lambda n:int(re.search(n+r' = (0x[0-9a-f]+)',source)[1],16)
        self.assertEqual((number('GPU_BASE'),number('GPU_VIDEO_BASE'),number('GPU_VIDEO_WAKE')),(0x2000,0x1c0000,0xa540))
        bases=re.findall(r'uint32_t base = ([^;]+);',source);self.assertEqual(set(bases),{'video ? GPU_VIDEO_BASE : GPU_BASE'});self.assertEqual(len(bases),2)
        self.assertEqual(written.count('at'),1);self.assertIn('const uint32_t at = GPU_VIDEO_BASE + s.at;\n\t\tg.write(at, ',source)
        table=source[source.index('gpu_video_settings[] = {'):source.index('// One list on the video engine')]
        video=[int(x,16) for x in re.findall(r'\{(0x[0-9a-f]+), ',table)];self.assertEqual(len(video),5);self.assertTrue(all(x<0x4000 for x in video))

    def test_flip_writes_only_the_picture_address(self):
        source=Path('rootprobe/flip.inc').read_text()
        self.assertEqual(set(re.findall(r'\.write\(([^,]+),',source)),{'0x7019c','0x70188','0x70080','0x70084','0x101008','0x70180'})
        self.assertEqual(set(re.findall(r'write\(0x7008[04], (\w+)\)',source)),{'0'})
        # the picture itself: only back to what it was, and only when screen rest had put it out (the text of a crash)
        self.assertEqual(re.findall(r'if \((\w+)\) \{[^\n]*\n\s*blade_gpu_chip\.write\(0x70180, (\w+)\);',source),[('blade_planes_off','blade_planes_control')])
        self.assertEqual(source.count('.write(0x70180'),1)

    def test_pointer_writes_only_its_own_registers(self):
        source=Path('rootprobe/pointer.inc').read_text()
        self.assertEqual(set(re.findall(r'\.write\(([^,]+),',source)),{'0x70080','0x70084','0x70088','0x7017c','0x70140'})
        with tempfile.TemporaryDirectory(dir='build') as folder:
            check=Path(folder)/'pointer-check'
            subprocess.run(['clang++','-std=c++20','-Wall','-Wextra','-fsanitize=address,undefined','-fno-sanitize-recover=undefined','-o',check,'tests/gpu/pointer_check.cpp'],check=True)
            subprocess.run([check.resolve()],check=True,capture_output=True)

    def test_carried_files(self):
        import gpu_payload,zlib
        built=micron_stage_paired()
        header=(built/'gpu_payload.h').read_text()
        rows=re.findall(r'\{"(/System/Volumes/Data/Library/[^"]+)", blade_gpu_file(\d), (\d+), (\d+), 0o?(\d+)\}',header)
        self.assertEqual(len(rows),8)
        kernel=(built/'collection/zero-slide.bin').read_bytes()
        for path,i,packed,size,mode in rows:
            data=(built/f'gpu{i}.z').read_bytes()
            self.assertEqual((len(data),len(zlib.decompress(data))),(int(packed),int(size)))
            self.assertIn(data,kernel)
            self.assertIn(mode,('755','644'))
        folders=set(re.findall(r'^\t"(/System/Volumes/Data/Library/[^"]+)",$',header,re.M))
        for path,*_ in rows:
            self.assertIn(str(Path(path).parent),folders)
            self.assertNotIn('XnuCpuMetal.bundle',path)     # the installed bundle stays as it is

    def test_metal_service_is_in_the_collection(self):
        built=micron_stage_paired()
        kernel=(built/'collection/zero-slide.bin').read_bytes()
        self.assertIn(b'local.blade.BladeMetal',kernel)
        source=Path('rootprobe/blade_gpu.inc').read_text()
        kext=(built/'BladeMetal.source/BladeMetal.cpp').read_text()
        panel=(built/'BladeMetal.source/BladePanel.cpp').read_text()
        about=Path('metal/kext/Info.plist').read_text()
        shim=Path('mesa/blade/bladedrm.c').read_text()
        screen=Path('rootprobe/display.inc').read_text()
        self.assertIn('setName("blade-metal")',source)
        for name in ('blade-metal','blade-panel'):self.assertIn(f'<key>IONameMatch</key><string>{name}</string>',about)
        self.assertIn('metal ? "blade-panel" : "blade-display"',screen)
        self.assertIn('class AGXDeviceUserClient : public IOUserClient',source)
        self.assertIn('"IOUserClientClass", "AGXDeviceUserClient"',kext)
        self.assertIn('0x584e4452u',kext)
        for text in (source,shim):self.assertIn('0x584e4452',text)
        # The screen is the graphics chip's memory: nothing behind it may be mapped, and no cached mapping made.
        self.assertIn('const IOByteCount totalBytes = fbBytes;',kext)
        self.assertNotIn('kIOMapCopybackInnerCache);',kext)
        self.assertNotIn('kFbdb',kext)
        self.assertNotIn('hdr->magic',kext)
        for text in (kext,panel):
            self.assertNotIn('XnuCpuMetalAccelerator',text)
            self.assertNotRegex(text,r'extern "C" long xnulinux_chan')

    def test_metal_falls_back_to_software(self):
        mark=Path('rootprobe/darwin27/metal_try.inc').read_text()
        boot=Path('rootprobe/darwin27/boot_log.inc').read_text()
        down=Path('rootprobe/darwin27/power_off.inc').read_text()
        self.assertIn('blade_screen_publish(blade_gpu_publish(blade_metal_may()));',boot)
        self.assertIn('blade_metal_trying = !failed && !error;',mark)
        self.assertLess(down.index('blade_metal_good();'),down.index('blade_say("blade-shutdown begins'))

def micron_stage_paired():
    import micron_stage
    return micron_stage.PAIRED

if __name__=='__main__':unittest.main()
