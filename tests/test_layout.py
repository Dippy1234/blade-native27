import unittest
import clang.cindex as cx
from layout_probe import signature
from audit_extra import audit
class Layout(unittest.TestCase):
    def layout(self,source,language='c'):
        u=cx.Index.create().parse('test.c',args=['-x',language,'-target','x86_64-apple-macos26'],unsaved_files=[('test.c',source)])
        self.assertFalse([str(d) for d in u.diagnostics if d.severity>=3])
        return signature(next(c for c in u.cursor.get_children() if c.spelling=='Target').type)
    def test_pointer_and_padding(self):
        self.assertEqual(self.layout('struct Target {void *a; int b; void *c[2];};'),'1211')
    def test_inherited_layout(self):
        source = """class Base;
        class OSMetaClassBase { virtual void run() = 0; };
        class Base : public OSMetaClassBase { int count; };
        class Target : public Base { void *next; };"""
        self.assertEqual(self.layout(source,'c++'),'121')
    def test_unsupported_inheritance(self):
        for bases in ('virtual A','A, B'):
            with self.assertRaises(ValueError):
                self.layout('struct A {int x;}; struct B {int y;}; struct Target : '+bases+' {};','c++')
    def test_atomic(self):
        self.assertEqual(self.layout('struct Target {_Atomic(void*) p; _Atomic(int) i;};'),'12')
    def test_union(self):
        self.assertEqual(self.layout('union Target {int value; void *p;};'),'3')
    def test_nested(self):
        self.assertEqual(self.layout('struct S {int x; void *p;}; struct Target {struct S nested[2];};'),'2121')
    def test_flexible(self):
        self.assertEqual(self.layout('struct Target {int x; void *p[];};'),'2')
    def test_bitfields(self):
        self.assertEqual(self.layout('struct Target {unsigned x:3,y:4; void *p;};'),'21')
    def test_incomplete(self):
        with self.assertRaises(ValueError):self.layout('struct Target;')
    def test_exclusions(self):
        result=audit()
        self.assertEqual({k for k,v in result.items() if v['state']=='match'},{'processor','thread'})
        self.assertEqual({k for k,v in result.items() if v['state']=='absent'},{'kalloc','IOStartIOKit'})
        self.assertEqual(result['kern_exec']['state'],'different')
    def test_external_root_guard(self):
        import subprocess as sp
        sp.run(['clang++','-std=c++20','-Wall','-Werror','tests/root_guard.cpp','-o','build/root_guard'],check=True)
        sp.run(['build/root_guard'],check=True)
        sp.run(['clang++','-std=c++20','-Wall','-Werror','-DBLADE_INTERNAL_ROOT','tests/root_guard.cpp','-o','build/root_guard_internal'],check=True)
        sp.run(['build/root_guard_internal'],check=True)
    def test_root_probe(self):
        from pathlib import Path
        import subprocess as sp
        staged=Path('build/rootprobe/IOKitBSDInit.cpp').read_text()
        self.assertIn('#include "probe.inc"',staged)
        self.assertNotIn('Match any HFS media',staged)
        symbols=sp.check_output(['llvm-nm','build/rootprobe/IOKitBSDInit.o'],text=True)
        self.assertIn(' T _IOFindBSDRoot',symbols)
    def test_class_control(self):
        import json, subprocess as sp
        from pathlib import Path
        from inspect_macho import inspect
        root=Path('build')
        report=json.loads((root/'classes.json').read_text())
        expected={root/'classes'/(k+'.o') for k,v in report.items() if v['state']=='match'}
        actual=set(map(Path,(root/'class-control.members').read_text().splitlines()))
        self.assertEqual(actual,expected)
        for obj in actual:
            entry=report[obj.stem]
            self.assertEqual(inspect(str(obj))['sha256'],entry['sha256'])
            self.assertTrue(entry['sites'] and all(x['match'] for x in entry['sites']))
        def imports(name):
            return set(sp.check_output(['llvm-nm','-u','-j',root/name],text=True).splitlines())
        before,after=imports('control-only.o'),imports('class-control.o')
        self.assertLess(len(after),len(before))
        self.assertEqual(before-after,set((root/'class-control.resolved').read_text().splitlines()))
        self.assertEqual(after-before,set((root/'class-control.new').read_text().splitlines()))
    def test_single_pass_link(self):
        from pathlib import Path
        import subprocess as sp
        from inspect_macho import inspect
        root=Path('build')
        previous=set((root/'source-control.unresolved').read_text().splitlines())
        for name in ('flat-control','native-control'):
            obj=root/(name+'.o')
            meta=inspect(str(obj))
            self.assertEqual((meta['arch'],meta['filetype']),('x86_64',1))
            missing=set(sp.check_output(['llvm-nm','-u','-j',obj],text=True).splitlines())
            self.assertEqual(missing,set(obj.with_suffix('.unresolved').read_text().splitlines()))
            self.assertEqual(previous-missing,set(obj.with_suffix('.resolved').read_text().splitlines()))
            self.assertFalse(missing-previous)
            self.assertNotIn('_ipc_port_copy_send_any_locked',missing)
            members=obj.with_suffix('.members').read_text().splitlines()
            self.assertEqual(len(members),len(set(members)))
            self.assertIn(str((root/'rootprobe/IOKitBSDInit.o').resolve()),members)
            previous=missing
        self.assertFalse({'_kextd_ping','_cpc_cycles','_kpc_get_classes','_version','_last_kernel_symbol'} & previous)
    def test_driverkit_sources(self):
        from driverkit_inputs import inventory
        import json
        from pathlib import Path
        inputs=inventory()
        self.assertEqual(len(inputs),18)
        self.assertIn('OSObject.iig',inputs['IOService.iig']['includes'])
        self.assertEqual(inputs,json.loads(Path('build/driverkit-inputs.json').read_text()))
        self.assertTrue(inputs['IOService.iig']['imports'])
    def test_template_layouts(self):
        from pathlib import Path
        import json
        report=json.loads(Path('build/classes.json').read_text())
        self.assertEqual(report['libkern__c++__OSArray.cpp']['layouts']['ArrayPtrType'],[8,'1'])
        self.assertEqual(report['iokit__Kernel__IOMemoryDescriptor.cpp']['layouts']['@SerData'],[16,'22'])
        self.assertEqual(report['iokit__Kernel__IOMemoryDescriptor.cpp']['state'],'different')
    def test_expanded_link(self):
        import subprocess as sp
        from inspect_macho import inspect
        from pathlib import Path
        obj=inspect('build/expanded.o')
        self.assertEqual((obj['arch'],obj['filetype']),('x86_64',1))
        before=set(Path('build/checked.unresolved').read_text().splitlines())
        after=set(sp.check_output(['llvm-nm','-u','-j','build/expanded.o'],text=True).splitlines())
        self.assertEqual(before-after,set(Path('build/expanded.resolved').read_text().splitlines()))
        self.assertEqual(after-before,set(Path('build/expanded.new').read_text().splitlines()))
        self.assertFalse(any(s.startswith(('_fki_','_xnulinux')) for s in after))
    def test_preflight(self):
        import subprocess as sp
        sp.run(['bash','efi/preflight.sh'],check=True)
        sp.run(['clang','-fshort-wchar','-Wall','-Werror','tests/preflight.c','-o','build/mock-preflight'],check=True)
        sp.run(['build/mock-preflight'],check=True)
