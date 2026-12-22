"""The arithmetic of rootprobe/sse: one small routine per instruction of sse_ops.def, on registers only (from hao's sse_codegen.py, MIT).
A program's own bytes are never run in the kernel."""
import re
from pathlib import Path

def operations():
    text=Path('rootprobe/sse/sse_ops.def').read_text()
    return [(n,*(int(v,0) for v in a.split(','))) for n,a in re.findall(r'^SSE_OP\((\w+), (.*)\)$',text,re.M)]

def assembly(kernel):
    """blade_sse_execute(thunk, struct sse_work *): the kernel keeps the processor's vector registers as they were."""
    k=lambda *l:list(l) if kernel else []
    lines=['.text','.globl _blade_sse_execute','_blade_sse_execute:','pushq %rbp','movq %rsp, %rbp','andq $-16, %rsp','subq $512, %rsp',
        *k('movq %cr0, %r11','clts'),'fxsave64 (%rsp)','ldmxcsr 48(%rsi)','movdqu 32(%rsi), %xmm0','movdqu (%rsi), %xmm1','movdqu 16(%rsi), %xmm2',
        'callq *%rdi','movdqu %xmm1, (%rsi)','stmxcsr 48(%rsi)','fxrstor64 (%rsp)',*k('movq %r11, %cr0'),'movq %rbp, %rsp','popq %rbp','retq']
    for name,prefix,map_,op,imm,kind in operations():
        lines+=['.p2align 4',f'L_sse_{name}:']
        for value in range(256 if imm else 1):
            code=[] if kind else [0x66]*bool(prefix)+[0x0f]+[map_]*bool(map_)+[op,0xca]+[value]*bool(imm)
            lines+=['.byte '+','.join(map(hex,code+[0xc3])),'.p2align 4, 0x90']
    lines+=['.section __DATA,__const','.p2align 3','.globl _blade_sse_table','_blade_sse_table:',*(f'.quad L_sse_{o[0]}' for o in operations())]
    return '\n'.join(lines)+'\n'
