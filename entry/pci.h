// EFI_PCI_IO_PROTOCOL prefix. No configuration writes or BAR access.
typedef struct BladePci {
    void *poll_mem,*poll_io,*mem[2],*io[2];
    U (*read)(struct BladePci*,D,D,U,void*);
    void *write,*copy,*map,*unmap,*alloc,*free,*flush;
    U (*location)(struct BladePci*,U*,U*,U*,U*);
} BladePci;
_Static_assert(__builtin_offsetof(BladePci,read)==48,"Pci.Read");
_Static_assert(__builtin_offsetof(BladePci,location)==112,"GetLocation");
typedef struct {
    D count,masters,storage,usb,nvme,unknown;
    D address[128],kind[128],command[128];
} PciReport;

// A snapshot of handles exposed by firmware, never proof of DMA isolation.
static int inspect_pci(Services *s,PciReport *r){
    Guid id={0x4cf5b200,0x68b8,0x4ca5,{0x9e,0xec,0xb2,0x3e,0x3f,0x50,2,0x9a}};
    U (*list)(D,Guid*,void*,U*,void***)=s->slot[36];
    U (*handle)(void*,Guid*,void**)=s->slot[16];
    U (*release)(void*)=s->slot[6];
    U n=0;
    void **items=0;
    r->count=r->masters=r->storage=r->usb=r->nvme=r->unknown=0;
    if(!list||!handle||!release||list(2,&id,0,&n,&items)||!items)return 0;
    if(!n||n>128){release(items);return 0;}
    for(U j=0;j<n;j++){
        BladePci *p=0;
        U seg=0,bus=0,dev=0,fn=0;
        D hdr[3]={0};
        if(!items[j]||handle(items[j],&id,(void**)&p)||!p||!p->read||!p->location||
           p->location(p,&seg,&bus,&dev,&fn)||seg||bus>255||dev>31||fn>7||
           p->read(p,2,0,3,hdr)||(W)hdr[0]==0xffff||!(W)hdr[0]||
           (W)hdr[1]==0xffff||hdr[2]==0xffffffffU){r->unknown++;continue;}
        D addr=(bus<<8)|(dev<<3)|fn,kind=hdr[2]>>8;
        for(D i=0;i<r->count;i++)if(r->address[i]==addr)r->unknown++;
        r->address[r->count]=addr;
        r->kind[r->count]=kind;
        r->command[r->count++]=(W)hdr[1];
        if(hdr[1]&4)r->masters++;
        if((kind>>16)==1)r->storage++;
        // The Blade's two controllers, verified independently in sysfs.
        if(addr==0x68 && hdr[0]==0x9a178086 && kind==0x0c0330)r->usb++;
        if(addr==0x200 && hdr[0]==0x50121987 && kind==0x010802)r->nvme++;
    }
    if(release(items))return 0;
    return !r->unknown && r->count==n && r->usb==1;
}

static int pci_blocked(const PciReport *r){
    return r->masters || r->storage || r->unknown || r->usb!=1;
}
