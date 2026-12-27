"""Writes tests/arm_lanes.c's table: every instruction of hao/lanes.inc in several forms."""
v=[]
def a(s):v.append(s)
for u in 'su':
    for o in ('mull','mlal','mlsl'):
        for h,ix in (('',0),('',3),('2',7),('2',4)):
            a(f'{u}{o}{h} v0.4s, v1.{"8h" if h else "4h"}, v2.h[{ix}]')
        for h,ix in (('',0),('2',3),('',1)):
            a(f'{u}{o}{h} v0.2d, v1.{"4s" if h else "2s"}, v2.s[{ix}]')
    for o in ('maxp','minp'):
        for l in ('8b','16b','4h','8h','2s','4s'):a(f'{u}{o} v0.{l}, v1.{l}, v2.{l}')
    for l in ('8b','16b','4h','8h','2s','4s','2d'):a(f'{u}shl v0.{l}, v1.{l}, v3.{l}')
    for l in ('2s','4s'):a(f'{u}rshl v0.{l}, v1.{l}, v3.{l}')
    for r in ('w9','x9'):
        for f in 'sd':
            for n in (1,16,32)+((33,64) if r=='x9' else ()):a(f'{u}cvtf {f}0, {r}, #{n}')
    for l in ('2s','4s'):
        for n in (1,8,31,32):a(f'{u}cvtf v0.{l}, v1.{l}, #{n}')
for o in ('fmax','fmin','fmaxnm','fminnm'):a(f'{o} v0.2d, v4.2d, v5.2d')
for o in ('facgt','facge','fcmgt','fcmge'):
    for l,x in (('2s',6),('4s',6),('2d',4)):a(f'{o} v0.{l}, v{x}.{l}, v{x+1}.{l}')
a('fnmul d0, d4, d5');a('fnmul s0, s6, s7');a('fmul d0, d4, d5')
for s,r in (('b','w10'),('h','w10'),('w','w10'),('x','x10')):a(f'crc32{s} w11, w9, {r}')
a('crc32x w11, wzr, x10');a('crc32w w11, w9, wzr')
for k in (2,3,4):
    regs=lambda t:'{'+', '.join(f'v{16+r}.{t}' for r in range(k))+'}'
    for t,ix in (('b',(0,5,15)),('h',(0,7)),('s',(1,3)),('d',(0,1))):
        for x in ix:
            a(f'ld{k} {regs(t)}[{x}], [x12]');a(f'st{k} {regs(t)}[{x}], [x13]')
            a(f'ld{k} {regs(t)}[{x}], [x12], #{k*dict(b=1,h=2,s=4,d=8)[t]}');a(f'st{k} {regs(t)}[{x}], [x13], x14')
    for t in ('8b','16b','4h','8h','2s','4s','2d'):a(f'ld{k}r {regs(t)}, [x12]');a(f'ld{k}r {regs(t)}, [x12], x14')
print('/* made by tests/arm_lanes.py */')
print(f'#define COUNT {len(v)}')
for k,s in enumerate(v):print(f'ONE({k}, "{s}")')
