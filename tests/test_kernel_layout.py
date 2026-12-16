from pathlib import Path
import json,subprocess as sp,unittest
from inspect_macho import inspect
from plan import plan
from driverkit_inputs import inventory

class ResearchLayout(unittest.TestCase):
    out=Path('build/iig-research')
    def test_driverkit_measurement(self):
        report=json.loads((self.out/'inventory.json').read_text())
        inputs=inventory()
        self.assertEqual(set(report),set(inputs))
        for name,item in report.items():
            self.assertEqual(item['input'],inputs[name]['sha256'])
            self.assertEqual(item['sha256'],inspect(str(self.out/(name+'.cpp.o')))['sha256'])
            self.assertTrue(all(s[1] for s in item['records']))
        missing=set((self.out/'resolved').read_text().splitlines())
        self.assertEqual(missing,{s for v in inputs.values() for s in v['imports']})
        self.assertFalse((self.out/'new').read_text())
        self.assertNotIn('iig-research',Path('build/abi-control.members').read_text())
    def test_logging(self):
        old=set(Path('build/abi-control.unresolved').read_text().splitlines())
        new=set(sp.check_output(['llvm-nm','-uj','build/firehose/logging-control.o'],text=True).splitlines())
        self.assertEqual(new,{s for s in old if not s.startswith('___firehose_')})
        self.assertEqual(len(old-new),5)
    def test_kernel_layout(self):
        binary=self.out/'kernel.layout-probe'
        m=inspect(str(binary))
        self.assertEqual(m['sha256'],json.loads((self.out/'kernel.json').read_text())['sha256'])
        self.assertFalse(plan(m)['transfer'])
        self.assertFalse(sp.check_output(['llvm-nm','-uj',binary]))
        symbols={}
        for line in sp.check_output(['llvm-nm',binary],text=True).splitlines():
            parts=line.split()
            if len(parts)==3 and parts[2] in ('__start','_pstart','_vstart','_i386_init','_IOFindBSDRoot'):
                symbols[parts[2]]=int(parts[0],16)
        self.assertEqual(len(symbols),5)
        headers=sp.check_output(["llvm-objdump","--macho","--private-headers",binary],text=True)
        self.assertRegex(headers,r"sectname __bss\s+segname __DATA\s+addr 0x[0-9a-fA-F]+000\s+size \S+\s+offset \d+\s+align 2\^14")
        self.assertEqual(m['rip'],symbols['__start'])
        self.assertEqual(m['rip'],symbols['_pstart'])
        hib=m['segments'][m['names'].index('__HIB')]
        text=m['segments'][m['names'].index('__TEXT')]
        self.assertEqual((hib[0],text[0]),(0xffffff8000100000,0xffffff8000200000))
        self.assertLessEqual(hib[0]+hib[1],text[0])
        data=binary.read_bytes()
        self.assertIn(b'Blade Native 27 XNU i386_init',data)
        self.assertIn(b'USB ancestry matched, stopped before mount',data)
        sp.run(['clang','-Wall','-Werror','-fshort-wchar','tests/kernel_read.c','-o','build/kernel-read'],check=True)
        pc,offset,zero,count=sp.check_output(['build/kernel-read'],text=True).split()
        self.assertEqual(int(pc,16),m['rip'])
        self.assertEqual(int(offset),hib[2]+m['rip']-hib[0])
        self.assertEqual(int(zero),sum(s[1]-s[3] for s in m['segments'] if s[1]))
        self.assertEqual(int(count),len(plan(m)['ranges']))
        self.assertEqual(data[int(offset):int(offset)+2],b'\x89\xc7')
        (self.out/'entry-check.json').write_text(json.dumps(dict(symbols=symbols,entry_offset=int(offset),
             zero_bytes=int(zero),ranges=int(count),transfer=False,sha256=m['sha256']),indent=2))
    def test_simulated_mapping(self):
        from entry_dryrun import dryrun
        path=self.out/'kernel.layout-probe'
        meta=inspect(str(path))
        raw=path.read_bytes()
        result=dryrun(meta,raw)
        self.assertFalse(result['transfer'])
        self.assertEqual(result['entry'],meta['rip']-0xffffff8000000000)
        self.assertEqual(result['memory_sha256'],json.loads((self.out/'dryrun.json').read_text())['memory_sha256'])
        with self.assertRaises(ValueError):dryrun(meta,raw[:-4096])
        meta['rip']=0xffffff8000200000
        with self.assertRaises(ValueError):dryrun(meta,raw)
