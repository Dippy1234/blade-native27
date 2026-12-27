"""The translator's library against tests/translator_locks.c. BLADE_TRANSLATOR: another build's folder."""
import os,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];NEW=Path(os.environ.get('BLADE_TRANSLATOR',ROOT/'build/new-translator')).resolve()
CC=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang';SDK=Path.home()/'w/dvm/toolchains/sdks/MacOSX26.1.sdk'
@unittest.skipUnless(CC.exists() and SDK.exists() and (NEW/'libhao_identity.dylib').exists(),'no compiler or no translator here')
class Locks(unittest.TestCase):
    def test_no_malloc_in_a_lookup_and_open_fault_signals(self):
        with tempfile.TemporaryDirectory(dir=ROOT/'build') as d:
            subprocess.run([CC,'-arch','x86_64','-w','-isysroot',SDK,'-mmacosx-version-min=26.0',ROOT/'tests/translator_locks.c','-o',d+'/t','-L',NEW,'-lhao','-lhao_identity',f'-Wl,-rpath,{NEW}'],check=True,capture_output=True)
            r=subprocess.run([d+'/t'],capture_output=True,text=True,timeout=30)
        self.assertEqual((r.returncode,r.stdout.strip()),(0,'right'),r.stdout+r.stderr[-300:])
