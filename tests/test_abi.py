import json,subprocess as sp,unittest
from pathlib import Path
from kld_segments import bootstrap,sections
from pseudo_devices import devices
from verify_types import records
from audit_extra import kernel

b=Path('build')
work=b/'kernel-cpp'
obj=b/'abi-control.o'

class KernelABI(unittest.TestCase):
    def test_devices(self):
        text='\n'.join((Path('src/xnu/config')/n).read_text() for n in ('MASTER','MASTER.x86_64'))
        expected=devices(text)
        self.assertEqual(len(expected),15)
        self.assertEqual(expected['pty'],(128,'pty_init'))
        self.assertNotIn('ksancov',expected)
        self.assertEqual(json.loads((work/'ioconf.json').read_text())['entries'],json.loads(json.dumps(expected)))
        with self.assertRaises(ValueError):
            devices(text+'\npseudo-device pty 1 init other\n')
    def test_bootstrap(self):
        raw=(work/'libsa__bootstrap.cpp.o').read_bytes()
        self.assertEqual(bootstrap(raw),(work/'bootstrap-kld.o').read_bytes())
        with self.assertRaises(ValueError):bootstrap(raw[:64])
        layout={(n,s) for _,n,s,size in sections(obj.read_bytes()) if size}
        for name in (b'__mod_init_func',b'__mod_term_func'):
            self.assertIn((name,b'__KLDDATA'),layout)
        self.assertIn((b'__text',b'__KLD'),layout)
    def test_vm_aliases(self):
        symbols={}
        for line in sp.check_output(['llvm-nm','--extern-only','--defined-only',obj],text=True).splitlines():
            fields=line.split()
            if len(fields)==3:symbols[fields[2]]=fields[0]
        for name in ('_vm_allocate','_mach_vm_allocate','_mach_vm_deallocate'):
            self.assertEqual(symbols[name],symbols[name+'_external'])
        self.assertIn('_pseudo_inits',symbols)
        self.assertIn('_IOFindBSDRoot',symbols)
    def test_imports(self):
        before=set((b/'native-control.unresolved').read_text().splitlines())
        after=set(sp.check_output(['llvm-nm','-uj',obj],text=True).splitlines())
        self.assertEqual(after,set((b/'abi-control.unresolved').read_text().splitlines()))
        self.assertFalse(after-before)
        self.assertNotIn('___cxa_atexit',after)
        self.assertEqual(before-after,set((b/'abi-control.resolved').read_text().splitlines()))
    def test_value_object(self):
        r=records(work/'OSValueObject.o',True)
        ref=records(kernel,True)
        self.assertEqual(r['site.OSValueObject<int>'],{('121',97,24)})
        self.assertTrue(all(v<=ref[k] for k,v in r.items()))
    def test_nvram_isolation(self):
        report=json.loads((b/'nvram-probe.json').read_text())
        self.assertEqual(len(report['provides']),3)
        self.assertEqual(sum(not r['match'] for r in report['sites']),2)
        self.assertNotIn('IONVRAM.cpp.o',obj.with_suffix('.members').read_text())
        self.assertTrue(set(report['provides'])<=set(obj.with_suffix('.unresolved').read_text().splitlines()))
