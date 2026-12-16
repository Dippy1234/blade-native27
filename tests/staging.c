#include <assert.h>
#include <string.h>
#include <sys/mman.h>
#define BLADE_RETURN_ONLY
#define PAYLOAD_BYTES 0x110000
#define PSTART 0x1b6000
#include "../entry/loader.c"
const B blade_payload[PAYLOAD_BYTES]={42,[4095]=19,[PAYLOAD_BYTES-1]=77};
static unsigned claims,releases,maps,failure;
static U claim(D kind,D type,U count,U *addr){
    assert(kind==2&&type==2&&*addr==START);
    claims++;
    if(failure==1)return 1;
    if(failure==2)*addr+=4096;
    void *mem=mmap((void*)*addr,count*4096,PROT_READ|PROT_WRITE,
                   MAP_ANONYMOUS|MAP_PRIVATE|MAP_FIXED_NOREPLACE,-1,0);
    assert(mem==(void*)*addr);
    return 0;
}
static U release(U addr,U count){
    releases++;
    assert(count*4096==PAYLOAD_BYTES+EXTRA);
    assert(!munmap((void*)addr,count*4096));
    return failure==3;
}
static U map(U *n,B *dest,U *key,U *stride,D *version){
    maps++;
    assert(!memcmp((void*)START,blade_payload,PAYLOAD_BYTES));
    boot_args *args=(boot_args*)dest-1;
    assert(args->Video.v_width==2560&&args->Video.v_height==1440);
    assert(args->kaddr+args->ksize==START+PAYLOAD_BYTES+EXTRA);
    U d[5]={failure==4?7:2,START,0,(PAYLOAD_BYTES+EXTRA)/4096,0};
    *n=sizeof(d);*key=1;*stride=40;*version=1;
    memcpy(dest,d,sizeof(d));
    return failure==5;
}
static U forbidden(void *img,U key){__builtin_trap();}
int main(void){
    Services s={0};
    s.slot[2]=claim;s.slot[3]=release;s.slot[4]=map;s.slot[26]=forbidden;
    Info i={.width=2560,.height=1440,.stride=2560,.format=1};
    Mode m={.info=&i,.size=sizeof(i),.base=0x4000000000,.bytes=2560*1440*4};
    for(failure=0;failure<=5;failure++){
        claims=releases=maps=0;
        assert(check_ram(&s,&m)[0]==(failure?'F':'P'));
        assert(claims==1&&releases==(failure!=1)&&maps==(failure!=1&&failure!=2));
    }
    claims=0;i.format=0;
    assert(check_ram(&s,&m)[0]=='F'&&!claims);
    return 0;
}
