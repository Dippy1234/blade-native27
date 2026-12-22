import struct,sys
from pathlib import Path
A=Path(sys.argv[1]);n=0
for f in Path(sys.argv[2]).glob('*.stub'):
    m=f.read_bytes();at=32;u=b'';t=None
    if m[:4]!=b'\xcf\xfa\xed\xfe':continue
    for _ in range(struct.unpack_from('<I',m,16)[0]):
        k,l=struct.unpack_from('<II',m,at)
        if k==0x1b:u=m[at+8:at+24]
        if k==0x19 and m[at+8:at+24].rstrip(b'\0')==b'__TEXT':t=struct.unpack_from('<QQQQ',m,at+24)
        at+=l
    if not u or not t:continue
    h=u.hex().upper();o=A/h[:2]/h[2:];o.parent.mkdir(exist_ok=True);b=m[t[2]:t[2]+t[3]]
    o.write_bytes(struct.pack('<IIIIII',0x66778899,2,1,1,0,len(b))+b+b'/'+f.stem.encode()+b'\0');n+=1
print('tables',n)
