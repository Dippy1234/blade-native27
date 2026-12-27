#!/usr/bin/env python3
"""Which instructions in the ARM programs on this Mac our translator does not know. arm_unknown.py CHECKER FILE...   CHECKER: build/compare/NAME (reads words, says which are unknown)"""
import collections,re,struct,subprocess,sys
def text(f):
    b=open(f,'rb').read();s=0
    if b[:4]==b'\xca\xfe\xba\xbe':
        for i in range(min(8,struct.unpack('>I',b[4:8])[0])):
            c,_,o,n,_=struct.unpack('>5I',b[8+20*i:28+20*i])
            if c==0x0100000c:s=o;break
        else:return
    if b[s:s+4]!=b'\xcf\xfa\xed\xfe' or struct.unpack_from('<I',b,s+4)[0]!=0x0100000c:return
    at=s+32
    for _ in range(struct.unpack_from('<I',b,s+16)[0]):
        cmd,size=struct.unpack_from('<2I',b,at)
        if cmd==0x19:
            for j in range(struct.unpack_from('<I',b,at+64)[0]):
                q=at+72+80*j
                if b[q:q+16].rstrip(b'\0')==b'__text':
                    n,o=struct.unpack_from('<QI',b,q+40);yield b[s+o:s+o+n]
        at+=size
all_=collections.defaultdict(collections.Counter)
for f in sys.argv[2:]:
    words=collections.Counter()
    for t in text(f):words.update(struct.unpack(f'<{len(t)//4}I',t[:len(t)//4*4]))
    name=f.split('/')[-1]
    for w,n in words.items():all_[w][name]+=n
said=subprocess.run([sys.argv[1],'--words'],input=b''.join(struct.pack('<I',w) for w in all_),capture_output=True).stdout
bad=[struct.unpack_from('<I',said,i)[0] for i in range(0,len(said),4)];print(len(all_),'different instructions,',len(bad),'unknown to us')
d=subprocess.run(['llvm-mc','-disassemble','-triple=arm64-apple-macos','-mattr=+all'],input='\n'.join(' '.join(f'0x{x:02x}' for x in struct.pack('<I',w)) for w in bad),capture_output=True,text=True)
# one by one lines: a word that is no instruction gives none
group=collections.defaultdict(lambda:[0,collections.Counter(),0])
ok=subprocess.run(['llvm-mc','-disassemble','-triple=arm64-apple-macos','-mattr=+all','-show-encoding'],input='\n'.join(' '.join(f'0x{x:02x}' for x in struct.pack('<I',w)) for w in bad),capture_output=True,text=True).stdout
text_={}
for l in ok.splitlines():
    m=re.search(r'^\s*(\S+)(.*?)// encoding: \[(.*?)\]',l) or re.search(r'^\s*(\S+)(.*?); encoding: \[(.*?)\]',l)
    if m:text_[struct.unpack('<I',bytes(int(x,16) for x in m[3].split(',')))[0]]=(m[1],m[2].strip())
none=collections.Counter()
for w in bad:
    if w not in text_:none.update(all_[w]);continue
    g=group[text_[w][0]];g[0]+=sum(all_[w].values());g[1].update(all_[w]);g[2]=f'{w:08x} {text_[w][0]} {text_[w][1]}'
for k,(n,files,ex) in sorted(group.items(),key=lambda t:-t[1][0]):print(f'{n:7d} {k:10s} {ex[:60]:60s} {files.most_common(3)}')
print('no instruction at all (data between the code):',sum(none.values()),none.most_common(3))
