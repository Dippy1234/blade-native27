"""Compare linked and object Mach-O allocator records for the three audited sites."""
from pathlib import Path
import struct
from inspect_macho import require,inspect

def records(path,all_sites=False,variable=False):
    meta=inspect(str(path))
    require(meta['arch']=='x86_64')
    data=path.read_bytes()
    require(len(data)<128<<20)
    p=32
    sections=[]
    for _ in range(struct.unpack_from('<I',data,16)[0]):
        cmd,n=struct.unpack_from('<II',data,p)
        if cmd==25:
            for i in range(struct.unpack_from('<I',data,p+64)[0]):
                name,va,size,pos=struct.unpack_from('<16s16xQQI',data,p+72+80*i)
                sections.append((name.rstrip(b'\0'),va,size,pos))
        p+=n
    def string(ptr):
        for name,va,size,pos in sections:
            if name==b'__cstring' and va<=ptr<va+size and pos+size<=len(data):
                start=pos+ptr-va
                return data[start:data.index(b'\0',start,min(pos+size,start+16384))].decode()
        raise ValueError('unmapped string')
    name=b'__kalloc_var' if variable else b'__kalloc_type'
    sites=[s for s in sections if s[0]==name]
    if not sites and all_sites:return {}
    (_,_,size,pos),=sites
    if variable:
        require(all_sites and size%80==0 and pos+size<=len(data))
        found={}
        for off in range(pos,pos+size,80):
            version,h,n,site,head,body,flags=struct.unpack_from('<HHI8xQ32xQQI',data,off)
            require(version==1)
            v=(h,n,string(head) if head else None,string(body) if body else None,flags)
            found.setdefault(string(site),set()).add(v)
        return found
    require(size%64==0 and pos+size<=len(data))
    found={}
    for off in range(pos,pos+size,64):
        site,sig,flags,length=struct.unpack_from('<Q8xQII',data,off+16)
        try:key=string(site)
        except ValueError:
            if all_sites:raise
            continue
        if all_sites:
            found.setdefault(key,set()).add((string(sig),flags,length))
        elif key in expected:
            require(key not in found)
            found[key]=(string(sig),flags,length)
    return found
expected={'site.x86_affinity_set_t':('1112',100,32),'site.lck_spin_t':('',106,8),'site.lck_mtx_t':('',106,16)}
if __name__=='__main__':
    ref=records(Path('../macos27/root/new/System/Library/Kernels/kernel'))
    actual=records(Path('build/entry/locks_i386.o'))|records(Path('build/entry/cpu_topology.o'))
    print('reference',ref,'compiled',actual)
    require(actual==expected==ref)
