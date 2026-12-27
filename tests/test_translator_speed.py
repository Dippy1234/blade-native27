"""ARM programs that check what was made faster on 26 December: direct SHA-256, LDAPUR/STLUR, UMAXP (arm_direct.c), FJCVTZS (jcvt.c), threads made with all signals blocked (arm_masked_thread.c),
Chromium's memory zones (arm_zone.c); and the signature check of whole files (page_sums.c). Each of these compares with its own calculation. arm_lanes.c (vector instructions one by one), arm_branches.c (comparisons, branches, indexed memory, atomics) and arm_zero.c (a jump to a bad
address is a signal) print results: the fast translation must print what the exact mode prints. BLADE_TRANSLATOR: another build's folder."""
import os,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];NEW=Path(os.environ.get('BLADE_TRANSLATOR',ROOT/'build/new-translator')).resolve()
CC=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang';SDK=Path.home()/'w/dvm/toolchains/sdks/MacOSX26.1.sdk';BIN=Path.home()/'.local/blade-toolchain/bin'
@unittest.skipUnless(CC.exists() and SDK.exists() and (BIN/'clang').exists() and (NEW/'libhao.dylib').exists(),'no compiler or no translator here')
class Speed(unittest.TestCase):
    def arm(self,name,**env):
        with tempfile.TemporaryDirectory(dir=ROOT/'build') as d:
            subprocess.run([BIN/'clang','-target','arm64-apple-macos26.0','-march=armv8.5-a+aes+sha2+crc+dotprod+rdm','-isysroot',SDK,f'-B{BIN}','-Wl,-adhoc_codesign','-O1','-w','-framework','CoreFoundation',ROOT/'tests'/name,'-o',d+'/t'],check=True,capture_output=True)
            subprocess.run(['/usr/bin/codesign','-f','-s','-','--entitlements',ROOT/'tests/jit.entitlements',d+'/t'],check=True,capture_output=True)
            r=subprocess.run([d+'/t'],capture_output=True,text=True,timeout=60,stdin=subprocess.DEVNULL,env={**os.environ,'DYLD_LIBRARY_PATH':str(NEW),**env})
        self.assertEqual(r.returncode,0,r.stdout[-300:]+r.stderr[-300:])
        return r.stdout
    def test_direct_instructions(self):self.assertIn('all right',self.arm('arm_direct.c'))
    def test_javascript_rounding(self):self.arm('jcvt.c')
    def test_thread_made_with_signals_blocked(self):self.arm('arm_masked_thread.c')
    def test_chromium_memory_zone(self):self.arm('arm_zone.c')
    def test_blocks(self):self.arm('arm_blocks.c')
    def test_instructions_programs_are_told_about(self):self.assertIn('all right',self.arm('arm_isa.c'))
    def test_thread_variables(self):self.assertIn('all right',self.arm('arm_tls.c'))
    def test_code_written_over_while_it_runs(self):self.assertIn('all right',self.arm('arm_rewrite.c'))
    def test_fast_and_exact_agree(self):
        for f in 'arm_lanes.c','arm_branches.c','arm_zero.c':
            with self.subTest(f):
                exact=self.arm(f,HAO_INTERP='1');self.assertGreater(len(exact),100)
                for chip in 'host','baseline':self.assertEqual(self.arm(f,HAO_CPU_FEATURES=chip),exact,chip)
    def test_page_sums(self):
        inc=ROOT/'build/hao-jit/runtime/include'
        if not (inc/'hao/cpufeat.h').exists():self.skipTest('translator source not written out')
        with tempfile.TemporaryDirectory(dir=ROOT/'build') as d:
            subprocess.run([CC,'-O2','-w','-isysroot',SDK,'-mmacosx-version-min=26.0',f'-I{ROOT}/hao',f'-I{inc}',ROOT/'tests/page_sums.c','-o',d+'/t'],check=True,capture_output=True)
            r=subprocess.run([d+'/t'],capture_output=True,text=True,timeout=60)
        self.assertEqual(r.returncode,0,r.stdout);self.assertIn('all right',r.stdout)

class FrozenView(unittest.TestCase):
    """A program file is taken as a view that keeps its bytes, not as a copy (hao/generated_code.py): it must not change with the file."""
    def test_frozen_view(self):
        with tempfile.TemporaryDirectory() as d:
            subprocess.run([Path.home()/'xnu86-kit/gpu-build/bin/mac-clang','-O1','-w','-isysroot',str(Path.home()/'w/dvm/toolchains/sdks/MacOSX26.1.sdk'),'-mmacosx-version-min=26.0','-o',f'{d}/v','tests/frozen_view.c'],check=True)
            self.assertEqual(subprocess.run([f'{d}/v'],capture_output=True,text=True,timeout=60).stdout,'ok\n')
