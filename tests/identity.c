#include <assert.h>
#include "../efi/types.h"
#define BLADE_MOCK_WALK
#include "../entry/early_gates.h"
#include "../entry/identity.h"
static _Alignas(4096) U tables[4][512];
int main(void){
    const U nx=1ULL<<63, code=0x100ff0, stack=0x108000;
    U desc[][5]={{4,(U)tables,0,4,0},{1,0x100000,0,2,0},{2,stack-8192,0,2,0},{0}};
    Walk w={(const B*)desc,sizeof(desc),40,(U)tables,0xffffffffff000ULL,1,1};
    U *root=tables[0],*pdpt=tables[1],*pd=tables[2],*pt=tables[3];
    root[0]=(U)pdpt|7;
    pdpt[0]=(U)pd|7;
    pd[0]=(U)pt|7;
    for(int i=0;i<512;i++)pt[i]=4096ULL*i+3;
#define OK() transition_pages(&w,code,stack)
    assert(OK());
    assert(BLADE_STUB_BYTES==168 && BLADE_STOP_OFFSET==160);
    assert(early_gates((B*)pt,0x180000,0x12345678,8));
    for(int i=0;i<512;i++)pt[i]=4096ULL*i+3;
    pt[0x101]^=4096;
    assert(!transition_pages(&w,0x101000-160,stack));
    pt[0x101]^=4096;
    pt[0x101]^=4096;assert(!OK());pt[0x101]^=4096;
    pt[0x100]|=128;assert(OK());
    pt[0x100]|=4;assert(!OK());pt[0x100]&=~4ULL;
    pt[0x106]|=nx;assert(OK());w.nxe=0;assert(!OK());w.nxe=1;
    pt[0x107]&=~2ULL;assert(!OK());pt[0x107]|=2;
    pd[0]|=nx;assert(!OK());pd[0]^=nx;
    root[0]^=2;assert(!OK());root[0]^=2;
    desc[0][4]=0x2000;assert(!OK());desc[0][4]=0;
    desc[0][0]=11;assert(!OK());desc[0][0]=4;
    desc[3][1]=(U)pt;desc[3][3]=1;assert(!OK());desc[3][3]=0;
    desc[1][3]=1;assert(!OK());desc[1][3]=2;
    w.root=0;assert(!OK());w.root=(U)root;
    root[0]|=128;assert(!OK());root[0]^=128;
    pd[0]=0x1083;assert(OK());
    pd[0]|=8192;assert(!OK());
    pdpt[0]=0x83;assert(OK());
    w.gigabyte=0;assert(!OK());w.gigabyte=1;
    pdpt[0]|=1ULL<<30;assert(!OK());
    pdpt[0]=0;assert(!OK());
    pdpt[0]=0x83;
    assert(!transition_pages(&w,0xfffffff0,stack));
    assert(!transition_pages(&w,code,stack+1));
    assert(!transition_pages(&w,code,0));
}
