import unittest,struct,subprocess,pathlib
from inspect_macho import parse,inspect
from plan import plan
from target import proposal
from pe import verify

def read(b):
    return parse(lambda p,n:b[p:p+n],len(b))
def thin(e='<',t=2):
    return struct.pack(e+'10I16s',0xfeedfacf,0x1000007,3,t,1,24,0,0,27,24,bytes(16))
class Formats(unittest.TestCase):
    def test_thin(self):
        for e in '<>':
            self.assertEqual(read(thin(e))['uuid'],'00000000-0000-0000-0000-000000000000')
            self.assertEqual(read(struct.pack(e+'7I',0xfeedface,7,3,1,0,0,0))['arch'],'i386')
    def test_fat(self):
        for e in '<>':
            for wide in [0,1]:
                b=struct.pack(e+('4IQQII' if wide else '7I'),0xcafebabe+wide,1,0x1000007,3,64,56,0,*([0] if wide else []))
                b=b.ljust(64,b'\0')+thin()
                self.assertEqual(read(b)['slices'][0]['arch'],'x86_64')
                with self.assertRaises(ValueError):read(b[:-1])
    def test_bounds(self):
        for i in range(56):
            with self.assertRaises(ValueError):read(thin()[:i])
        with self.assertRaises(ValueError):read(thin()[:36]+bytes(20))
    def test_device(self):
        with self.assertRaises(ValueError):inspect('/dev/null')
    def test_wrapper(self):
        self.assertEqual(read(b'\x7fELF')['format'],'ELF')
        self.assertEqual(read(b'blah')['format'],'unresolved')
        self.assertIn('fileset',read(thin(t=12))['format'])
        with self.assertRaises(ValueError):read(b'XNU86KC\0'+bytes(24))
    def test_cache(self):
        h=b'dyld_v1  x86_64\0'+struct.pack('<II',104,0)+bytes(80)
        self.assertEqual(read(h)['arch'],'x86_64')
        with self.assertRaises(ValueError):read(h[:-1])
    def test_layout(self):
        d=read(thin())
        d['segments']=[[4096,4096,0,16,5]]
        self.assertFalse(plan(d)['transfer'])
        d['segments']*=2
        with self.assertRaises(ValueError):plan(d)
    def test_pe(self):
        b=bytearray(pathlib.Path('build/EFI/BOOT/BOOTX64.EFI').read_bytes())
        verify(b)
        p=struct.unpack_from('<I',b,60)[0]
        for i in (0,p,p+4,p+24,p+92):
            bad=b.copy()
            bad[i]^=1
            with self.assertRaises(ValueError):verify(bad)
        with self.assertRaises(ValueError):verify(b[:64])
    def test_firmware(self):
        subprocess.run(['clang','-fshort-wchar','tests/mock.c','-o','build/mock'],check=True)
        subprocess.run(['build/mock'],check=True)

class Targets(unittest.TestCase):
    def disk(self,name='sda',serial='ABC'):
        return dict(name=name,model='external',size=512110190592,serial=serial,ids=['usb-'+serial],tran='usb',type='disk',holders=[],children=[dict(type='part',name=name+'1',holders=[])])
    def setUp(self):
        self.d=self.disk()
        self.c=self.d['children'][0]
    def ok(self):return proposal([self.d],'usb-ABC',set(),True)
    def test_idle(self):self.assertTrue(self.ok())
    def test_missing(self):self.assertFalse(proposal([],'usb-ABC',set(),True))
    def test_equal(self):
        pair=[self.d,self.disk('sdb','DEF')]
        self.assertFalse(proposal(pair,'512110190592',set(),True))
        self.assertTrue(proposal(pair,'usb-DEF',set(),True))
    def test_duplicate(self):self.assertFalse(proposal([self.d,self.disk('sdb')],'usb-ABC',set(),True))
    def test_rename(self):self.assertTrue(proposal([self.disk('sdc')],'usb-ABC',set(),True))
    def test_no_serial(self):
        self.d['serial']=None
        self.assertFalse(self.ok())
    def test_mounted(self):
        self.c['mountpoints']=['/media']
        self.assertFalse(self.ok())
    def test_mapped(self):
        self.c['children']=[dict(name='dm-0',type='crypt',mountpoints=['/'])]
        self.assertFalse(self.ok())
    def test_protected(self):self.assertFalse(proposal([self.d],'usb-ABC',{'sda1'},True))
    def test_missing_visibility(self):self.assertFalse(proposal([self.d],'usb-ABC',set(),False))
    def test_swap(self):
        self.c['swap']=True
        self.assertFalse(self.ok())
    def test_held(self):
        self.c['holders']=['md0']
        self.assertFalse(self.ok())

