#include <assert.h>
#include <string.h>
#define PAYLOAD_BYTES 0x110000
#define PSTART 0x100000
#include "../efi/types.h"
#define BLADE_MOCK_WALK
static int check_translation(const B*,U,U,U,U);
#include "../entry/loader.c"
#include "../entry/banner.h"
#include "../entry/countdown.h"
const B blade_payload[PAYLOAD_BYTES]={42,[4095]=19};
void blade_transition(D args,D entry,U top){__builtin_trap();}
static _Alignas(4096) B ram[PAYLOAD_BYTES+EXTRA];
static unsigned pixels[40*300+2];
static int maps,exits,scenario;
static int check_translation(const B *d,U n,U stride,U code,U stack){
    assert(d==ram+sizeof(ram)-MAP_BYTES && n==96 && stride==48);
    assert(code==(U)blade_transition && stack==START+PAYLOAD_BYTES+8192);
    return scenario!=10 && !(scenario==11 && maps==2);
}
static U map(U *n,B *dest,U *key,U *stride,D *version){
    assert(*n==MAP_BYTES && dest==ram+sizeof(ram)-MAP_BYTES && maps==exits);
    *key=100+ ++maps;
    *n=96;
    // Two unsorted LoaderData descriptors cover the entire fixed allocation.
    U d[12]={2,START+4096,0,sizeof(ram)/4096-1,0,0,2,START,0,1,0,0};
    if(scenario==6)d[0]=7;
    if(scenario==7 && maps==2)d[4]=1ULL<<63;
    if(scenario==8)d[3]--;
    if(scenario==9)d[9]++;
    memcpy(dest,d,sizeof(d));
    *stride=scenario==3?0:48;
    *version=1;
    return scenario==4 && maps==2;
}
static U finish(void *img,U key){
    assert(img==ram && key==100+maps && maps==exits+1);
    exits++;
    if(scenario==5)return 1;
    if(scenario==1 && exits==2)return 0;
    return scenario?INVALID_KEY:0;
}
static const W *keys;
static int stale,pauses,press;
static U quiet_key(void *in,Key *key){key->unicode=13;if(stale){stale--;return 0;}return pauses && pauses==press?0:6;}
static U rest(U us){assert(us==50000);pauses++;return 0;}
static U read_key(void *in,Key *key){key->unicode=*keys++;return 0;}
static U wait_key(U count,void **event,U *index){*index=0; return 0;}
static U print(void *con,const W *msg){return 0;}
static Gop primary,other;
static int fallback;
static U console_graphics(void *out,Guid *id,void **result){
    *result=&primary;
    return fallback;
}
static U other_graphics(Guid *id,void *registration,void **result){
    assert(fallback);
    *result=&other;
    return fallback==2;
}
static void check_gates(void){
    U *idt=(U*)(ram+PAYLOAD_BYTES);
    B *page=(B*)idt;
    U *gdt=idt+128;
    U ptr;
    memcpy(&ptr,page+514,8);
    assert(ptr==START+PAYLOAD_BYTES && page[512]==255 && page[513]==1);
    memcpy(&ptr,page+530,8);
    assert(ptr==START+PAYLOAD_BYTES+1024 && page[528]==255 && page[529]==7);
    assert(gdt[1]==0xaf9b000000ffffULL && gdt[7]==gdt[1]);
    assert(gdt[2]==0xcf93000000ffffULL && gdt[10]==0xcf9b000000ffffULL);
    const unsigned vectors[]={2,8,13,14,18};
    D stop=(D)(U)blade_transition+160;
    for(unsigned i=0;i<5;i++){
        unsigned v=vectors[i];
        for(unsigned m=1;m<=2;m++){
            U gate=idt[v*m];
            assert((W)gate+((gate>>48)<<16)==stop);
            assert((D)(gate>>16)==(m==1?0x8e000050U:0x8e000038U));
        }
        assert(idt[2*v+1]==0);
    }
    for(unsigned i=4096;i<8192;i++)assert(!page[i]);
    assert(!early_gates(page,0,0,0));
    assert(!early_gates(page,0,0,3));
    assert(!early_gates(page,0,0,16));
    assert(!early_gates(page,0,0,0x50));
    assert(!early_gates(page,0,0,2048));
}
int main(void){
    Services s={0};
    s.slot[4]=map;s.slot[26]=finish;s.slot[9]=wait_key;
    Input in={0,read_key,&s};
    Console con={0,print};
    System st={.boot=&s,.in=&in,.out=&con};
    s.slot[16]=console_graphics;s.slot[37]=other_graphics;
    st.outHandle=&con;
    Guid id={0};
    assert(entry_graphics(&st,&id)==&primary);
    fallback=1;
    assert(entry_graphics(&st,&id)==&other);
    fallback=2;
    assert(!entry_graphics(&st,&id));
    keys=L"HALX";assert(!confirm(&st));
    keys=L"HALT";assert(confirm(&st));
    in.read=quiet_key;s.slot[28]=rest;
    stale=3;assert(countdown(&st) && pauses==60 && !stale);
    pauses=0;press=20;assert(!countdown(&st) && pauses==20);
    press=0;stale=100;assert(!countdown(&st));
    st.in=0;assert(!countdown(&st));st.in=&in;in.read=read_key;
    Info i={.width=1920,.height=1080,.stride=2048,.format=1};
    Mode m={.info=&i,.size=sizeof(i),.base=0x4000000000,.bytes=2048*1080*4};
    enum Result expected[]={EXITED,EXITED,STOP,CANCEL,STOP,STOP,CANCEL,STOP,CANCEL,CANCEL,BAD_MAPPING,STOP};
    int calls[]={1,2,2,0,1,1,0,1,0,0,0,1};
    for(scenario=0;scenario<12;scenario++){
        exits=maps=0;
        memset(ram,0xcc,sizeof(ram));
        assert(stage(&s,ram,&m,ram,0)==expected[scenario]);
        check_gates();
        assert(exits==calls[scenario] && maps<=2);
        assert(!memcmp(ram,blade_payload,PAYLOAD_BYTES));
        boot_args *a=(boot_args*)(ram+PAYLOAD_BYTES+8192);
        assert(a->Version==2 && a->Video.v_baseAddr==m.base && a->Video.v_rowBytes==8192);
        assert(a->kaddr==0x200000 && a->kaddr+a->ksize==START+sizeof(ram));
        if(exits)assert(a->MemoryMap==START+sizeof(ram)-MAP_BYTES);
    }
    maps=0;
    m.bytes--; assert(stage(&s,ram,&m,ram,0)==CANCEL);m.bytes++;
    i.stride=8193;assert(stage(&s,ram,&m,ram,0)==CANCEL);i.stride=2048;
    i.format=0;assert(stage(&s,ram,&m,ram,0)==CANCEL);i.format=1;
    m.base=START;assert(stage(&s,ram,&m,ram,0)==CANCEL);
    m.base=~0ULL-3;assert(stage(&s,ram,&m,ram,0)==CANCEL);
    assert(!maps);
    banner(pixels+1,300);
    assert(!pixels[0] && !pixels[40*300+1]);
    for(int y=0;y<40;y++)for(int x=0;x<300;x++)
        assert((pixels[1+y*300+x]!=0)==(x<256));
    assert(pixels[1+6*300+8]==0xffff && pixels[1+6*300+12]==0x09152b);
}
