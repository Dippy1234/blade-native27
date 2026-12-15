import struct,sys,pathlib
def verify(data):
    def val(p,fmt='H'):
        if p+struct.calcsize('<'+fmt)>len(data):raise ValueError('short header')
        return struct.unpack_from('<'+fmt,data,p)[0]
    p=val(60,'I')
    o=p+24
    n=val(p+6)
    s=o+val(p+20)
    if (data[:2]!=b'MZ' or p<64 or data[p:p+4]!=b'PE\0\0' or val(p+4)!=0x8664
        or val(o)!=0x20b or val(o+68)!=10 or s<o+112 or not 1<=n<=96 or s+40*n>len(data)):
        raise ValueError('expected PE32+ AMD64 EFI application')
    executable=False
    for i in range(n):
        pos=s+40*i
        va,size,raw=struct.unpack_from('<III',data,pos+12)
        if raw+size>len(data):raise ValueError('truncated section')
        if va<=val(o+16,'I')<va+size and val(pos+36,'I')&0x20000000:executable=True
    if not executable:raise ValueError('invalid entry')
if __name__=='__main__':
    verify(pathlib.Path(sys.argv[1]).read_bytes())
    print('PE32+ AMD64 EFI application')