class Handoff(unittest.TestCase):
    def setUp(self):
        import json
        self.offsets=json.loads(pathlib.Path('build/layout.json').read_text())
        self.buf=bytearray(4096)
        struct.pack_into('<HHB',self.buf,0,1,2,64)
        struct.pack_into('<4I',self.buf,1032,0x10000,48,48,1)
        struct.pack_into('<4I',self.buf,1072,0x20000,4096,0x200000,0x400000)
        struct.pack_into('<Q',self.buf,1256,0x300000)
        self.desc=struct.pack('<IIQQQQ8x',2,0,0x1000,0,4096,0)
    def check(self):
        from plan import check_handoff
        return check_handoff(self.buf,self.offsets,[(0x80000,4096)],self.desc)
    def test_layout(self):self.assertEqual(len(self.check()),4)
    def test_stride(self):
        struct.pack_into('<I',self.buf,1040,39)
        with self.assertRaises(ValueError):self.check()
    def test_overlap(self):
        struct.pack_into('<I',self.buf,1072,0x10000)
        with self.assertRaises(ValueError):self.check()
    def test_pointer_wrap(self):
        struct.pack_into('<I',self.buf,1072,0xfffffff0)
        with self.assertRaises(ValueError):self.check()
    def test_outside_map(self):
        self.desc=struct.pack('<IIQQQQ8x',2,0,0x1000,0,1024,0)
        with self.assertRaises(ValueError):self.check()
    def test_reserved_memory(self):
        self.desc=struct.pack('<IIQQQQ8x',0,0,0x1000,0,4096,0)
        with self.assertRaises(ValueError):self.check()
    def test_split_loader_ranges(self):
        from handoff import descriptor
        self.desc=descriptor(2,0x1000,0x3ff000)+descriptor(1,0x400000,0x200000)
        struct.pack_into('<I',self.buf,1036,len(self.desc))
        self.assertEqual(len(self.check()),4)
        self.desc=descriptor(2,0x1000,0x3fe000)+descriptor(1,0x400000,0x200000)
        with self.assertRaises(ValueError):self.check()
    def test_standalone_handoff(self):
        from handoff import run
        run()
    def test_bad_kc(self):
        struct.pack_into('<Q',self.buf,1256,2**40)
        with self.assertRaises(ValueError):self.check()

class Physical(unittest.TestCase):
    def test_uefi(self):
        # Historical evidence reviewed 2026-12-16. This does not initiate a boot.
        import hashlib,json
        from install_survey import PARTUUID
        photos={
            '20261216_214249.jpg':'b780ac6823aa21cc8c85b0b838fc88bdcdf1e7c571b280812a13bf3bf08fd653',
            '20261216_214252.jpg':'aea5c120f0134a0e2f4f97c1e3db14ea35f23dc31569d6751caf33eb92df0015',
        }
        digest='2ebad33adaa501b0c6df4e6ece27eebe5bbcf2958b020c5bf5a0720d01190eb0'
        receipt=pathlib.Path('private/efi-backups/BLADEEFI-2h18agtd/verified.json')
        loader=pathlib.Path('private/confirmed-surveys')/digest/'BOOTX64.EFI'
        # Prefer the project's private copies; fall back to the original download.
        def photo(name):
            kept=pathlib.Path('private/physical')/name
            return kept if kept.is_file() else pathlib.Path.home()/'Downloads'/name
        files={photo(name):value for name,value in photos.items()}
        files[loader]=digest
        if not all(p.is_file() for p in [receipt,*files]):
            self.skipTest('Private 16 December F12 evidence unavailable')
        for path,expected in files.items():
            with path.open('rb') as f:
                self.assertEqual(hashlib.file_digest(f,'sha256').hexdigest(),expected)
        record=json.loads(receipt.read_text())
        self.assertEqual((record['sha256'],record['size']),(digest,8192))
        # GPT partition 1 transcribed from the second photo.
        self.assertEqual(PARTUUID,'3dcbf6d9-fd02-45c8-9f52-99fc6b4a60b4')
    @unittest.skip('Research kernel linked, no physical XNU entry trace')
    def test_xnu(self):pass
    @unittest.skip('No post-handoff IOKit ancestry or external marker read')
    def test_external(self):pass
    @unittest.skip('Offline APFS group verified, no hardware PID 1 or desktop evidence')
    def test_desktop(self):pass
    @unittest.skip('No approved cold boot or isolation')
    def test_recovery(self):pass
