"""When does ARM code take x8, the address its result goes to? (a64_x8_live_in in hao's a64_regs.c, our rules in hao/generated_code.py)
Vector and number instructions against LLVM: which of them name x8, read or written. Then whole beginnings of functions."""
import random,re,subprocess,sys,ctypes,os
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))));import tempfile
R='build/hao-jit/runtime';tmp=tempfile.mkdtemp();so=tmp+'/x8.dylib'
open(tmp+'/x8.c','w').write('#include "%s/src/translate/a64_regs.c"\nint eff(uint32_t i){int64_t o;int e=effect(i,&o);return e&R?1:e&W?2:e&STOP?4:0;}\nstatic uint32_t*C;static uint64_t N;static bool ft(void*c,uint64_t p,uint32_t*i){if(p/4>=N)return false;*i=C[p/4];return true;}\nint live(uint32_t*c,int n){C=c;N=n;return a64_x8_live_in(ft,0,0,64);}\n'%os.path.abspath(R))
subprocess.run(['mac-clang','-isysroot',os.path.expanduser('~/w/dvm/toolchains/sdks/MacOSX26.1.sdk'),'-w','-O1','-dynamiclib','-I'+R+'/include','-I'+R+'/src','-I'+R+'/src/translate',tmp+'/x8.c','-o',so],check=True)
L=ctypes.CDLL(so);random.seed(5);w=[]
for k in range(100000):
    i=random.getrandbits(32)&~(7<<25)|(7<<25)
    if k&1:i=i&~0x1f|8
    if k&2:i=i&~(0x1f<<5)|(8<<5)
    if k%5==0:i=i&~0xfc00
    w.append(i)
t=subprocess.run(['llvm-mc','--disassemble','-triple=arm64-apple-macos','-mattr=+all'],input='\n'.join(' '.join('0x%02x'%(i>>s&255) for s in(0,8,16,24)) for i in w),capture_output=True,text=True)
bad={int(m) for m in re.findall(r'<stdin>:(\d+):\d+: warning: invalid',t.stderr)};lines=[l for l in t.stdout.splitlines() if l.startswith('\t') and not l.strip().startswith('.')];good=[i for n,i in enumerate(w,1) if n not in bad]
print(len(good),'valid',len(lines),'lines');assert len(good)==len(lines)
wrong=n8=0
for i,l in zip(good,lines):
    a=l.strip().split('\t');ops=re.split(r',\s*',a[1]) if len(a)>1 else [];n=[bool(re.fullmatch(r'\[?[wx]8\]?',o)) for o in ops];want=0
    if any(n[1:]):want=1
    elif n and n[0]:want=2
    n8+=want>0
    if L.eff(i)!=want:
        wrong+=1
        if wrong<12:print(hex(i),l.strip(),'want',want,'got',L.eff(i))
print(n8,'name x8;',wrong,'wrong')

def code(s):
    o=subprocess.run(['llvm-mc','-triple=arm64-apple-macos','-mattr=+all','-show-encoding'],input=s,capture_output=True,text=True).stdout
    return [int.from_bytes(bytes(int(x,16) for x in m.split(',')),'little') for m in re.findall(r'encoding: \[([^\]]*)\]',o)]
P='pacibsp\nsub sp, sp, #112\nstp d9, d8, [sp, #48]\n'
for name,want,s in(('number kept in v8',1,P+'mov.16b v8, v0\nmov x20, x0\nmov x19, x8\nret'),('comparison with zero',1,P+'fcmp d0, #0.0\nmov x19, x8\nret'),
    ('x8 written from a number',0,P+'fmov x8, d0\nmov x19, x8\nret'),('x8 written from a vector',0,P+'umov.d x8, v0[0]\nmov x19, x8\nret'),
    ('shared beginning',1,'pacibsp\nbl #12\nmov x19, x8\nret\nstp x20, x19, [sp, #-16]!\nret'),('shared beginning that writes x8',0,'pacibsp\nbl #12\nmov x19, x8\nret\nmov x8, #1\nret'),
    ('takes nothing',0,'pacibsp\nmov x0, #0\nret')):
    c=code(s);got=L.live((ctypes.c_uint32*len(c))(*c),len(c));wrong+=got!=want;print(name,'right' if got==want else 'WRONG')
sys.exit(1 if wrong else 0)
