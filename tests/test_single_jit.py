import re,unittest
from pathlib import Path
R=Path(__file__).resolve().parent.parent
class SingleJit(unittest.TestCase):
    def test_edit(self):                                         # Safari's JavaScript, 2026-12-22
        src=(R/'src/xnu/bsd/kern/kern_exec.c').read_text();tool=(R/'tools/root_mount.py').read_text()
        d='#define SINGLE_JIT_ENTITLEMENT "com.apple.security.cs.single-jit"\n'
        self.assertEqual(src.count(d),1);uses=[m.start() for m in re.finditer(r'\bvm_map_single_jit\(',src)]
        self.assertEqual(len(uses),2);self.assertTrue(all(u>src.index(d) for u in uses))       # both calls come after the macro
        self.assertEqual(tool.count('(vm_map_single_jit)(map)'),1)
    def test_same_place_as_the_translator(self):
        found=set()
        for f in (R/'rootprobe').rglob('*.h'):
            for m in re.finditer(r'BLADE_TF_SLICE\s*=?\s*(0x[0-9a-fA-F]+|\(?1u?l*\s*<<\s*30\)?)',f.read_text(errors='ignore')):found.add(m[1])
        self.assertTrue(found);self.assertTrue(all(eval(re.sub('[uUlL]+','',x))==0x40000000 for x in found),found)
if __name__=='__main__':unittest.main()
