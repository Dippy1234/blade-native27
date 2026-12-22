"""The definitions added for 27.3.1 (tools/more_definitions.py): an ARM program, translated, calls an Intel library that prints what it gets."""
import os,subprocess,sys,tempfile,unittest
from pathlib import Path
import more_definitions as M
sys.path.insert(0,'build/hao-tools/hao/runtime/tools')
import hao_fat
CC=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang';ARM=Path.home()/'.local/blade-toolchain/bin/clang';SDK=Path.home()/'w/dvm/toolchains/sdks/MacOSX26.1.sdk';RUN=Path('build/ready-26C91/run').resolve()
WANT='''copy 1 1 12034 2.5 3.25 4.75 0x1234
turn 12034 2.50 4.75 | 10 20 30 40 | 3.5 | 100 200
turned 1 11 21 31 41 7
top 1 2 3 4
meets 1 0 | 5 6 7 8 | 1.5
meets 1 0 | 5 6 7 8 | 0.5
met 1 0
'''
@unittest.skipUnless(CC.exists() and ARM.exists() and SDK.exists() and (RUN/'libhao.dylib').exists() and Path('/usr/lib/hao').exists(),'needs the compilers and hao')
class More(unittest.TestCase):
    def test_calls(self):
        with tempfile.TemporaryDirectory() as t:
            t=Path(t).resolve();run=lambda *a,**k:subprocess.run(list(map(str,a)),check=True,capture_output=True,text=True,**k)
            run(CC,'-DECHO','-dynamiclib','-O1','tests/more_definitions.c','-o',t/'echo.dylib');run(CC,'-std=gnu17','-O1','tests/translator_make.c','-o',t/'mk')
            run(ARM,'-target','arm64-apple-macos14','-isysroot',SDK,'-fuse-ld=lld','-O1','tests/more_definitions.c','-o',t/'arm');run(t/'mk',t/'arm',t/'slice')
            (t/'program').write_bytes(hao_fat.combine((t/'arm').read_bytes(),(t/'slice').read_bytes()));(t/'program').chmod(0o755)
            uuid=M.U.macho_uuid(t/'echo.dylib');(t/'if').mkdir(mode=0o755)
            data=M.U.build(uuid,{n:M.record(e) for lines in M.MORE.values() for n,e in lines.items()});(t/'if'/uuid).write_bytes(data)
            r=subprocess.run([t/'program',t/'echo.dylib'],env={'DYLD_LIBRARY_PATH':str(RUN),'HAO_IF_DIR':str(t/'if'),'PATH':'/usr/bin'},capture_output=True,text=True)
            self.assertEqual(r.stdout,WANT,r.stderr[:1500])
if __name__=='__main__':unittest.main()
