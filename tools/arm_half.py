#!/usr/bin/env python3
"""A private copy of a universal app with only its ARM half, to try it like a download for ARM Macs. arm_half.py APP OUTFOLDER   The app itself is not touched."""
import os,struct,subprocess,sys
app,out=sys.argv[1].rstrip('/'),sys.argv[2];new=os.path.join(out,os.path.basename(app)[:-4]+' ARM.app');os.makedirs(out,exist_ok=True)
if os.path.exists(new):raise SystemExit('there is a copy already: '+new)
subprocess.run(['cp','-cR',app,new],check=True);n=other=0
for d,_,fs in os.walk(new):
    for f in fs:
        p=os.path.join(d,f)
        if os.path.islink(p) or os.path.getsize(p)<4096:continue
        with open(p,'rb') as h:
            m=h.read(8)
            if m[:4] not in(b'\xca\xfe\xba\xbe',b'\xca\xfe\xba\xbf'):
                if m==b'\xcf\xfa\xed\xfe\x07\0\0\x01':other+=1
                continue
            c=struct.unpack('>I',m[4:])[0]
            if c>8:continue
            z=20 if m[3]==0xbe else 32;t=h.read(z*c);best=None
            for i in range(c):
                a=struct.unpack_from('>5I' if z==20 else '>2I2QI',t,z*i)
                if a[0]==0x0100000c:best=a[2:4]
            if not best:other+=1;continue
            h.seek(best[0]);b=h.read(best[1])
        mode=os.stat(p).st_mode;os.chmod(p,mode|0o200);os.remove(p)
        with open(p,'wb') as h:h.write(b)
        os.chmod(p,mode);n+=1
print(new,n,'files made ARM only,',other,'Intel only')
