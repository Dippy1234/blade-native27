import subprocess
import sys
import unittest

class Vstart(unittest.TestCase):
    def test_identity_walk(self):
        subprocess.run(["clang","-Wall","-Wextra","-Werror","-O2","tests/identity.c",
                        "-o","build/mock-identity"],check=True)
        subprocess.run(["build/mock-identity"],check=True)

    def test_mock_exit_and_banner(self):
        subprocess.run(['clang','-Wall','-Werror','-fshort-wchar','-Isrc/xnu/pexpert',
                        '-O2','tests/vstart.c','-o','build/mock-vstart'],check=True)
        subprocess.run(['build/mock-vstart'],check=True)

    def test_isolated_build(self):
        subprocess.run([sys.executable,'tools/vstart.py'],check=True)
        from map_rehearsal import check
        report=check()
        self.assertEqual(report['end']-report['start'],506*4096)
        self.assertFalse(report['cr3_loaded'])
        self.assertEqual(report['end_after_maps']-report['start'],578*4096)
        self.assertGreater(report['framebuffer_test_base'],report['physmap_gib']<<30)

        from pathlib import Path
        import boot_cpu
        from map_rehearsal import hib_layout
        out=Path('build/cpu-entry')
        boot_cpu.harness(out)
        self.assertEqual(check(cpu=True)['cpu_aliases'],9)
        image=bytearray((out/'payload.bin').read_bytes())
        symbols=boot_cpu.symbols(out/'kernel')
        layout=hib_layout(out/'kernel')
        for name in ('cpu_data_ptr','cpu_data_master','scdatas','real_ncpus',
                     'kernel_ldt_desc64','kernel_tss_desc64'):
            i=symbols[name]-layout['HIB_ADDR']+(8 if name.startswith('kernel_') else 0)
            image[i]^=1
            with self.subTest(name=name),self.assertRaises(ValueError):
                boot_cpu.check(image,symbols,layout)
            image[i]^=1

    def test_high_framebuffer(self):
        subprocess.run(['clang','-Wall','-Werror','-O2','tests/window.c',
                        '-o','build/mock-window'],check=True)
        subprocess.run(['build/mock-window'],check=True)

    def test_interrupt_gates(self):
        subprocess.run(['clang','-Wall','-Werror','-O2','tests/idt.c',
                        '-o','build/mock-idt'],check=True)
        subprocess.run(['build/mock-idt'],check=True)

    def test_transition_bytes(self):
        from pathlib import Path
        import struct
        from transition import validate
        path=Path('build/transition-test.obj')
        subprocess.run(['clang','--target=x86_64-pc-windows-msvc','-c','efi/transition.S','-o',path],check=True)
        obj=path.read_bytes()
        n,start,relocations=struct.unpack_from('<III',obj,36)
        self.assertEqual((n,relocations),(168,0))
        raw=obj[start:start+n]
        self.assertEqual(validate(raw),98)
        for pos in range(n):
            changed=bytearray(raw)
            changed[pos]^=1
            with self.subTest(offset=pos),self.assertRaises(ValueError):
                validate(changed)
