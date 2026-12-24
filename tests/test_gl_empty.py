"""metal/gl_empty.h: OpenGL views without a size (Bambu Studio's start). Opens small windows for a moment; Apple's software renderer, no graphics chip work of ours."""
import concurrent.futures as cf,os,platform,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parent.parent;CC=Path.home()/'xnu86-kit/gpu-build/bin'
@unittest.skipUnless(platform.system()=='Darwin' and (CC/'mac-clang').exists() and not os.environ.get('SSH_CONNECTION'),'needs macOS with a desktop')
class Empty(unittest.TestCase):
    def test_all_cases(self):
        with tempfile.TemporaryDirectory() as d:
            env=dict(os.environ,PATH=f"{CC}:{Path.home()/'.local/blade-toolchain/bin'}:{os.environ['PATH']}")
            (Path(d)/'l.mm').write_text(f'#include "{ROOT}/metal/gl_empty.h"\n__attribute__((constructor)) static void go(void){{bladeGLStart();}}\n')
            subprocess.run(['mac-clang++','-arch','x86_64','-w','-std=c++17','-fobjc-arc','-dynamiclib',d+'/l.mm','-framework','Foundation','-framework','AppKit','-framework','CoreGraphics','-o',d+'/l.dylib'],check=True,env=env)
            subprocess.run(['mac-clang','-arch','x86_64','-fobjc-arc','-w','-O1',str(ROOT/'tests/gl_empty.m'),'-framework','AppKit','-framework','OpenGL','-o',d+'/gl'],check=True,env=env)
            def one(k):return k,subprocess.run([d+'/gl',str(k)],env=dict(env,DYLD_INSERT_LIBRARIES=d+'/l.dylib'),capture_output=True,text=True,timeout=30)
            with cf.ThreadPoolExecutor(3) as pool:
                for k,r in pool.map(one,range(14)):
                    with self.subTest(case=k):
                        self.assertEqual(r.returncode,0,r.stderr[-300:]);self.assertIn(' fine',r.stdout)
                        if k!=1:self.assertIn('dot 255,128,0',r.stdout)      # 1 stays without a size: nothing to draw into
