// Host harness for the pinned XNU device tree parser and EFI tree writer.
#include <assert.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#define __APPLE_API_PRIVATE
typedef uintptr_t vm_offset_t;
typedef size_t vm_size_t;
#define SECURITY_READ_ONLY_LATE(t) t
#define panic(...) abort()
#define kalloc_type(t,opts) malloc(sizeof(t))
#define kfree_type(t,p) free(p)
static bool os_add3_overflow(uintptr_t a,uintptr_t b,uintptr_t c,uintptr_t *out){
    return __builtin_add_overflow(a,b,out)||__builtin_add_overflow(*out,c,out);
}
#include "device_tree.h"
#include "device_tree.c"
#define __mockable
#include "seed_reader.h"
#include "../entry/verify_tree.h"
#define BLADE_PLATFORM
#define PAYLOAD_BYTES 0x110000
#define PSTART 0x100000
#define BLADE_MOCK_WALK
#include "../efi/types.h"
static int check_translation(const B*,U,U,U,U);
#include "../entry/loader.c"
const B blade_payload[PAYLOAD_BYTES]={1};
void blade_transition(D args,D entry,U top){abort();}

#ifdef BLADE_CLOCK
#include "clock_profile.h"
#endif
static int mode;
static U get(Rng *r,Guid *algo,U n,B *data){
    assert(!algo && n==64);
    memset(data,mode==1?0:0xa5,n);
    return mode==2;
}
#ifdef BLADE_MAPS
static U next_dimm(Smbios *s,W *handle,B *type,B **rec,void **producer){
    static B record[32]={17,32,1,0,[12]=255,[13]=127,[30]=1};
    assert(*type==17 && !producer);
    if(*handle==0xfffe){
        record[30]=mode==4?0:1;
        *rec=record;
        *handle=1;
        return 0;
    }
    *handle=0xfffe;
    return 0x800000000000000eULL;
}
#endif
static U locate(Guid *id,void *unused,void **result){
#ifdef BLADE_MAPS
    static Smbios bios={.next=next_dimm};
    if(id->a==0x03583ff6){*result=&bios;return 0;}
#endif
    static Rng rng={0,get};
    assert(id->a==0x3152bca5 && !unused);
    *result=&rng;
    return mode==3;
}
static _Alignas(4096) B ram[4096+256*1024+4096];
static _Alignas(4096) B image[PAYLOAD_BYTES+EXTRA];
static int maps,exits;
static int check_translation(const B *map,U n,U stride,U code,U stack){
    assert(n==40 && stride==40 && map==image+PAYLOAD_BYTES+12288);
    assert(code==(U)blade_transition && stack==START+PAYLOAD_BYTES+8192);
    return 1;
}
static U getmap(U *n,B *dest,U *key,U *stride,D *version){
    assert(maps==exits && *n==MAP_BYTES && dest==image+sizeof(image)-TABLE_BYTES-4096-MAP_BYTES);
    memset(dest,0,*n);
    U desc[5]={2,START,0,sizeof(image)/4096,0};
    memcpy(dest,desc,sizeof(desc));
    *key=++maps;
    *stride=*n=sizeof(desc);
    *version=1;
    return 0;
}
static U finish(void *handle,U key){
    assert(handle==image && key==maps && ++exits==maps);
    boot_args *a=(boot_args*)(image+PAYLOAD_BYTES+8192);
    assert(a->MemoryMap==START+PAYLOAD_BYTES+12288);
    assert(a->deviceTreeP==a->MemoryMap+MAP_BYTES);
    assert(a->deviceTreeP+4096==a->kaddr+a->ksize);
    assert(a->kaddr+a->ksize+TABLE_BYTES==START+sizeof(image));
    SecureDTInit(image+(a->deviceTreeP-START),a->deviceTreeLength);
    assert(blade_tree_ok());
#ifdef BLADE_CLOCK
    check_clock();
#endif
#ifdef BLADE_MAPS
    assert(a->PhysicalMemorySize==BLADE_INSTALLED && TABLE_BYTES==578*4096);
    if(exits==2){
        B dst[64];
        assert(!blade_seed_cleared());
        assert(PE_get_random_seed(dst,64)==64 && blade_seed_cleared());
        for(unsigned i=0;i<64;i++)assert(dst[i]==0xa5);
        assert(PE_get_random_seed(dst,64)==0);
        for(unsigned i=0;i<64;i++)assert(!dst[i]);
    }
#endif
    return exits==1?INVALID_KEY:0;
}
static void integration(Services *s){
    Info i={.width=1920,.height=1080,.stride=2048,.format=1};
    Mode m={.info=&i,.size=sizeof(i),.base=0x4000000000,.bytes=2048*1080*4};
    s->slot[4]=getmap;
    s->slot[26]=finish;
#ifdef BLADE_MAPS
#ifdef BLADE_SWITCH
    m.base=BLADE_MAPPED-4096;
    assert(stage(s,image,&m,image,38400000)==CANCEL && !maps);
    m.base=0x4000000000;
#endif
    mode=4;
    assert(stage(s,image,&m,image,38400000)==RAM_FAILED && maps==0);
#endif
    mode=2;
    assert(stage(s,image,&m,image,38400000)==TREE_FAILED && maps==0);
    mode=0;
    assert(stage(s,image,&m,image,38400000)==EXITED && maps==2 && exits==2);
}
int main(void){
    Services services={0};
    services.slot[37]=locate;
    integration(&services);
    boot_args *args=(boot_args*)ram;
    args->kaddr=0x200000;
    args->ksize=sizeof(ram);
    B *data=ram+sizeof(ram)-4096;
    for(mode=1;mode<=3;mode++)assert(!prepare_platform(&services,args,38400000));
    mode=0;
    assert(!prepare_platform(&services,args,0));
    assert(!prepare_platform(&services,args,24000000));
    assert(prepare_platform(&services,args,38400000));
    assert(args->deviceTreeP==0x200000+sizeof(ram)-4096);
    SecureDTInit(data,args->deviceTreeLength);
    assert(blade_tree_ok());
    DTEntry entry;
    const void *p;
    unsigned n;
    assert(SecureDTLookupEntry(NULL,"/chosen",&entry)==kSuccess);
    assert(SecureDTGetProperty(entry,"random-seed",&p,&n)==kSuccess && n==64);
    memset((void*)p,0,n);
    assert(!blade_tree_ok());
    memset((void*)p,1,n);
    assert(SecureDTLookupEntry(NULL,"/efi/platform",&entry)==kSuccess);
    assert(SecureDTGetProperty(entry,"ARTFrequency",&p,&n)==kSuccess && n==8);
    memset((void*)p,0,n);
    assert(!blade_tree_ok());
    wipe_seed_page(data);
    for(unsigned i=0;i<4096;i++)assert(!data[i]);
    Tree small={data,0,args->deviceTreeLength-1};
    B seed[64]={1};
    assert(!diagnostic_tree(&small,seed,38400000));
}
