"""hao lists /usr/lib/hao/if before it uses a definition; a folder that cannot be listed switches every definition off without a word."""
import re,subprocess,tempfile,unittest
from pathlib import Path
import translator_files as T
ROOT=Path(__file__).resolve().parents[1];CXX=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang++'
@unittest.skipUnless(CXX.exists(),'no compiler for macOS programs')
class List(unittest.TestCase):
    def test_folders(self):
        names=['%032x'%i for i in range(1897)]+['swift.thunks','thunks.thunks','x'*255]
        files=[(f'usr/lib/hao/if/{n}',0o644,b'x') for n in names]+[('usr/lib/hao/libhao.dylib',0o755,b'y'),('usr/lib/hao/iffy',0o644,b'z'),('usr/lib/dyld',0o755,b'd')]
        files+=[(f,0o755,None) for f in ('usr/lib/hao','usr/lib/hao/if','usr/lib/hao/aot')]
        source=(ROOT/'rootprobe/translator.c').read_text()
        body=re.search(r'static int\nblade_tr_op_readdir\(.*?\n}\n',source,re.S).group(0)
        self.assertIn('OP(readdir, blade_tr_op_readdir)',source)
        with tempfile.TemporaryDirectory() as t:
            t=Path(t);(t/'pack').write_bytes(T.pack(files,[]));(t/'listing.inc').write_text(body)
            subprocess.run([CXX,'-std=gnu++17','-O1','-g','-fsanitize=undefined','-fsanitize-trap=undefined',f'-DLISTING="{t/"listing.inc"}"',ROOT/'tests/translator_list.cpp','-o',t/'run'],check=True)
            r=subprocess.run([t/'run',t/'pack','usr/lib/hao/if',str(len(names)),'usr/lib/hao','4','usr/lib/hao/aot','0'],capture_output=True,text=True)
            self.assertEqual((r.returncode,r.stdout),(0,'ok\n'),r.stdout)
if __name__=='__main__':unittest.main()
