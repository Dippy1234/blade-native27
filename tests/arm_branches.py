"""Writes arm_branches.h: comparisons, conditions, branches, indexed memory and atomics, each as a small function on random values.
Run the program with the fast translation and with HAO_INTERP=1: the two printed sums per form must be the same."""
import random,sys
r=random.Random(27);C='eq ne cs cc mi pl vs vc hi ls ge lt gt le'.split();F=[]
def f(name,*lines):F.append((name,list(lines)))
for w in 'wx':
    for k,c in enumerate(C):
        for cmp in (f'cmp {w}0,#0',f'cmp {w}0,#{r.choice([1,7,4095])}',f'cmp {w}0,#1,lsl #12',f'cmp {w}0,{w}1',f'cmp {w}0,{w}1,{r.choice(["lsl","lsr","asr"])} #{r.randrange(1,31)}',f'cmn {w}0,{w}1',f'cmn {w}0,#5',f'tst {w}0,{w}1',f'cmp {w}0,{w}zr'):
            f('cset '+cmp+' '+c,cmp,f'cset {w}2,{c}',f'csetm {w}3,{c}',f'cinc {w}4,{w}1,{c}',f'csel {w}5,{w}0,{w}1,{c}',f'cset w0,{c}','mrs x6,nzcv')
            f('b '+cmp+' '+c,cmp,'mov x2,#1',f'b.{c} 1f','mov x2,#2','add x3,x3,x1','1: mrs x6,nzcv')
    for op in ('cbz','cbnz'):
        f(op+w,'cmp x1,x0',f'{op} {w}0,1f','mov x2,#9','1: mrs x6,nzcv')
        f(op+w+'zr','cmp x1,x0',f'{op} {w}zr,1f','mov x2,#9','1: mrs x6,nzcv')
        for op2 in ('cbz','cbnz','tbz','tbnz'):
            for rr in (0,1):
                a=f'{op2} {w}{rr},'+(f'#{r.choice([0,1,7,8,15,30,31])},' if op2[0]=='t' else '')
                f(f'pair {op}{w} {a} same',f'cmp x0,x1',f'{op} {w}0,1f',a+'1f','mov x2,#3','1: mrs x6,nzcv')
                f(f'pair {op}{w} {a} over',f'add {w}3,{w}0,{w}1',f'{op} {w}3,2f',a+'1f','2: mov x2,#3','1: mrs x6,nzcv')
for b in range(64):
    for op in ('tbz','tbnz'):
        f(f'{op}{b}','cmp x0,x1',f'{op} x0,#{b},1f','mov x2,#9','1: mrs x6,nzcv')
        f(f'{op}{b} kept','add x3,x0,x1',f'{op} x3,#{b},1f','eor x2,x3,x0','1: mrs x6,nzcv')
f('tbz zr','tbz xzr,#5,1f','mov x2,#9','1: nop');f('tbnz zr','tbnz wzr,#5,1f','mov x2,#9','1: nop')
for ins,reg,s in (('ldr','x',3),('ldr','w',2),('ldrh','w',1),('ldrb','w',0),('ldrsw','x',2),('ldrsh','x',1),('ldrsb','w',0),('ldr','q',4),('ldr','d',3),('ldr','s',2)):
    for ext in (['']+[f'lsl #{s}']*(s>0)+['sxtw','uxtw']+[f'sxtw #{s}',f'uxtw #{s}']*(s>0)+['sxtx']):
        i='w1' if 'tw' in ext else 'x1'
        out=f'{reg}2' if reg in 'xw' else f'{reg}0'
        tail=['mov x2,v0.d[0]','mov x3,v0.d[1]'] if reg not in 'xw' else []
        for warm in ([],['add x3,x1,x1'],['mov w1,w1']):
            f(f'{ins} {reg} [{ext}] {len(warm)}{warm and warm[0]}',*(['and x1,x1,#15'] if 'sxt' not in ext else ['and x1,x1,#15','sub x1,x1,#8'] if warm!=['mov w1,w1'] else ['and x1,x1,#15']),'cmp x0,x1',*warm,f'{ins} {out},[x7,{i}'+(f',{ext}' if ext else '')+']',*tail,'mrs x6,nzcv')
        if ins=='ldr':f(f'str {reg} [{ext}]','and x1,x1,#15','fmov d0,x0','mov v0.d[1],x0',f'str {out.replace("2","0")},[x7,{i}'+(f',{ext}' if ext else '')+']','ldp x2,x3,[x7]','ldp x4,x5,[x7,#64]')
for a in ('add','clr','eor','set'):
    for o in ('','l'):
        for w in 'wx':
            f(f'st{a}{o}{w}','cmp x0,x1',f'st{a}{o} {w}0,[x7]','ldr x2,[x7]','mrs x6,nzcv')
            f(f'st{a}{o}{w}zr','cmp x0,x1',f'st{a}{o} {w}zr,[x7]','ldr x2,[x7]','mrs x6,nzcv')
            f(f'ld{a}{o}{w}','cmp x0,x1',f'ld{a}{o} {w}0,{w}3,[x7]','ldr x2,[x7]','mrs x6,nzcv')
        f(f'st{a}{o}b','cmp x0,x1',f'st{a}{o}b w0,[x7]','add x4,x7,#8',f'st{a}{o}h w1,[x4]','mov x4,#0','ldp x2,x3,[x7]','mrs x6,nzcv')
print('#define FORMS',len(F))
for k,(n,l) in enumerate(F):print(f'__attribute__((naked,noinline)) static void f{k}(void){{__asm__("ldp x0,x1,[x8]\\n mov x2,#0\\n mov x3,#0\\n mov x4,#0\\n mov x5,#0\\n mov x6,#0\\n'+'\\n '.join(x.replace('"','') for x in l)+'\\n stp x0,x1,[x8]\\n stp x2,x3,[x8,#16]\\n stp x4,x5,[x8,#32]\\n str x6,[x8,#48]\\n ret");}')
print('static const struct{const char*n;void(*f)(void);}T[]={'+','.join('{"%s",f%d}'%(n,k) for k,(n,_) in enumerate(F))+'};')
