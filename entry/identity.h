// Four-level IA-32e walk, Intel SDM vol. 3A ch. 4. No page-table writes.
// The map must already have passed loader_pages_owned (including all extents).
// UEFI 2.9A 2.3.4 provides identity access to described RAM, subject to
// protections. Refuse table pages outside ordinary boot-services data.
typedef struct {
    const B *map;
    U size,stride,root,mask;
    int gigabyte,nxe;
} Walk;

static int memory_type(const Walk *w,U page,D type){
    if(!page || page>>47 || (page&4095))return 0;
    int found=0;
    for(U pos=0;pos<w->size;pos+=w->stride){
        const B *d=w->map+pos;
        U start=*(const U*)(d+8),count=*(const U*)(d+24);
        if(page<start || (page-start)/4096>=count)continue;
        U attrs=*(const U*)(d+32);
        // Reject overlaps, runtime, read-protected and unaccepted pages.
        if(found || *(const D*)d!=type || (attrs&((1ULL<<63)|0x2000)))return 0;
        found=1;
    }
    return found;
}

static int identity_page(const Walk *w,U page,int code){
    const U nx=1ULL<<63, address=0x000ffffffffff000ULL;
    U table=w->root;
    int user=1;
    for(int shift=39;shift>=12;shift-=9){
        if((table&~w->mask)||!memory_type(w,table,4))return 0;
        U item=((const volatile U*)table)[(page>>shift)&511];
        if(!(item&1) || ((item&address)&~w->mask))return 0;
        if((item&nx) && (!w->nxe||code))return 0;
        if(!code && !(item&2))return 0;
        if(!(item&4))user=0;
        table=item&address;
        if(shift==12 || (item&128)){
            if(shift==39 || (shift==30&&!w->gigabyte))return 0;
            U low=(1ULL<<shift)-1;
            // Bit 12 selects PAT on a large leaf, bit 7 on a 4 KiB leaf.
            if(table&low&~4096ULL)return 0;
            return !user && (table&~low)==(page&~low);
        }
    }
    return 0;
}

#ifndef BLADE_STUB_BYTES
// Returning probe checks a representative slice of its own entry.
#define BLADE_STUB_BYTES 120
#endif
static int transition_pages(const Walk *w,U code,U stack){
    if(!code || code>0x100000000ULL-BLADE_STUB_BYTES || stack<8192 ||
       stack>=0x100000000ULL || (stack&4095))return 0;
    for(U p=code&~4095ULL;p<code+BLADE_STUB_BYTES;p+=4096)
        if(!memory_type(w,p,1)||!identity_page(w,p,1))return 0;
    for(U p=stack-8192;p<stack;p+=4096)
        if(!memory_type(w,p,2)||!identity_page(w,p,0))return 0;
    return 1;
}

#ifndef BLADE_MOCK_WALK
#ifndef _WIN64
#error Host tests must supply a simulated CPU translation check
#endif
static int check_translation(const B *map,U n,U stride,U code,U stack){
    U root,cr4;
    D a,b,c,d;
    __asm__ volatile("mov %%cr3,%0; mov %%cr4,%1":"=r"(root),"=r"(cr4)::"memory");
    if(cr4&((1ULL<<12)|(1ULL<<17)|(1ULL<<23)))return 0;
    __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0x80000000U),"c"(0));
    if(a<0x80000008U)return 0;
    __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0x80000008U),"c"(0));
    D bits=a&255;
    if(bits<32||bits>52)return 0;
    __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0x80000001U),"c"(0));
    int gigabyte=(d>>26)&1;
    __asm__ volatile("rdmsr":"=a"(a),"=d"(d):"c"(0xc0000080U));
    if((a&0x500)!=0x500)return 0;
    Walk w={map,n,stride,root&~4095ULL,((1ULL<<bits)-1)&~4095ULL,gigabyte,(a>>11)&1};
    return transition_pages(&w,code,stack);
}
#endif
