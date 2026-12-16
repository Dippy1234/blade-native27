"""Audit the linked Intel trap targets before the XNU double mapping is activated."""
import struct,subprocess
from inspect_macho import require
from map_rehearsal import hib_layout

def targets(image,layout,idt,handlers):
    base=layout['HIB_ADDR']
    text=layout['TEXT_ADDR']
    limit=text+layout['TEXT_SIZE']
    def within(address,n):
        require(base<=address<=text-n and address-base+n<=len(image))
        return address-base
    pos=within(idt,4096)
    require(pos%4096==0)
    vectors=set()
    for i in range(256):
        pc,cs,ist,access,reserved=struct.unpack_from('<QHBBI',image,pos+16*i)
        require(cs==8 and ist in (0,16,32) and access in (142,238) and reserved==0)
        require(text<=pc<limit and pc not in vectors)
        vectors.add(pc)
    table=within(handlers,56)
    for i in (1,3):
        pc=struct.unpack_from('<Q',image,table+8*i)[0]
        require(text<=pc<limit)
    return dict(vectors=len(vectors),exits=2,idt=idt,handlers=handlers)

def audit(out,image):
    layout=hib_layout(out/'kernel')
    syms={}
    for line in subprocess.check_output(['llvm-nm',out/'kernel'],text=True).splitlines():
        fields=line.split()
        if len(fields)==3 and fields[2] in ('_master_idt64','_idt64_hndl_table0'):
            syms[fields[2]]=int(fields[0],16)
    return targets(image,layout,syms['_master_idt64'],syms['_idt64_hndl_table0'])
