import unittest,subprocess,json
from pathlib import Path
from inspect_macho import inspect
from verify_types import records,expected
class Research(unittest.TestCase):
    def test_types(self):
        actual=records(Path('build/entry/locks_i386.o'))|records(Path('build/entry/cpu_topology.o'))
        self.assertEqual(actual,expected)
        self.assertEqual(actual,records(Path('../macos27/root/new/System/Library/Kernels/kernel')))
    def test_archive(self):
        members=subprocess.check_output(['llvm-ar','t','build/entry/intel.a'],text=True).splitlines()
        self.assertEqual(len(set(members)),80)
        for member in members:
            d=inspect('build/entry/'+member)
            self.assertEqual((d['arch'],d['filetype']),('x86_64',1))
    def test_partial(self):
        obj=inspect('build/partial.o')
        self.assertEqual((obj['arch'],obj['filetype']),('x86_64',1))
        names=subprocess.check_output(['llvm-nm','build/partial.o'],text=True)
        defined={a.split()[-1] for a in names.splitlines() if len(a.split())==3}
        self.assertTrue({'__start','_vstart','_i386_init','_bsd_init','_PE_init_platform'}<=defined)
        self.assertNotRegex(names,r' U _(fki_|xnulinux)')
    def test_runtime_inventory(self):
        rows=json.loads(Path('private/runtime.json').read_text())
        self.assertEqual(len(rows),963)
        self.assertTrue(all(r['verified'] and 'x86_64' in r['result'] for r in rows))
    def test_driver_inventory(self):
        graph=json.loads(Path('private/drivers.json').read_text())
        xhci='com.apple.driver.usb.AppleUSBXHCIPCI'
        d=graph['25G342'][xhci]
        self.assertEqual(d['state'],'Intel slice')
        self.assertIn('com.apple.iokit.IOACPIFamily',d['dependencies'])
        self.assertEqual(graph['26B131'][xhci]['state'],'executable absent')
        self.assertEqual(graph['Hao']['com.apple.kec.HaoExec']['state'],'Intel slice')
