"""Offline layout checks only. Never execute or stage an input."""
from inspect_macho import inspect,require
import sys,json
def plan(d):
    require(d['format']=='Mach-O' and d.get('arch')=='x86_64' and d['filetype']==2)
    spans=[]
    for i,(va,vs,p,n,prot) in enumerate(d.get('segments',[])):
        if vs==0 and d.get('names') and d['names'][i]=='__CTF':continue
        require(0<=n<=vs and va+vs<=2**64 and (va-p)%4096==0)
        if not vs:continue
        require(all(va>=b or va+vs<=a for a,b in spans))
        spans.append((va,va+vs))
    require(len(spans)>0)
    if "rip" in d:require(any(a<=d["rip"]<b for a,b in spans))
    return dict(entry=d.get("rip"),ranges=spans,transfer=False,root=None)
if __name__=='__main__':print(json.dumps(plan(inspect(sys.argv[1]))))

def check_handoff(args,offsets,regions,descriptors,*,standalone=False,payload_end=None):
    """Validate a simulated 32-bit physical layout, without mapping anything."""
    import struct
    require(len(args)==4096)
    def field(name,fmt='I'):
        return struct.unpack_from('<'+fmt,args,offsets[name])[0]
    require(field('Version','H')==2 and field('Revision','H')==1 and field('efiMode','B')==64)
    stride=field('MemoryMapDescriptorSize')
    require(40<=stride<=4096 and len(descriptors)==field('MemoryMapSize') and 0<len(descriptors)<=16<<20 and len(descriptors)%stride==0)
    require(stride%8==0 and field('MemoryMapDescriptorVersion')==1)
    areas=[]
    for p in range(0,len(descriptors),stride):
        start,_,pages=struct.unpack_from('<QQQ',descriptors,p+8)
        require(start%4096==0 and pages>0 and start+pages*4096<=2**64)
        areas.append((start,start+pages*4096,struct.unpack_from('<I',descriptors,p)[0]))
    areas.sort()
    require(all(a[1]<=b[0] for a,b in zip(areas,areas[1:])))
    kernel=field('kaddr')
    kc=field('KC_hdrs_vaddr','Q')
    require(kernel%2097152==0 and kernel+field('ksize')<=0xfffff000)
    if standalone:
        require(kc==0 and field('kslide')==0 and kernel==0x200000)
        require(any(a<=field('efiSystemTable') and field('efiSystemTable')+120<=b and kind==6 for a,b,kind in areas))
    else:
        require(kernel<=kc<=kernel+field('ksize')-32)
    limit=kernel+field('ksize')
    if payload_end is not None:
        require(not standalone and kernel<kc<payload_end and payload_end%4096==0)
        require(field('MemoryMap')==payload_end+16384 and field('deviceTreeP')==payload_end+12288)
        require(field('deviceTreeLength')<=4096 and len(descriptors)<=262144)
        require(limit==payload_end+16384+262144)
        limit=payload_end
    bounds=[]
    for p,n in [*regions,(kernel,limit-kernel),(field('MemoryMap'),len(descriptors)),(field('deviceTreeP'),field('deviceTreeLength'))]:
        require(0<p<p+n<=2**32 and all(p+n<=a or b<=p for a,b in bounds))
        cursor=p
        for start,end,kind in areas:
            if start<=cursor<end:
                require(kind in (1,2))
                cursor=min(end,p+n)
                if cursor==p+n:break
        require(cursor==p+n)
        bounds.append((p,p+n))
    return bounds
