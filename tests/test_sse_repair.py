"""The kernel's repair of SSE instructions on addresses that are no multiple of 16 (rootprobe/sse): against the chip, and what it must refuse."""
import subprocess,tempfile,unittest
from pathlib import Path
import sse_thunks
CLANG=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'
REFUSE='''movupd 0x328(%r14), %xmm2;movsd 8(%rax), %xmm0;addsd 8(%rax), %xmm0;movq 8(%rax), %xmm0;vmovapd 8(%rax), %xmm0;movapd 8(%rip), %xmm0
movapd %fs:8(%rax), %xmm0;movapd 8(%rsp), %xmm0;movapd 8(%rax,%rax,1), %xmm0;movapd %xmm1, %xmm0;pmovzxbw 8(%rax), %xmm0;ptest 8(%rax), %xmm0
pcmpistri $0, 8(%rcx), %xmm0;paddd 8(%rax), %mm0;cli;mov %cr0, %rax;int3'''.replace('\n',';').split(';')

def probes():
    """Each supported instruction as raw bytes "op (%rdi), %xmm3", once as a routine and once bare."""
    text=['.text'];rows=[]
    for name,prefix,map_,op,imm,kind in sse_thunks.operations():
        if kind==2 or name.startswith('movnt'):continue
        for v in ([0,1,0x1b,0x4e,0x7f,0xe4,0xff] if imm else [0]):
            if name.startswith('cmpp'):v&=7
            code=[0x66]*bool(prefix)+[0x0f]+[map_]*bool(map_)+[op,0x1f]+[v]*bool(imm);b='.byte '+','.join(map(hex,code));n=len(rows)
            text+=[f'L_run{n}:','ldmxcsr 32(%rsi)','movdqu (%rsi), %xmm0','movdqu 16(%rsi), %xmm3',b,'movdqu %xmm3, 16(%rsi)','stmxcsr 32(%rsi)','pushq $0x1f80','ldmxcsr (%rsp)','popq %rax','retq',f'L_code{n}:',b,'nop']
            rows.append((name,n,len(code)))
    text+=['.cstring',*(f'L_name{n}: .asciz "{a}"' for a,n,_ in rows),'.section __DATA,__const','.p2align 3','.globl _probes','_probes:']
    text+=[f'.quad L_name{n}, L_run{n}, L_code{n}, {l}' for _,n,l in rows]+['.globl _probe_count','_probe_count:',f'.long {len(rows)}']
    return '\n'.join(text)+'\n'

@unittest.skipUnless(CLANG.exists(),'no compiler for macOS programs')
class Repair(unittest.TestCase):
    def test_against_the_chip(self):
        with tempfile.TemporaryDirectory() as d:
            d=Path(d);(d/'t.s').write_text(sse_thunks.assembly(False));(d/'p.s').write_text(probes())
            subprocess.run([CLANG,'-O1','-Wall','tests/sse_repair.c',d/'t.s',d/'p.s','-o',d/'t'],check=True)
            r=subprocess.run([d/'t'],capture_output=True,text=True);print(r.stdout.strip());self.assertEqual(r.returncode,0,r.stdout+str(r.returncode))
            self.assertTrue(r.stdout.startswith('PASS'))
    def test_refused(self):
        with tempfile.TemporaryDirectory() as d:
            d=Path(d);(d/'r.s').write_text('.text\n'+''.join(f'.p2align 4,0x90\n{i}\n' for i in REFUSE)+'.p2align 4,0x90\n')
            (d/'r.c').write_text('#include <stdio.h>\n#include "%s"\nint main(int c,char**v){FILE*f=fopen(v[1],"rb");unsigned char b[16];int n=0,bad=0;struct sse_align_insn d;while(fread(b,1,16,f)==16){n++;if(sse_align_decode(b,15,&d)){bad++;printf("%%d ",n);}}printf("%%d %%d\\n",n,bad);}'%Path('rootprobe/sse/sse_align.h').resolve())
            subprocess.run(['clang','--target=x86_64-apple-macos26','-c',d/'r.s','-o',d/'r.o'],check=True)
            subprocess.run(['llvm-objcopy',f'--dump-section=__TEXT,__text={d}/r.bin',d/'r.o',d/'r2.o'],check=True)
            subprocess.run([CLANG,d/'r.c','-o',d/'r'],check=True)
            self.assertEqual(subprocess.check_output([d/'r',d/'r.bin'],text=True).split(),[str(len(REFUSE)),'0'])
if __name__=='__main__':unittest.main()
