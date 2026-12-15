import os,stat,struct,uuid,sys,json,hashlib

def require(ok):
    if not ok:
        raise ValueError("invalid bounds or structure")

def parse(read,size,thin=False,origin=0):
    def get(p,n):
        require(0<=p<=size and 0<=n<=min(size-p,1048576))
        data=read(p,n)
        require(len(data)==n)
        return data
    if not thin and size>=32 and get(size-32,8)==b'XNU86KC\0':
        image,side,flags=struct.unpack('<QQQ',get(size-24,24))
        require(not flags and image+side+32==size and side>=56 and get(image,8)==b'XNU86KCS')
        base,length,header,_,_,count=struct.unpack('<6Q',get(image+8,48))
        require(image==length and side==56+4*count and base<=header<base+image)
        def member(off):
            require(0<=off<image)
            return parse(lambda p,n:read(off+p,n),image-off,True,off)
        kc=member(header-base)
        require(kc['filetype']==12 and 0<len(kc.get('entries',[]))<=4096)
        members=[]
        for name,off in kc['entries']:
            obj=member(off)
            members.append(dict(name=name,offset=off,**{k:obj[k] for k in ('arch','cpu','subtype','filetype','uuid') if k in obj}))
        return dict(kc,format='hosted XNU86KC',members=members)
    m=get(0,4)
    if not thin and m==b'\x7fELF':
        return dict(format='ELF')
    if not thin and m==b'dyld':
        h=get(0,104)
        require(h.startswith(b'dyld_v1 '))
        off,count=struct.unpack_from('<II',h,16)
        require(104<=off<=size and count<65536 and off+32*count<=size)
        for i in range(count):
            _,length,start=struct.unpack('<QQQ',get(off+i*32,24))
            require(start+length<=size)
        return dict(format='dyld cache',arch=h[8:16].strip(b' \0').decode('ascii'),uuid=str(uuid.UUID(bytes=h[88:104])))
    for order in '<>':
        magic=struct.unpack(order+'I',m)[0]
        if magic in (0xcafebabe,0xcafebabf,0xfeedface,0xfeedfacf):
            break
    else:
        require(not thin)
        return dict(format='unresolved')
    def unpack(p,f):
        return struct.unpack(order+f,get(p,struct.calcsize(order+f)))
    if magic in (0xcafebabe,0xcafebabf):
        count,=unpack(4,'I')
        require(not thin and 0<count<=128)
        wide=magic==0xcafebabf
        stride=32 if wide else 20
        slices=[]
        for i in range(count):
            cpu,sub,p,n,a=unpack(8+i*stride,'IIQQI' if wide else 'IIIII')
            require(p>=8+stride*count and p+n<=size and a<=63 and p%(1<<a)==0)
            require(all(p+n<=s['offset'] or p>=s['offset']+s['size'] for s in slices))
            obj=parse(lambda x,y:read(p+x,y),n,True)
            require((obj['cpu'],obj['subtype'])==(cpu,sub))
            slices.append(dict(obj,offset=p,size=n))
        return dict(format='FAT64' if wide else 'FAT',slices=slices)
    wide=magic==0xfeedfacf
    cpu,sub,t,num,length,_=unpack(4,'6I')
    pos=32 if wide else 28
    end=pos+length
    require(end<=size and num<=65536 and length<=67108864)
    result=dict(format='kernel collection/fileset' if t==12 else 'Mach-O',cpu=cpu,subtype=sub,filetype=t,
                arch={0x1000007:'x86_64',0x100000c:'arm64',7:'i386',12:'arm'}.get(cpu,'unknown'))
    for i in range(num):
        cmd,n=unpack(pos,'II')
        require(n>=8 and n%(8 if wide else 4)==0 and pos+n<=end)
        if cmd==27:
            require(n==24)
            result['uuid']=str(uuid.UUID(bytes=get(pos+8,16)))
        if cmd in (12,14,0x80000035):
            k=24 if cmd==0x80000035 else 8
            require(n>=k+8)
            off,=unpack(pos+k,'I')
            require(k+4<=off<n)
            name=get(pos+off,n-off)
            require(b'\0' in name)
            key={12:'libraries',14:'interpreter',0x80000035:'entries'}[cmd]
            value=name.split(b'\0')[0].decode(errors='replace')
            if k==24:
                addr,=unpack(pos+16,'Q')
                require(addr<size+origin)
                value=[value,addr]
            result.setdefault(key,[]).append(value)
        if cmd==5 and cpu==0x1000007:
            require(n>=184 and unpack(pos+8,'II')==(4,42))
            result['rip']=unpack(pos+144,'Q')[0]
        if cmd==25:
            require(n>=72)
            va,vs,p,s,_,prot,ns=unpack(pos+24,'4Q3I')
            require(72+80*ns<=n and p+s<=size+origin and va+vs<=2**64)
            result.setdefault('names',[]).append(get(pos+8,16).rstrip(b'\0').decode(errors='replace'))
            result.setdefault('segments',[]).append([va,vs,p,s,prot])
        pos+=n
    require(pos==end)
    return result

def inspect(path):
    require(stat.S_ISREG(os.lstat(path).st_mode))
    with os.fdopen(os.open(path,os.O_RDONLY|os.O_NONBLOCK|os.O_NOFOLLOW),'rb') as f:
        st=os.fstat(f.fileno())
        require(stat.S_ISREG(st.st_mode))
        info=parse(lambda p,n:os.pread(f.fileno(),n,p),st.st_size)
        return dict(info,path=path,sha256=hashlib.file_digest(f,'sha256').hexdigest())

if __name__=='__main__':
    status=0
    for path in sys.argv[1:]:
        try: print(json.dumps(inspect(path)),flush=True)
        except (OSError,ValueError) as e:
            print(json.dumps(dict(path=path,error=str(e))))
            status=1
    sys.exit(status)
