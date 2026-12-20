# fixnulls.py DYLIB: lld makes a pointer to a symbol that is absolute 0 a rebased one: the library's own start at run time, where NULL is meant
# (Vulkan functions the driver lacks). Takes those pointers out of the chains of fixups, so that they stay 0, and renews the ad hoc signature's page hashes.
import sys,struct,hashlib
p=sys.argv[1]; b=bytearray(open(p,'rb').read()); u=lambda f,o: struct.unpack_from('<'+f,b,o)
assert u('I',0)[0]==0xfeedfacf
n=u('I',16)[0]; o=32; segs=[]; fix=sig=None
for _ in range(n):
    c,s=u('II',o)
    if c==0x19: segs.append(u('QQQQ',o+24))            # vmaddr, vmsize, fileoff, filesize
    if c==0x80000034: fix=u('II',o+8)
    if c==0x1d: sig=u('II',o+8)
    o+=s
assert fix and sig
starts=fix[0]+u('I',fix[0]+4)[0]; out=kept=0
for i in range(u('I',starts)[0]):
    so=u('I',starts+4+4*i)[0]
    if not so: continue
    h=starts+so; _,psz,fmt,segoff,_,pages=u('IHHQIH',h); assert fmt in (2,6),fmt
    base=segs[i][2]
    for pg in range(pages):
        at=h+22+2*pg; st=u('H',at)[0]
        if st==0xffff: continue
        assert not st&0x8000
        chain=[]; x=st
        while True:
            v=u('Q',base+pg*psz+x)[0]; chain.append((x,v)); nx=(v>>51)&0xfff
            if not nx: break
            x+=nx*4
        keep=[(x,v) for x,v in chain if v>>63 or v&0xfffffffff or (v>>36)&0xff]
        for x,v in chain:
            if (x,v) not in keep: struct.pack_into('<Q',b,base+pg*psz+x,0); out+=1
        for k,(x,v) in enumerate(keep):
            d=(keep[k+1][0]-x)//4 if k+1<len(keep) else 0; assert d<4096
            struct.pack_into('<Q',b,base+pg*psz+x,v&~(0xfff<<51)|d<<51); kept+=1
        struct.pack_into('<H',b,at,keep[0][0] if keep else 0xffff)
s=sig[0]; B=lambda f,o: struct.unpack_from('>'+f,b,o)
assert B('I',s)[0]==0xfade0cc0; cd=None
for i in range(B('I',s+8)[0]):
    t,off=B('II',s+12+8*i)
    if B('I',s+off)[0]==0xfade0c02: cd=s+off
ho,_,_,slots,limit=B('IIIII',cd+16); hs,ht,_,ps=b[cd+36:cd+40]; assert ht==2 and hs==32
for i in range(slots): b[cd+ho+32*i:cd+ho+32*i+32]=hashlib.sha256(b[i<<ps:min(limit,(i+1)<<ps)]).digest()
open(p,'wb').write(b); print(out,'missing functions made NULL,',kept,'other fixups kept')
