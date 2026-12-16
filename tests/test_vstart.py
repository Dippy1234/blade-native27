import subprocess
import sys
import unittest

class Vstart(unittest.TestCase):
    def test_mock_exit_and_banner(self):
        subprocess.run(['clang','-Wall','-Werror','-fshort-wchar','-Isrc/xnu/pexpert',
                        '-O2','tests/vstart.c','-o','build/mock-vstart'],check=True)
        subprocess.run(['build/mock-vstart'],check=True)

    def test_isolated_build(self):
        subprocess.run([sys.executable,'tools/vstart.py'],check=True)
        from initial_tables import check
        report=check()
        self.assertEqual(report['end']-report['start'],506*4096)
        self.assertFalse(report['cr3_loaded'])

    def test_high_framebuffer(self):
        subprocess.run(['clang','-Wall','-Werror','-O2','tests/window.c',
                        '-o','build/mock-window'],check=True)
        subprocess.run(['build/mock-window'],check=True)

    def test_interrupt_gates(self):
        subprocess.run(['clang','-Wall','-Werror','-O2','tests/idt.c',
                        '-o','build/mock-idt'],check=True)
        subprocess.run(['build/mock-idt'],check=True)
