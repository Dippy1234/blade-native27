"""metal/old_copy.h: shaders of old games with an alignment in llvm.memcpy. Needs Frostpunk's own files (never copied into the project); no graphics chip."""
import hashlib,os,re,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parent.parent;KIT=[Path.home()/'xnu86-kit/gpu-build/bin',Path.home()/'.local/blade-toolchain/bin']
GAME=Path('/Applications/Frostpunk.app/Contents/Resources/MetalCompiled')
@unittest.skipUnless(GAME.is_dir() and (KIT[0]/'mac-clang++').exists(),'needs the game and the compiler')
class OldCopy(unittest.TestCase):
    def test_the_game(self):
        env=dict(os.environ,PATH=':'.join(map(str,KIT))+':'+os.environ['PATH'])
        files=[f for f in sorted(GAME.rglob('*.metallib')) if b'llvm.mem' in f.read_bytes()]
        old=[f for f in files if b'memcpy.p0i8.p3i8' in f.read_bytes()]
        self.assertTrue(old)
        with tempfile.TemporaryDirectory() as d:
            subprocess.run(['mac-clang++','-std=c++17','-O1','-w','-x','c++',str(ROOT/'tests/old_copy.cpp'),'-o',d+'/t'],check=True,env=env)
            out=Path(d,'out');out.mkdir()
            said=subprocess.run([d+'/t',out,*files],capture_output=True,text=True,timeout=60,env=env)
            self.assertEqual(said.returncode,0,said.stderr[-300:]);self.assertGreaterEqual(said.stdout.count('changed'),len(old))
            for f in out.iterdir():
                new=f.read_bytes();was=files[int(f.name)-2].read_bytes();self.assertEqual(len(new),len(was))
                at=new.index(b'\xde\xc0\x17\x0b');off,size=(int.from_bytes(new[at+k:at+k+4],'little') for k in (8,12))
                self.assertTrue(any(hashlib.sha256(new[at:at+(off+size+u-1)//u*u]).digest() in new[:at] for u in (1,4,8,16)))
                Path(d,'bc').write_bytes(new[at+off:at+off+size]);r=subprocess.run(['llvm-dis','-o','-',d+'/bc'],capture_output=True,text=True,env=env)
                self.assertEqual(r.returncode,0,r.stderr[:300]);self.assertRegex(r.stdout,r'call void @llvm\.mem\w+\.p0\.p3\.i64\([^\n]*i64 \d+, i1 (false|true)\)')
if __name__=='__main__':unittest.main()
