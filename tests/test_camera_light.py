import plistlib,shutil,struct,subprocess,tempfile,unittest
from pathlib import Path
import camera_kext
CLANG=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'
DEXT=Path('/System/Library/DriverExtensions/com.apple.DriverKit-UVCUserService.dext/Info.plist')

class CameraLight(unittest.TestCase):
    def test_light_description(self):self.program('light_view')
    def test_turning(self):self.program('turn_view')
    def program(self,name):
        cc=CLANG if CLANG.exists() else shutil.which('clang++')
        with tempfile.TemporaryDirectory() as t:
            for extra in ([],['-fsanitize=address,undefined','-fno-sanitize-recover=all']):
                made=subprocess.run([cc,'-O1','-std=c++17','-xc++','-Wall','-Wextra','-Werror',*extra,f'tests/{name}.cpp','-o',t+'/a'],capture_output=True,text=True)
                if extra and made.returncode:continue       # no sanitizer library on this machine
                self.assertEqual(made.returncode,0,made.stderr)
                ran=subprocess.run([t+'/a'],capture_output=True,text=True)
                self.assertEqual((ran.returncode,ran.stdout.split('\n')[-2] if ran.stdout else ''),(0,'OK'),ran.stderr[-1500:])

    @unittest.skipUnless(DEXT.exists(),'needs macOS 27')
    def test_labels_are_apples(self):
        rule=plistlib.loads(DEXT.read_bytes())['IOKitPersonalities']['UVCMatching-ExternalCamera']['IOProviderMergeProperties']
        ours={k:v for k,v in camera_kext.LABELS.items() if k!='CameraBundleIDPublished'}
        self.assertEqual(ours,{k:rule[k] for k in ours})

    @unittest.skipUnless(DEXT.exists(),'needs macOS 27')
    def test_match_has_apples_form(self):
        rule=plistlib.loads(DEXT.read_bytes())['IOKitPersonalities']['UVCMatching-Display']
        ours=camera_kext.info()['IOKitPersonalities']['BladeCamera']
        usb=lambda d:{k for k in d if k.startswith(('b','id'))}
        self.assertEqual(usb(ours),usb(rule))
        self.assertEqual([ours[k] for k in ('bInterfaceClass','bInterfaceSubClass','bInterfaceNumber','bConfigurationValue')],
            [rule[k] for k in ('bInterfaceClass','bInterfaceSubClass','bInterfaceNumber','bConfigurationValue')])
        self.assertEqual((ours['idVendor'],ours['idProduct']),(1118,3102))

    def test_usb_buffer(self):
        from collection_probe import USB_COUNTS,usb_buffer
        table=b''.join(b'\x11'*8+struct.pack('<4I',*row) for row in USB_COUNTS)
        def collection(body):
            seg=struct.pack('<II16s4Q4I',25,72,b'__DATA_CONST',0xffffff8000100000+8192,len(body),8192,len(body),3,3,0,0)
            kext=struct.pack('<8I',0xfeedfacf,0x1000007,3,11,1,len(seg),0x80000000,0)+seg
            name=b'com.apple.iokit.IOUSBHostFamily\0'.ljust(40,b'\0')
            entry=struct.pack('<IIQQII',0x80000035,32+len(name),0,4096,32,0)+name
            top=struct.pack('<8I',0xfeedfacf,0x1000007,3,12,1,len(entry),0,0)+entry
            return (top.ljust(4096,b'\0')+kext).ljust(8192,b'\0')+body
        body=b'x'*40+table+b'y'*24+table+b'z'*16;before=collection(body);after=usb_buffer(before,0)
        changed=[i for i in range(len(before)) if before[i]!=after[i]]
        self.assertEqual(changed,[8192+40+248,8192+40+len(table)+24+248])
        self.assertEqual({after[i] for i in changed},{2})
        with self.assertRaises(ValueError):usb_buffer(after,0)      # nothing left to change

if __name__=='__main__':unittest.main()
