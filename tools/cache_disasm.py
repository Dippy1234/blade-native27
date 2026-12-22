"""Disassembles functions of one library in macOS's x86_64 shared cache, with names for calls and strings. Reads only.
cache_disasm.py CACHE LIBRARY-SUFFIX SYMBOL..."""
import re,struct,subprocess,sys,tempfile
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import cache_symbols
C=cache_symbols.Cache(Path(sys.argv[1]));va=next(v for v,n in C.images if n.endswith(sys.argv[2]))
sy=[(v,C.read(s,400).split(b'\0')[0].decode(errors='replace')) for v,s in C.symbols(va)];names=[n for _,n in sy]
def target(a):
    n=C.name(a)
    if not n.startswith('?') and '+0x0' in n:return n
    b=C.read(a,6)
    if b[:2]==b'\xff\x25':
        slot=a+6+struct.unpack('<i',b[2:])[0];p=struct.unpack('<Q',C.read(slot,8))[0]
        for q in (p,p&((1<<47)-1),(p&0xffffffff)+C.maps[0][0],(p&0x3ffffffff)+C.maps[0][0]):
            try:
                m=C.name(q)
                if '+0x0' in m:return 'stub '+m
            except Exception:pass
        return f'stub {p:#x}'
    return n
for want in sys.argv[3:]:
    i=names.index(want);v=sy[i][0];e=next(x for x,_ in sy[i+1:] if x>v);code=C.read(v,min(e-v,4000));print('#####',want,hex(v),e-v)
    with tempfile.TemporaryDirectory() as t:
        Path(t+'/f.s').write_text('.text\n'+'\n'.join('.byte '+','.join(map(str,code[k:k+16])) for k in range(0,len(code),16)))
        subprocess.run(['clang','-target','x86_64-apple-macos','-c',t+'/f.s','-o',t+'/f.o'],check=True)
        out=subprocess.run(['llvm-objdump','-d','--no-show-raw-insn',t+'/f.o'],capture_output=True,text=True).stdout
    for l in out.split('\n'):
        if not re.match(r'\s*[0-9a-f]+:',l):continue
        s='';m=re.search(r'## 0x([0-9a-f]+)',l);k=re.search(r'(?:callq|jmp)\s+(-?)0x([0-9a-f]+)',l)
        try:
            if m and 'lea' in l:s=repr(C.read(v+int(m[1],16),60).split(b'\0')[0])
            elif k:
                a=(v+int(k[2],16))&(2**64-1)
                if not v<=a<e:s=target(a)
        except Exception as x:s='?'
        print(re.sub(r'\s+',' ',l.split('##')[0])[:70],'  ',s[:110])
