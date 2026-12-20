"""Independent checks for the unslid, flat research fileset."""
import plistlib,struct
from inspect_macho import require
BASE=0xffffff8000100000

def commands(data,pos,kind):
    require(0<=pos<=len(data)-32 and pos%4096==0)
    magic,cpu,_,typ,count,size,flags=struct.unpack_from('<7I',data,pos)
    require((magic,cpu,typ)==(0xfeedfacf,0x1000007,kind))
    require(kind==12 or flags&0x80000000)
    pos+=32
    end=pos+size
    require(end<=len(data) and 0<count<=size//8)
    for _ in range(count):
        require(pos+8<=end)
        tag,n=struct.unpack_from('<II',data,pos)
        require(n>=8 and n%8==0 and pos+n<=end)
        yield tag,data[pos:pos+n]
        pos+=n
    require(pos==end)

def segment(c,total):
    require(len(c)>=72 and len(c)==72+80*struct.unpack_from('<I',c,64)[0])
    name=c[8:24].rstrip(b'\0').decode('ascii')
    va,size,pos,n=struct.unpack_from('<4Q',c,24)
    require(n<=size and pos+n<=total and (not size or va==BASE+pos))
    return name,pos,pos+n

def verify(data,m,graph,entry):
    require(m['base']==BASE and m['slide']==0 and len(data)==m['size'] and len(data)%4096==0)
    entries={}
    spans={}
    ids=[]
    for tag,c in commands(data,m['header'],12):
        if tag==25:
            name,a,b=segment(c,len(data))
            require(name not in spans and a<b)
            spans[name]=(a,b)
        elif tag==27:
            ids.append(c[8:])
        else:
            require(tag==0x80000035 and len(c)>32)
            va,pos,index,reserved=struct.unpack_from('<QQII',c,8)
            require(va==BASE+pos and index==32 and not reserved and c[-1]==0)
            name=c[32:].rstrip(b'\0').decode('ascii')
            require(name and name not in entries and pos not in entries.values())
            entries[name]=pos
    require(ids==[bytes.fromhex(m['uuid'])] and len(ids[0])==16)
    cursor=0
    for key in ('__KERNEL','__KEXTS','__TEXT','__PRELINK_INFO','__LINKEDIT'):
        require(key in spans and spans[key][0]==cursor)
        cursor=spans[key][1]
    require(cursor==len(data) and spans['__TEXT'][0]==m['header'])
    a,b=spans['__PRELINK_INFO']
    info=plistlib.loads(data[a:b].rstrip(b'\0'))
    require(info['_PrelinkKCID']==ids[0])
    rows=info['_PrelinkInfoDictionary']
    bundles={r['CFBundleIdentifier']:r for r in rows}
    require(len(rows)==len(bundles) and graph.keys()<=bundles.keys())
    kernel='com.apple.kernel'
    require(entries.get(kernel)==0x100000)
    require(set(entries)=={kernel}|{k for k,v in graph.items() if v['state']=='Intel slice'})
    entry_found=False
    for key,pos in entries.items():
        primary=key==kernel
        start,end=spans['__KERNEL' if primary else '__KEXTS']
        require(start<=pos<end)
        if not primary:
            row=bundles[key]
            require(row["_PrelinkBundlePath"]=="/System/Library/Extensions/"+graph[key]["path"].removesuffix("/Info.plist").removesuffix("/Contents"))
            start=pos
            require(row['_PrelinkExecutableLoadAddr']==BASE+pos and row['CFBundleVersion']==graph[key]['version'])
            limit=start+row['_PrelinkExecutableSize']
            require(start<=row['_PrelinkKmodInfo']-BASE<limit<=end)
            end=limit
        seen=set()
        for tag,c in commands(data,pos,2 if primary else 11):
            if tag!=25:continue
            name,a,b=segment(c,len(data))
            require(name not in seen)
            seen.add(name)
            if name=='__LINKEDIT':
                lo,hi=spans[name]
                require(lo<=a<b<=hi)
            elif a!=b:
                require(start<=a<b<=end and (name!='__TEXT' or a==pos))
                if primary and a<=entry-BASE<b:
                    require(name=="__HIB" and a==0 and b<=0x100000)
                    for off in range(72,len(c),80):
                        if c[off:off+16].rstrip(b"\0")==b"__text":
                            va,n,p=struct.unpack_from("<QQI",c,off+32)
                            require(a<=p==va-BASE<=entry-BASE<p+n<=b)
                            entry_found=True
                            inner_exec=bool(c[60]&4)
        require({'__TEXT','__LINKEDIT'}<=seen)
    require(entry_found and data[entry-BASE:entry-BASE+2]==b"\x89\xc7")
    return dict(**bootstrap(data,entry),hib_init_execute=inner_exec,images=len(entries),bundles=len(rows),physical_header=0x100000+m['header'],
                physical_end=0x100000+len(data))

def bootstrap(data,entry):
    """Model the pinned start.s rebases in scratch memory, without CPU execution."""
    p=entry-BASE
    require(0<=p<len(data)-96)
    code=data[p:p+96]
    def immediate(offset):
        return struct.unpack_from('<I',code,offset)[0]
    require(code[:3]==b'\x89\xc7\xbc' and code[7]==0xb8 and code[12:16]==b'\x0f\x01\x10\xb8')
    stack,gdtr,root=immediate(3),immediate(8),immediate(16)
    require(0x100000<stack<0x200000 and 0x100000<=gdtr<0x1ffffa)
    limit,gdt=struct.unpack_from('<HI',data,gdtr-0x100000)
    require(gdt==0x100000 and 87<=limit<4096)
    # The temporary stop gates must survive pstart's LGDT in both modes.
    require(struct.unpack_from('<Q',data,8)[0]==0xaf9a000000ffff)
    require(struct.unpack_from('<Q',data,0x50)[0]==0xcf9a000000ffff)
    require(root%4096==0 and 0x100000<=root<stack-6*4096)
    require(code[28]==0xba and immediate(29)==root+4096)
    require(code[66]==0xb8 and immediate(67)==root and code[71:74]==b'\x0f\x22\xd8')
    require(code[85]==0xea and immediate(86)==p+0x100000+92 and code[90:92]==b'\x08\0')
    tables=list(struct.unpack_from('<3072Q',data,root-0x100000))
    for i in (0,511,512,513,514,515):
        tables[i]+=root
    for i,value in enumerate(tables[:512]):
        require(value==(root+4096+3 if i in (0,511) else 0))
    for i in range(512):
        require(tables[512+i]==(root+(2+i)*4096+3 if i<4 else 0))
    # Both PML4 slots share these executable 2 MiB leaves during early startup.
    for i in range(2048):
        require(tables[1024+i]==i*0x200000+0x83)
    require(0x100000+len(data)<=1<<32)
    return dict(boot_cr3=root,stack=stack,gdt=gdt,bootstrap_leaves=2048,initial_paging=False)
