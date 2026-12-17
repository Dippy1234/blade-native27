// Returning firmware memory test for the full collection range. Read-only for
// disks: no ExitBootServices, no kernel, no file or variable writes. It claims
// the same fixed EfiLoaderData range as efi/collection.h, checks it with a RAM
// pattern and the firmware map, then releases it and returns.
#include "../efi/types.h"
#include "../efi/owned.h"
#include "../efi/entry_state.h"
#ifndef RANGE_END
#error RANGE_END must come from the paired collection's range.h
#endif
#define BLADE_PREFLIGHT
enum { START=0x100000, MAP_CAP=256*1024, SHOWN=14 };
_Static_assert(RANGE_END>START && RANGE_END%4096==0 && RANGE_END<=256ULL<<20,"collection range");

static Console *con;
static void puts16(const W *msg){con->print(con,msg);}
static void number(U x,D radix){
    W buf[22];
    D pos=21;
    buf[pos]=0;
    do {buf[--pos]=L"0123456789ABCDEF"[x%radix];x/=radix;} while(x);
    puts16(buf+pos);
}
static void hex(U x){puts16(L"0x");number(x,16);}
#include "../efi/visible.h"

static B map[MAP_CAP] __attribute__((aligned(8)));
U efi_main(void *,System *);

static int read_map(Services *s,U *n,U *stride,D *version){
    U (*get)(U*,B*,U*,U*,D*)=s->slot[4];
    U key=0;
    *n=MAP_CAP;*stride=0;*version=0;
    return !get(n,map,&key,stride,version) && *stride>=40 && *stride<=4096 &&
           !(*stride&7) && *n && *n%*stride==0;
}

static const W *kind(D type){
    static const W *names[]={L"Reserved",L"LoaderCode",L"LoaderData",L"BSCode",L"BSData",
        L"RTCode",L"RTData",L"Free",L"Unusable",L"ACPIReclaim",L"ACPINVS",L"MMIO",
        L"MMIOPort",L"PalCode",L"Persistent"};
    return type<sizeof(names)/sizeof(*names)?names[type]:L"Other";
}

// List every descriptor touching the range. Return the count that block a
// fixed allocation (anything not free memory).
static D overlaps(U n,U stride){
    D shown=0,blocking=0,hidden=0;
    for(U p=0;p<n;p+=stride){
        const B *d=map+p;
        D type=*(const D*)d;
        U a=*(const U*)(d+8),pages=*(const U*)(d+24),attr=*(const U*)(d+32);
        U b=a+(pages<<12);
        if(a>=RANGE_END||b<=START)continue;
        if(type!=7)blocking++;
        if(shown>=SHOWN){hidden++;continue;}
        puts16(L"\r\n  ");hex(a);puts16(L"-");hex(b);puts16(L" ");puts16(kind(type));
        if(attr>>63)puts16(L" runtime");
        shown++;
    }
    if(hidden){puts16(L"\r\n  ... ");number(hidden,10);puts16(L" more");}
    return blocking;
}

static U word(U a){return a*0x9e3779b97f4a7c15ULL^0x5a5aa5a5c3c33c3cULL;}

static const W *check(Services *s){
    U (*claim)(D,D,U,U*)=s->slot[2];
    U (*release)(U,U)=s->slot[3];
    const U count=(RANGE_END-START)/4096;
    U n,stride;D version;
    U image=(U)efi_main;
    if(image>=START-0x10000 && image<RANGE_END+0x10000)return L"FAIL - this EFI was loaded inside the range";
    if(!read_map(s,&n,&stride,&version))return L"FAIL - firmware memory map unreadable";
    puts16(L"\r\nFirmware map entries in range (before):");
    D blocking=overlaps(n,stride);
    puts16(L"\r\nNon-free entries in range: ");number(blocking,10);
    U address=START;
    if(claim(2,2,count,&address))return L"FAIL - firmware refused the fixed range at 1 MiB";
    const W *result=L"PASS - full collection range claimed, pattern verified and released";
    if(address!=START){result=L"FAIL - firmware returned a different address";goto out;}
    volatile U *p=(volatile U*)START;
    for(U a=START;a<RANGE_END;a+=8)p[(a-START)/8]=word(a);
    for(U a=START;a<RANGE_END;a+=8)
        if(p[(a-START)/8]!=word(a)){
            puts16(L"\r\nFirst mismatch at ");hex(a);
            result=L"FAIL - RAM pattern readback";
            goto out;
        }
    if(!read_map(s,&n,&stride,&version)||
       !loader_range_owned(map,n,stride,version,MAP_CAP,START,RANGE_END)){
        puts16(L"\r\nFirmware map entries in range (claimed):");
        overlaps(n,stride);
        result=L"FAIL - claimed range not wholly LoaderData in the map";
    }
out:
    for(U a=START;a<RANGE_END;a+=8)p[(a-START)/8]=0;
    if(release(START,count))return L"FAIL - firmware page release";
    return result;
}

U efi_main(void *image,System *st){
    (void)image;
    con=st->out;
    if(!con||!con->print||!st->boot)return 0x8000000000000002ULL;
    Services *s=st->boot;
    puts16(L"\r\nBLADE 27 | Collection memory test | no kernel execution\r\nRange ");
    hex(START);puts16(L"-");hex(RANGE_END);puts16(L" (");number((RANGE_END-START)/4096,10);
    puts16(L" pages)  EFI code ");hex((U)efi_main);
    puts16(L"\r\nCPU: ");puts16(survey_cpu());
    const W *result=check(s);
    puts16(L"\r\n");puts16(result);
    U (*handle)(void*,Guid*,void**)=s->slot[16];
    U (*locate)(Guid*,void*,void**)=s->slot[37];
    Guid id={0x9042a9de,0x23dc,0x4a38,{0x96,0xfb,0x7a,0xde,0xd0,0x80,0x51,0x6a}};
    Gop *g=0;
    if(st->outHandle && handle(st->outHandle,&id,(void**)&g))g=0;
    if(!g&&locate(&id,0,(void**)&g))g=0;
    visible_wait(st,g);
    return 0;
}
