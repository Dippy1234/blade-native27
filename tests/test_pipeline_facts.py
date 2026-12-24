"""metal/pipeline_facts.h (what a pipeline's shaders take) against LLVM's own reader, on Frostpunk's shaders."""
import re,subprocess,tempfile,unittest
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
R=Path(__file__).resolve().parents[1];G=Path('/Applications/Frostpunk.app/Contents/Resources/MetalCompiled');CC=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang++'
DIS=next((p for p in (Path.home()/'.local/blade-toolchain/bin/llvm-dis',Path.home()/'xnu86-kit/gpu-build/bin/llvm-dis') if p.exists()),None)
def seen(p):
    w=set()
    for v in re.findall(r'^!\d+ = (?:distinct )?!\{(.*)\}$',subprocess.run([DIS,'-o','-',p],capture_output=True,text=True,check=True).stdout,re.M):
        k=re.search(r'!"air\.(buffer|texture|sampler)"',v);l=re.search(r'!"air\.location_index", i32 (\d+)',v);a=re.search(r'!"air\.arg_name", !"([^"]*)"',v)
        if k and l and a:w.add((k[1],l[1],'0' if 'air.arg_unused' in v else '1',a[1]))
    return w
@unittest.skipUnless(G.is_dir() and CC.exists() and DIS,'no game, no compiler or no llvm-dis')
class PipelineFacts(unittest.TestCase):
    def test_same_as_llvm(self):
        with tempfile.TemporaryDirectory() as d:
            d=Path(d);files=[]
            for f in sorted(G.rglob('*.metallib')):
                b=f.read_bytes();at=b.find(b'\xde\xc0\x17\x0b')
                if at>=0:
                    off,size=(int.from_bytes(b[at+k:at+k+4],'little') for k in (8,12));p=d/f'{len(files)}.bc';p.write_bytes(b[at+off:at+off+size]);files.append(str(p))
            self.assertGreater(len(files),3000)
            subprocess.run([CC,'-std=c++20','-fobjc-arc','-O1','-fsanitize=address,undefined','-w',f'-I{R}/metal',R/'tests/pipeline_facts_all.mm','-framework','Foundation','-framework','Metal','-o',d/'all'],check=True)
            r=subprocess.run([d/'all',*files],capture_output=True,text=True,timeout=100);self.assertEqual((r.returncode,r.stderr[-500:]),(0,''));mine={}
            for l in r.stdout.splitlines():
                self.assertFalse(l.startswith(('OBJECTS','ODD')),l)
                if l.startswith('FILE '):x=l.split();self.assertEqual(x[2],'1');cur=mine.setdefault(x[1],set())
                else:cur.add(tuple(l.split('\t')))
            some=files[::24]
            with ThreadPoolExecutor(4) as e:
                for f,w in zip(some,e.map(seen,some)):self.assertEqual(w,mine[f])
if __name__=='__main__':unittest.main()
