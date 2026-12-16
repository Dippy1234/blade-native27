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
        pe=Path('src/xnu/pexpert/gen/pe_gen.c').read_text()
        body=pe[pe.index('__mockable uint32_t\nPE_get_random_seed('):pe.index('unsigned char appleClut8')]
        (out/'seed_reader.h').write_text(pe[:pe.index('*/')+2]+'\n'+body)
        tsc=Path('src/xnu/osfmk/i386/tsc.c').read_text()
        body=tsc[tsc.index('uint64_t        busFCvtt2n ='):tsc.index('void\ntsc_get_info(')]
        (out/'tsc_reader.h').write_text(tsc[:tsc.index('*/')+2]+'\n'+body)
        for opts in ([],['-DBLADE_TABLES'],['-DBLADE_TABLES','-DBLADE_MAPS'],
                     ['-DBLADE_TABLES','-DBLADE_MAPS','-DBLADE_SWITCH'],
                     ['-DBLADE_TABLES','-DBLADE_MAPS','-DBLADE_SWITCH','-DBLADE_CLOCK']):
            subprocess.run(['clang',*opts,'-fshort-wchar','-O2','-Wall','-Werror','-I'+str(out),'-Isrc/xnu/pexpert',
                        'tests/platform.c','-o',out/'mock'],check=True)
            subprocess.run([out/'mock'],check=True)
