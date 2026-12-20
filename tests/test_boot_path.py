import json,plistlib,subprocess as sp,unittest
from pathlib import Path
from driver_symbols import audit,reachable
from inspect_macho import inspect

class BootPath(unittest.TestCase):
    def test_range_availability(self):
        sp.run(['clang','-Wall','-Werror','-fshort-wchar','tests/availability.c','-o','build/check-availability'],check=True)
        sp.run(['build/check-availability'],check=True)
    def test_aliases(self):
        root=Path('build/iig-research')
        kernel=root/'kernel.layout-probe'
        addresses={}
        for row in sp.check_output(['llvm-nm','-g','--defined-only',kernel],text=True).splitlines():
            fields=row.split()
            if len(fields)==3:addresses[fields[2]]=fields[0]
        aliases=(root/'symbolsets/all-alias.exp').read_text().splitlines()
        self.assertEqual(len(aliases),113)
        for row in aliases:
            target,alias=row.split()
            self.assertEqual(addresses[target],addresses[alias],alias)
        self.assertIn('__LINKINFO',inspect(str(kernel))['names'])
        raw=(root/'symbolsets/symbolsets.plist').read_bytes()
        self.assertIn(raw,kernel.read_bytes())
        self.assertEqual(len(plistlib.loads(raw)['SymbolsSets']),9)
    def test_driver_dependencies(self):
        actual=audit()
        self.assertEqual(actual,json.loads(Path('build/driver-symbols.json').read_text()))
        rows=actual['drivers']
        self.assertEqual(len(rows),39)
        self.assertNotIn('com.apple.driver.AppleRTC',rows)   # writes CMOS; see rootprobe/blade_clock.inc
        self.assertIn('com.apple.kec.pthread',rows)
        self.assertIn('com.apple.security.sandbox',rows)
        self.assertTrue(all(not (d['missing'] or d['outside_dependencies'] or d['weak_missing']) for d in rows.values()))
        self.assertEqual([k for k,v in rows.items() if v['stock_unavailable']],['com.apple.driver.AppleEFINVRAM'])
        self.assertEqual(rows['com.apple.driver.AppleEFINVRAM']['stock_unavailable'],
                         sorted(Path('patches/25G342-Unsupported.exports').read_text().splitlines()))
    def test_cycle(self):
        graph={'a':{'dependencies':['b']},'b':{'dependencies':['a','c']},'c':{},'d':{}}
        self.assertEqual(reachable(graph,'a'),{'b','c'})
    def test_provider_metadata(self):
        from boot_providers import report
        device=dict(vendor=0x8086,device=0x9a17,idVendor=0x152d,idProduct=0xf583,
                    bDeviceClass=0,bDeviceSubClass=0,bInterfaceClass=8,
                    bInterfaceSubClass=6,bInterfaceProtocol=0x50,type=0)
        device['class']=0x0c0330
        result=report(device)
        self.assertEqual(len(result['criteria']),11)
        self.assertTrue(all(result['criteria'].values()))
        self.assertEqual(result['versions'],dict(count=265,invalid=[],below_compatible=[]))
        self.assertFalse(result['loaded'] or result['mounted'])
    def test_nonmatching_storage(self):
        from boot_providers import report
        device={'class':0x010802,'bDeviceClass':9,'bDeviceSubClass':0,
                'bInterfaceClass':3,'bInterfaceSubClass':1,'bInterfaceProtocol':0x62,'type':5}
        matches=report(device)['criteria']
        for key in ('xhci','usb','interface','transport','scsi'):
            self.assertFalse(matches[key])
    def test_incompatible_request(self):
        from boot_providers import dependencies
        info={'provider':{'CFBundleVersion':'2.0','OSBundleCompatibleVersion':'1.0'}}
        for version,field in [('2.0.1','invalid'),('broken','invalid'),('1.0b1','below_compatible')]:
            graph={'consumer':{'dependencies':{'provider':version}}}
            self.assertEqual(len(dependencies(graph,info)[field]),1)
