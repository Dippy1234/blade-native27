from pathlib import Path
import subprocess
import unittest

class PlatformTree(unittest.TestCase):
    def test_xnu_reader(self):
        # Use the real parser with host definitions for kernel-only includes.
        out=Path('build/platform-test')
        out.mkdir(exist_ok=True)
        for src in ('gen/device_tree.c','pexpert/device_tree.h'):
            path=Path('src/xnu/pexpert')/src
            (out/path.name).write_text(''.join(line for line in path.read_text().splitlines(True)
                                                if not line.startswith('#include ')))
        for opts in ([],['-DBLADE_TABLES']):
            subprocess.run(['clang',*opts,'-fshort-wchar','-O2','-Wall','-Werror','-I'+str(out),'-Isrc/xnu/pexpert',
                        'tests/platform.c','-o',out/'mock'],check=True)
            subprocess.run([out/'mock'],check=True)
