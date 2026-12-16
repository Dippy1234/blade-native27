import json,os,subprocess as sp,unittest
from pathlib import Path
from apfs_system import regular,system,checked
from system_image import START,source,binding,layout

class SystemImage(unittest.TestCase):
    def test_restore(self):
        with regular(source()) as f:
            n=os.fstat(f.fileno()).st_size
            info=system(f,0,n)
            self.assertEqual(info['role'],'System')
            self.assertFalse(info['grouped'])
            with self.assertRaises(ValueError):system(f,0,n-4096)
            f.seek(0)
            b=bytearray(f.read(4096))
            b[984]^=1
            with self.assertRaises(ValueError):checked(b)
    def test_efi_root(self):
        candidates=sorted(Path('build').glob('system-26B131-*/system.json'),key=lambda p:p.stat().st_mtime)
        self.assertTrue(candidates,'Run python3 tools/system_image.py first')
        for grouped in (False,True):
            matches=[p for p in candidates if ('-group-' in p.parent.name)==grouped]
            if matches:
                with self.subTest(grouped=grouped):self.verify_root(matches[-1])

    def verify_root(self,manifest):
        meta=json.loads(manifest.read_text())
        image=manifest.parent/'disk.img'
        with regular(image) as f:
            root=system(f,START*512,meta['size'])
            self.assertEqual(root['volume'],meta['volume'])
            ids=layout(image,meta['size'])
            self.assertEqual(ids['partition'],meta['partition'])
            self.assertEqual(ids['esp'],meta['esp'])
            if root['grouped']:
                self.assertEqual(set(root['members']),{'Data','Preboot','VM'})
                self.assertEqual(root['members'],meta['members'])
                from group_audit import inspect_group
                self.assertEqual(set(inspect_group(manifest.parent).values()),{'matched'})
            header=binding(f,meta)
        config=Path('build/check-system.h')
        config.write_text(header)
        from handoff import apple_parser
        Path("build/apple_dt.inc").write_text(apple_parser())
        sp.run(['clang','-Ibuild','-Isrc/xnu/pexpert','-include','build/preflight-collection/range.h',
                '-include',config,'-Wall','-Werror','-fshort-wchar','-O2','tests/system_probe.c',
                '-o','build/check-system'],check=True)
        sp.run(['build/check-system',image],check=True)
