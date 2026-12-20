import subprocess,sys,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import cache_symbols,metal_bundle

@unittest.skipUnless(cache_symbols.BASE.exists() and metal_bundle.SOURCE.exists(),'macOS 27 files are not here')
class PipeState(unittest.TestCase):
    def test_apples_own_check(self):
        text=metal_bundle.changed(metal_bundle.SOURCE/'XnuCpuMetalPlugin.mm',metal_bundle.PLUGIN)
        look=text[text.index('static bool bladeRead('):text.index('static void xcmScreenSend(XcmScreen &s')]
        self.assertEqual(look.count('dispatch_once(&once, ^{'),1)
        look=look.replace('static dispatch_once_t once;','static bool once;').replace('dispatch_once(&once, ^{','if (!once) ([&] { once = true;').replace('    });\n    if (!slide)','    })();\n    if (!slide)')
        with tempfile.TemporaryDirectory() as d:
            d=Path(d);(d/'look.inc').write_text(look)
            driver=metal_bundle.changed(metal_bundle.KEXTS/'XnuCpuMetal/XnuCpuMetal.cpp',metal_bundle.ACCELERATOR)
            at=driver.index('	case 0x711: {');(d/'answer.inc').write_text(driver[at:driver.index('	case 0x925:',at)])
            cache=cache_symbols.Cache();(d/'code').write_bytes(cache.read(0x7ff8078a0000,0x126000))
            (d/'iop').write_bytes(cache.read(0x7ffd115b0000,0x1c000))
            keys=bytearray(cache.read(0x7ffd41bb8000,0x3000))
            for at in range(0x630,0xa00,8):keys[at:at+8]=((int.from_bytes(keys[at:at+8],'little')&0xffffffffff)+0x7ff800000000).to_bytes(8,'little')
            (d/'keys').write_bytes(keys)
            subprocess.run(['g++','-std=c++20','-O2','-fno-omit-frame-pointer','-fcf-protection=none','-w',f'-I{d}','-o',d/'t',ROOT/'tests/pipe_state.cpp','-lpthread'],check=True)
            r=subprocess.run(['setarch','-R',d/'t',d/'code',d/'iop',d/'keys'],capture_output=True,text=True,timeout=60)
            print(r.stdout,end='',file=sys.stderr)
            self.assertEqual(r.returncode,0,r.stdout+r.stderr)
            self.assertNotIn('FAIL',r.stdout)
