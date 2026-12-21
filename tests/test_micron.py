import hashlib,os,re,struct,subprocess,tempfile,unittest,uuid
from pathlib import Path
from unittest.mock import patch
import install_survey as survey
import micron_stage as stage
import micron_install as install


class Micron(unittest.TestCase):
    def test_binding(self):
        old=(stage.PAIRED/'binding.h').read_text().splitlines()
        new=stage.micron_binding().splitlines()
        changed=[(a,b) for a,b in zip(old,new) if a!=b]
        esp=','.join(map(str,uuid.UUID(stage.ESP_UUID).bytes_le))
        self.assertEqual(len(new),len(old)+1)   # ESP_SECTORS; the two container lines replace volume_id and root_blocks
        self.assertIn('#define BLADE_WRITABLE_ROOT 1',new)
        self.assertIn('#define ROOT_START 2099200ULL',new)
        self.assertIn('#define ESP_SECTORS 2097152ULL',new)
        self.assertIn('static const unsigned char esp_id[]={'+esp+'};',new)
        # Volume, partition and APFS block checks are untouched.
        for key in ('ROOT_VOLUME','ROOT_PARTITION','ROOT_SECTORS','partition_id'):
            self.assertEqual([l for l in old if key in l],[l for l in new if key in l])

    def test_build(self):
        returning,entry,collection,report=stage.build()
        self.assertEqual(report['check_sha256'],survey.KERNEL_CHECK)
        self.assertEqual(report['entry_sha256'],survey.KERNEL_ENTRY)
        self.assertEqual(report['collection_sha256'],survey.KERNEL_COLLECTION)
        staged=Path('private/confirmed-surveys')
        self.assertEqual((staged/survey.KERNEL_ENTRY/'BOOTX64.EFI').read_bytes(),entry.read_bytes())
        self.assertEqual((staged/survey.KERNEL_CHECK/'BOOTX64.EFI').read_bytes(),(stage.OUT/'CHECK.EFI').read_bytes())
        self.assertEqual((staged/survey.KERNEL_COLLECTION/'FLAT.BIN').read_bytes(),collection.read_bytes())
        data=entry.read_bytes()
        self.assertIn(stage.ROOT_UUID.encode(),data)
        pe_offset=struct.unpack_from('<I',data,0x3c)[0]
        self.assertEqual(struct.unpack_from('<Q',data,pe_offset+24+24)[0],0x10000000)
        self.assertIn('Returning in '.encode('utf-16le'),data)
        self.assertNotIn('Returning in '.encode('utf-16le'),returning.read_bytes())

    def test_vm_only_kernel_is_refused(self):
        with tempfile.TemporaryDirectory(dir='build') as folder:
            for name,text in (('vm-only-root-mount-x',''),('root-mount-x','#define BLADE_VM_DISK 1\n')):
                paired=Path(folder)/name
                paired.mkdir()
                (paired/'root_identity.h').write_text(text)
                with self.assertRaises(ValueError):stage.build(paired)

    def test_laptop_kernel_has_no_test_account(self):
        data=(stage.PAIRED/'collection/zero-slide.bin').read_bytes()
        self.assertIn(b'com.apple.driver.usb.IOUSBHostHIDDeviceSafeBoot',data)   # mice
        self.assertIn(' dk=0 ',stage.DESKTOP_ARGS)
        rule=data[data.index(b'<key>BladeMicron_5421_62851</key>'):][:900]   # no UAS for the Micron
        for word in (b'Force BOT Protocol',b'>0xf583<',b'>0x152d<'):self.assertIn(word,rule)
        for word in (b'kcpassword',b'blade-account',b'com.apple.iokit.IONVMeFamily'):self.assertNotIn(word,data)
        self.assertIn(stage.DESKTOP_ARGS.encode(),(stage.OUT/'APFS-ENTRY.EFI').read_bytes())
        self.assertNotIn('blade-account',stage.DESKTOP_ARGS)

    def test_embedded_controller_is_hidden_from_two_drivers_only(self):
        import json
        from collection_probe import NO_EC,hide_ec
        from verify_collection import commands
        data=(stage.PAIRED/'collection/zero-slide.bin').read_bytes()
        header=json.loads((stage.PAIRED/'collection/layout.json').read_text())['header']
        names=[c[32:].rstrip(b'\0').decode() for tag,c in commands(data,header,12) if tag==0x80000035]
        self.assertTrue(set(NO_EC)<=set(names))
        self.assertEqual((data.count(b'\0NO-EC09\0'),data.count(b'\0PNP0C09\0')),(2,1))   # AppleACPIPlatform keeps it
        with self.assertRaises(ValueError):hide_ec(data,header)   # nothing left to rename

    def test_firmware_lists_the_trackpad(self):
        # The kernel's own code, on the Blade's real DSDT: the setting and the checksum change, nothing else, once.
        with tempfile.TemporaryDirectory() as folder:
            program=Path(folder)/'dsdt_check'
            subprocess.run(['clang++','-std=c++17','-Wall','-Wextra','-Werror','-o',program,'tests/dsdt_check.cpp'],check=True)
            lines=subprocess.run([program,'private/acpi/DSDT'],check=True,capture_output=True,text=True).stdout.splitlines()
        self.assertEqual(lines,['ok; writes 2; changed 9:d2>d1 284123:00>01',
                                'no trackpad setting; writes 2; changed 9:d2>d1 284123:00>01','damaged: no DSDT'])
        started=(stage.PAIRED/'IOStartIOKit.cpp').read_text()
        self.assertLess(started.index('\tblade_trackpad();'),started.index('startIOServiceMatching()'))
        self.assertIn('{10, 3}',Path('rootprobe/blade_usb.inc').read_text())    # the socket with the owner's mouse

    def test_trackpad_drivers(self):
        import json,plistlib,struct
        import trackpad_kexts
        from collection_probe import windows_2015,wifi_results,WIFI_OLD,WIFI_NEW
        from verify_collection import commands,segment
        data=(stage.PAIRED/'collection/zero-slide.bin').read_bytes()
        header=json.loads((stage.PAIRED/'collection/layout.json').read_text())['header']
        span={n:(a,b) for tag,c in commands(data,header,12) if tag==25 for n,a,b in [segment(c,len(data))]}
        rows=plistlib.loads(data[slice(*span['__PRELINK_INFO'])].rstrip(b'\0'))['_PrelinkInfoDictionary']
        rows={r['CFBundleIdentifier']:r for r in rows}
        for _,name,_ in trackpad_kexts.bundles():self.assertIn('_PrelinkExecutableLoadAddr',rows[name])
        self.assertIn('0x43e88086',rows['com.alexandred.VoodooI2C']['IOKitPersonalities']['VoodooI2CPCITigerLakeHController']['IOPCIMatch'])
        # VoodooInput poses as Apple's model 641; this is the rule that gives it Apple's trackpad driver
        rule=rows['com.apple.driver.AppleTopCaseDriverV2']['IOKitPersonalities']['Mac SPI MT - TopCase - 641']
        self.assertEqual((rule['ProductIDArray'],rule['CFBundleIdentifier']),([641],'com.apple.driver.AppleTopCaseHIDEventDriver'))
        self.assertIn('_PrelinkExecutableLoadAddr',rows[rule['CFBundleIdentifier']])
        self.assertIn(' -vi2c-force-polling ',stage.DESKTOP_ARGS)
        # 20 December: a rule whose driver is not in the collection kept macOS waiting before the login screen
        for name,row in rows.items():
            for key,rule in row.get('IOKitPersonalities',{}).items():
                for field in ('CFBundleIdentifier','CFBundleIdentifierKernel'):
                    if field in rule:self.assertIn(rule[field],rows,(name,key))
        self.assertIn('_PrelinkExecutableLoadAddr',rows['com.apple.driver.AppleActuatorDriver'])
        # _OSI("Windows 2015") is on, Darwin still is, and there is nothing left to change
        for text in (b'\0Windows 2015\0',b'\0Darwin\0'):
            first=data.index(text) if text[1:2]==b'W' else data.index(text,data.index(b'\0Windows 2015\0')-200)
            sites=[first]
            self.assertEqual(len(sites),1)
            at=data.index(struct.pack('<Q',0xffffff8000100000+sites[0]+1))
            self.assertEqual(data[at+16:at+18],b'\0\x02')
        with self.assertRaises(ValueError):windows_2015(data,header)
        # macOS 27's scan results are 8 bytes longer than the 25G342 Wi-Fi family takes: both checks are changed, once
        self.assertEqual((data.count(WIFI_OLD),data.count(WIFI_NEW)),(0,2))
        with self.assertRaises(ValueError):wifi_results(data,header)
        # the join request goes through our conversion, and only that call was changed
        from collection_probe import JOIN_CALL,symbol
        self.assertEqual((data.count(JOIN_CALL),data.count(JOIN_CALL[:-4])),(0,1))
        at=data.index(JOIN_CALL[:-4])+len(JOIN_CALL);found=[]
        for tag,c in commands(data,header,12):
            if tag==0x80000035 and c[32:].rstrip(b'\0')==b'com.apple.iokit.IO80211Family':
                for t,s in commands(data,struct.unpack_from('<Q',c,16)[0],11):
                    if t==25:
                        va,_,start,size=struct.unpack_from('<4Q',s,24)
                        if start<=at<start+size:found.append(va+at-start+struct.unpack_from('<i',data,at-4)[0])
        self.assertEqual(set(found),{symbol(stage.PAIRED/'kernel.mount-probe','_blade_join_send')})

    def test_written_container_is_still_accepted(self):
        with tempfile.TemporaryDirectory(dir='build') as folder:
            check=Path(folder)/'check'
            subprocess.run(['clang','-Isrc/xnu/pexpert','-include',stage.OUT/'range.h','-include',stage.OUT/'binding.h',
                            '-Wall','-Werror','-fshort-wchar','-O2','tests/writable_probe.c','-o',check],check=True)
            subprocess.run([check.resolve(),stage.SYSTEM,str(stage.IMAGE_ROOT_START)],check=True)

    def test_entry_keeps_panic_on_screen(self):
        for extra in ([],['-DBLADE_STOP_ON_PANIC']):
            with tempfile.TemporaryDirectory(dir='build') as folder:
                check=Path(folder)/'check'
                subprocess.run(['clang','-std=c11','-Wall','-Werror','-Isrc/xnu/pexpert',*extra,
                                'tests/stop_on_panic.c','-o',check],check=True)
                subprocess.run([check.resolve()],check=True)
        self.assertIn("'-DBLADE_STOP_ON_PANIC'",Path('tools/micron_stage.py').read_text())

    def test_copy_readback(self):
        # Same code path as the device copy, on a small synthetic image.
        with tempfile.TemporaryDirectory(dir='build') as folder:
            p=Path(folder)
            image=p/'image.img'
            start,size=16,8<<20
            data=os.urandom(1<<20)+bytes(3<<20)+os.urandom(4<<20)
            with image.open('wb') as f:
                f.truncate(start*512)
                f.seek(start*512);f.write(data)
            target=p/'target.img'
            stale=bytearray(data);stale[(2<<20)+5]^=1;stale[(7<<20)+9]^=1   # two 1 MiB chunks differ
            with target.open('wb') as f:f.write(stale)
            expected=hashlib.sha256(data).hexdigest()
            with patch.multiple(install,SYSTEM=image,IMAGE_ROOT_START=start,ROOT_BYTES=size,CHUNK=1<<20):
                fd=os.open(target,os.O_RDWR)
                try:
                    self.assertEqual(install.update_root(fd,lambda n:None),(expected,2<<20))
                    self.assertEqual(install.update_root(fd,lambda n:None),(expected,0))
                finally:os.close(fd)
                fd=os.open(target,os.O_RDONLY|os.O_DIRECT)
                try:self.assertEqual(install.read_root(fd,lambda n:None),expected)
                finally:os.close(fd)
                with target.open('r+b') as f:f.seek(5<<20);old=f.read(1);f.seek(5<<20);f.write(bytes([old[0]^1]))   # always a change
                fd=os.open(target,os.O_RDONLY|os.O_DIRECT)
                try:self.assertNotEqual(install.read_root(fd,lambda n:None),expected)
                finally:os.close(fd)

    def test_launcher_chain(self):
        self.assertEqual(survey.PREVIOUS[survey.MICRON],(survey.ISOLATE,survey.MICRON_ENTRY))
        self.assertEqual(survey.PREVIOUS[survey.KERNEL_ENTRY],(survey.MICRON_CHECK,survey.MICRON_ENTRY,
                         survey.NVRAM_CHECK,survey.NVRAM_ENTRY,
                         survey.CLOCK_CHECK,survey.CLOCK_ENTRY,
                         survey.REPORT_CHECK,survey.REPORT_ENTRY,
                         survey.PORTS_CHECK,survey.PORTS_ENTRY,
                         survey.MOUNT_CHECK,survey.MOUNT_ENTRY,
                         survey.SMC_CHECK,survey.SMC_ENTRY,
                         survey.LOGIN_CHECK,survey.LOGIN_ENTRY,
                         survey.INPUT_CHECK,survey.INPUT_ENTRY,
                         survey.PLAIN_CHECK,survey.PLAIN_ENTRY,survey.VOODOO_CHECK,survey.VOODOO_ENTRY,
                         survey.PAD_CHECK,survey.PAD_ENTRY,
                         survey.POINTER_CHECK,survey.POINTER_ENTRY,
                         survey.MOUSE_CHECK,survey.MOUSE_ENTRY,
                         survey.ACCOUNT_CHECK,survey.ACCOUNT_ENTRY,
                         survey.HOME_CHECK,survey.HOME_ENTRY,
                         survey.GPU_CHECK,survey.GPU_ENTRY,
                         survey.SCROLL_CHECK,survey.SCROLL_ENTRY,
                         survey.SHUTDOWN_CHECK,survey.SHUTDOWN_ENTRY,survey.BEAT_CHECK,survey.BEAT_ENTRY,survey.MESA_CHECK,survey.MESA_ENTRY,survey.VULKAN_CHECK,survey.VULKAN_ENTRY,survey.METAL_CHECK,survey.METAL_ENTRY,survey.PIPE_CHECK,survey.PIPE_ENTRY,survey.DESK_CHECK,survey.DESK_ENTRY,survey.CURSOR_CHECK,survey.CURSOR_ENTRY,survey.FAST_CHECK,survey.FAST_ENTRY,survey.FLIP_CHECK,survey.FLIP_ENTRY,survey.COLOR_CHECK,survey.COLOR_ENTRY,survey.STEPS_CHECK,survey.STEPS_ENTRY,survey.GIVEN_CHECK,survey.GIVEN_ENTRY,survey.LAYER_CHECK,survey.LAYER_ENTRY,survey.SIDE_CHECK,survey.SIDE_ENTRY,survey.CHECKED_CHECK,survey.CHECKED_ENTRY,survey.WIRELESS_CHECK,survey.WIRELESS_ENTRY,survey.HEARD_CHECK,survey.HEARD_ENTRY,survey.JOIN_CHECK,survey.JOIN_ENTRY,survey.ABSENT_CHECK,survey.ABSENT_ENTRY,survey.LAYOUT_CHECK,survey.LAYOUT_ENTRY,survey.ERIC_CHECK,survey.ERIC_ENTRY,survey.ALLOW_CHECK,survey.ALLOW_ENTRY,survey.LIGHT_CHECK,survey.LIGHT_ENTRY,survey.KERNEL_CHECK))
        self.assertIn(survey.MICRON,survey.PREVIOUS[survey.ISOLATE])
        self.assertEqual(survey.SYSTEM_PARTUUID,stage.ROOT_UUID)
        self.assertEqual(survey.PARTUUID.upper(),stage.ESP_UUID)

    def launcher(self,folder):
        """A fake project and BLADEEFI holding the pair installed on 19 December."""
        project=Path(folder)
        root,link=project/'esp',project/'part1'
        dest,flat=root/'EFI/BOOT/BOOTX64.EFI',root/'EFI/BLADE27/FLAT.BIN'
        dest.parent.mkdir(parents=True)
        flat.parent.mkdir()
        staged=Path('private/confirmed-surveys')
        for sha,name in ((survey.KERNEL_ENTRY,'BOOTX64.EFI'),(survey.KERNEL_CHECK,'BOOTX64.EFI'),
                         (survey.KERNEL_COLLECTION,'FLAT.BIN')):
            copy=project/staged/sha/name
            copy.parent.mkdir(parents=True)
            copy.write_bytes((staged/sha/name).read_bytes())
        dest.write_bytes((staged/survey.LIGHT_ENTRY/'BOOTX64.EFI').read_bytes())
        flat.write_bytes((staged/survey.LIGHT_COLLECTION/'FLAT.BIN').read_bytes())
        return project,root,link,dest,flat

    def run_launcher(self,project,root,link,answer=True,**patches):
        mounted=[root]
        calls=[]
        def command(*args):
            calls.append(args)
            if 'unmount' in args:mounted[0]=None
        with patch.multiple(survey,PROJECT=project,**patches), \
             patch.object(survey,'fingerprint',return_value=(link,1,'diskseq')), \
             patch.object(survey,'identify',side_effect=lambda **k:(link,mounted[0])), \
             patch.object(survey,'command',side_effect=command):
            survey.install_micron_entry(link,root,lambda *args:answer)
        return calls

    def test_entry_launcher_replaces_pair_and_restores(self):
        with tempfile.TemporaryDirectory(dir='build') as folder:
            project,root,link,dest,flat=self.launcher(folder)
            before=dest.read_bytes(),flat.read_bytes()
            self.assertEqual((survey.digest(before[0]),survey.digest(before[1])),(survey.LIGHT_ENTRY,survey.LIGHT_COLLECTION))
            self.assertEqual(self.run_launcher(project,root,link,answer=False),[])
            self.assertEqual((dest.read_bytes(),flat.read_bytes()),before)

            self.run_launcher(project,root,link)
            self.assertEqual((survey.digest(dest.read_bytes()),survey.digest(flat.read_bytes())),
                             (survey.KERNEL_ENTRY,survey.KERNEL_COLLECTION))
            backup,=project.glob('private/efi-backups/*/EFI')
            self.assertEqual(((backup/'BOOT/BOOTX64.EFI').read_bytes(),(backup/'BLADE27/FLAT.BIN').read_bytes()),before)
            for expected in (survey.KERNEL_CHECK,survey.KERNEL_ENTRY):
                self.run_launcher(project,root,link)
                self.assertEqual((survey.digest(dest.read_bytes()),survey.digest(flat.read_bytes())),
                                 (expected,survey.KERNEL_COLLECTION))
            self.assertEqual(sorted(p.name for p in flat.parent.iterdir()),['FLAT.BIN'])

    def test_entry_launcher_refuses_unknown_files(self):
        with tempfile.TemporaryDirectory(dir='build') as folder:
            project,root,link,dest,flat=self.launcher(folder)
            old=dest.read_bytes()
            good=flat.read_bytes()
            flat.write_bytes(b'\0'*len(good))
            with self.assertRaisesRegex(RuntimeError,'collection checksum'):self.run_launcher(project,root,link)
            self.assertEqual(dest.read_bytes(),old)
            flat.write_bytes(good)
            dest.write_bytes(b'unknown')
            with self.assertRaisesRegex(RuntimeError,'Expected the partition check'):self.run_launcher(project,root,link)
            self.assertEqual((dest.read_bytes(),flat.read_bytes()),(b'unknown',good))
            self.assertFalse(list(project.glob('private/efi-backups/*')))

    def test_entry_launcher_resumes_after_interruption(self):
        with tempfile.TemporaryDirectory(dir='build') as folder:
            project,root,link,dest,flat=self.launcher(folder)
            def stop(*args):raise RuntimeError('unplugged')
            with self.assertRaisesRegex(RuntimeError,'unplugged'):
                self.run_launcher(project,root,link,replace_collection=stop)
            # New loader with the old bundle: the loader refuses this pair at boot.
            self.assertEqual((survey.digest(dest.read_bytes()),survey.digest(flat.read_bytes())),
                             (survey.KERNEL_ENTRY,survey.LIGHT_COLLECTION))
            self.run_launcher(project,root,link)
            self.assertEqual((survey.digest(dest.read_bytes()),survey.digest(flat.read_bytes())),
                             (survey.KERNEL_ENTRY,survey.KERNEL_COLLECTION))


if __name__=='__main__':
    unittest.main()
