"""Corrections to hao's finished library (libhao.dylib), made in place: its build number, and so every finished translation (*.aot), stays valid.
translator_fix.py FROM TO

many_arguments: a native Swift function without a definition gets 16 stack words copied. hao reads the call's own layout (swiftcc.c sitepack_scan),
but keeps it only when values are packed. A call with more than 16 plain 8-byte values so got stale words for the rest: ControlCenter's camera module
(MenuBarClient, MBAVModuleProviderSession, 40 stack words, the last 24 of them types) crashed whenever a camera was on. Now the layout is
also kept when there are more than 16 values. Nothing else changes; the new code is in the unused bytes behind the function."""
import hashlib,sys
from pathlib import Path
BEFORE='df60dc718a8fc7da6d872e5c030726af82febf7963dd49f79e65674f34ef1a7c'
EDITS=((0x74532,'31c0e9a2000000','e9ea0000009090'),        # the layout is good: jump behind the function
       (0x74621,'6666666666662e0f1f840000000000','4183fa100f9fc04108c631c0ebac90'))   # cmp $16,%r10d; setg %al; or %al,%r14b; xor %eax,%eax; jmp 0x745db

def signed(data,offsets):
    """The library with the hashes of the changed pages made right again (ad-hoc signature, SHA-256, pages of 4096)."""
    word=lambda o:int.from_bytes(data[o:o+4],'big');little=lambda o:int.from_bytes(data[o:o+4],'little')
    at,left=32,little(16)
    while little(at)!=0x1d:
        at+=little(at+4);left-=1
        if left<=0:raise ValueError('not signed')
    sign=little(at+8)
    if word(sign)!=0xfade0cc0:raise ValueError('unknown signature')
    books=[sign+word(sign+16+8*i) for i in range(word(sign+8)) if word(sign+word(sign+16+8*i))==0xfade0c02]
    if len(books)!=1 or data[books[0]+36:books[0]+40]!=bytes((32,2,0,12)):raise ValueError('unknown signature')
    book=books[0];hashes,limit=book+word(book+16),word(book+32)
    for page in sorted({o>>12 for o in offsets}):
        old=data[hashes+32*page:hashes+32*page+32]
        data[hashes+32*page:hashes+32*page+32]=hashlib.sha256(data[page<<12:min((page+1)<<12,limit)]).digest()
        if old==data[hashes+32*page:hashes+32*page+32]:raise ValueError('nothing changed in a page')
    return bytes(data)

def patch(data):
    if hashlib.sha256(data).hexdigest()!=BEFORE:raise ValueError('another libhao.dylib')
    data=bytearray(data);touched=[]
    for at,old,new in EDITS:
        old,new=bytes.fromhex(old),bytes.fromhex(new)
        if len(old)!=len(new) or data[at:at+len(old)]!=old:raise ValueError(f'other code at {at:#x}')
        data[at:at+len(new)]=new;touched+=[at,at+len(new)-1]
    return signed(data,touched)

if __name__=='__main__':
    new=patch(Path(sys.argv[1]).read_bytes());out=Path(sys.argv[2])
    if out.exists():out.unlink()                                 # the copy may share its blocks with the original
    out.write_bytes(new);out.chmod(0o755);print('libhao.dylib: calls with more than 16 stack values')
