"""Corrections to hao's finished library (libhao.dylib), made in place: its build number, and so every finished translation (*.aot), stays valid.
translator_fix.py FROM TO

many_arguments: a native Swift function without a definition gets 16 stack words copied. hao reads the call's own layout (swiftcc.c sitepack_scan),
but keeps it only when values are packed. A call with more than 16 plain 8-byte values so got stale words for the rest: ControlCenter's camera module
(MenuBarClient, MBAVModuleProviderSession, 40 stack words, the last 24 of them types) crashed whenever a camera was on. Now the layout is
also kept when there are more than 16 values. Nothing else changes; the new code is in the unused bytes behind the function.

no_end_mark: older libraries keep their addresses to correct in lists of commands that may simply end, without the mark for the end. hao refused those
("missing DONE opcode"); Apple's loader reads to the end of the list. Rhino 9 could not start: libboost_thread and libIlmThread are such files.
own_definition: the weak list can say that a library brings its own version of a function (RhCore: operator new and delete). That is for the loader's
information and names no address to correct; hao refused the library ("strong-definition coalescing unsupported"). It is passed over: other libraries keep
the version they find first.
wide_text: vswprintf_l takes a va_list, which ARM and Intel lay out differently; hao converts it for the functions on its list, and this one was not on it.
RhCore's OpenNURBS uses it while loading and fell over a null pointer.
late_import (trap_unresolved): a library may name a function that only a library opened later brings (RhCore: _get_hostfxr_path, 148 more). hao looked once,
at the load, and ended the program at the call. Now it looks again at the call, as Apple's loader does for such names, goes on there with the call's
own values, and ends the program with the same message only if the function is still nowhere:
  a=hao_resolve_import(hao_main_image,-2,name,true,&found); if(a){t->cpu.pc=a;return;} fprintf(...);abort();"""
import hashlib,sys
from pathlib import Path
BEFORE='df60dc718a8fc7da6d872e5c030726af82febf7963dd49f79e65674f34ef1a7c'
EDITS=((0x74532,'31c0e9a2000000','e9ea0000009090'),        # the layout is good: jump behind the function
       (0x74621,'6666666666662e0f1f840000000000','4183fa100f9fc04108c631c0ebac90'),   # cmp $16,%r10d; setg %al; or %al,%r14b; xor %eax,%eax; jmp 0x745db
       (0x13cca,'0f84a0000000','660f1f440000'),   # legacy_stream: `if (size && !done) DERR("missing DONE opcode")` no longer refuses
       (0x13045,'0f83970e0000','660f1f440000'),   # and the mark "this library has its own definition" of a symbol in the weak list is passed over
       # the list of functions that take a va_list (interpose.c vlists): _vswprintf_l, argument 4, in place of __simple_vesprintf (launchd's first messages)
       (0x13ab3a,'5f5f73696d706c655f7665737072696e746600','5f7673777072696e74665f6c00000000000000'),(0x427870,'3aab1300000020000300000000000000','3aab1300000020000400000000000000'),
       (0x11ced0,'554889e54157415653504889f34989fe488b3d49e773004c8b3d4a1230004885ff7503498b3fe81575f0ff488b3d2ee773004885ff7503498b3f498b8ef0000000488d35b98100004889da31c0e836140000e881120000660f1f840000000000',
                 '5657504889f2488b3d83e773006afe5e6a01594989e0e8e503f1ff595f5e4885c0740848898700010000c3504889f2488b8ff0000000488b3d23e773004885ff750a488b051f123000488b38488d35ae81000031c0e82e140000e87912000090'))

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
    out.write_bytes(new);out.chmod(0o755);print('libhao.dylib: calls with more than 16 stack values, lists without an end mark, own definitions, vswprintf_l, late imports')
